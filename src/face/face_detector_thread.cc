#include "face/face_detector_thread.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include <opencv2/imgproc.hpp>
#include <unistd.h>

void FaceDetectorThread::PrepareInput(const cv::Mat& source,
                                      cv::Mat& destination,
                                      float& scale,
                                      int& pad_x,
                                      int& pad_y)
{
    scale = std::min((float)destination.cols / (float)source.cols,
                     (float)destination.rows / (float)source.rows);
    int new_w = std::max(1, (int)lroundf((float)source.cols * scale));
    int new_h = std::max(1, (int)lroundf((float)source.rows * scale));
    cv::Mat resized;
    cv::resize(source, resized, cv::Size(new_w, new_h),
               0, 0, cv::INTER_LINEAR);
    destination.setTo(cv::Scalar(114, 114, 114));
    pad_x = (destination.cols - new_w) / 2;
    pad_y = (destination.rows - new_h) / 2;
    resized.copyTo(destination(cv::Rect(pad_x, pad_y, new_w, new_h)));
}

FaceDetectorThread::FaceDetectorThread()
    : model_(NULL),
      model_width_(0),
      model_height_(0),
      has_frame_(false),
      stop_(false),
      running_(false),
      initialized_(false)
{
    result_.has_face = false;
    result_.frame_width = 0;
    result_.frame_height = 0;
    result_.inference_fps = 0.f;
    result_.updated_at = std::chrono::steady_clock::now();
    result_.valid = false;
}

FaceDetectorThread::~FaceDetectorThread()
{
    if (!Stop())
        _exit(2);
}

bool FaceDetectorThread::Init(FaceModel* model,
                              int model_width, int model_height)
{
    if (model == NULL || model_width <= 0 || model_height <= 0)
        return false;
    model_ = model;
    model_width_ = model_width;
    model_height_ = model_height;
    initialized_ = true;
    return true;
}

bool FaceDetectorThread::Start()
{
    if (!initialized_ || running_.load())
        return false;
    stop_ = false;
    has_frame_ = false;
    result_.valid = false;
    result_.has_face = false;
    running_ = true;
    thread_ = std::thread(&FaceDetectorThread::Loop, this);
    return true;
}

bool FaceDetectorThread::Stop()
{
    if (!running_.load())
    {
        if (thread_.joinable())
            thread_.join();
        return true;
    }

    stop_ = true;
    frame_condition_.notify_all();
    std::chrono::steady_clock::time_point deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(2000);
    while (running_.load() &&
           std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));

    if (!running_.load())
    {
        if (thread_.joinable())
            thread_.join();
        return true;
    }
    fprintf(stderr, "face detector thread stop timed out\n");
    if (thread_.joinable())
        thread_.detach();
    return false;
}

bool FaceDetectorThread::PutFrame(const cv::Mat& bgr)
{
    if (!running_.load() || stop_.load() || bgr.empty())
        return false;
    std::lock_guard<std::mutex> lock(frame_mutex_);
    if (has_frame_)
        return false;
    latest_frame_ = bgr.clone();
    has_frame_ = true;
    frame_condition_.notify_one();
    return true;
}

bool FaceDetectorThread::GetResult(FaceResult& result)
{
    std::lock_guard<std::mutex> lock(result_mutex_);
    if (!result_.valid)
        return false;
    result = result_;
    return true;
}

void FaceDetectorThread::Loop()
{
    int input_stride = model_->InputRowStride();
    cv::Mat model_input(model_height_, model_width_, CV_8UC3,
                        model_->InputData(), input_stride);
    float smoothed_fps = 0.f;

    while (!stop_.load())
    {
        cv::Mat frame;
        {
            std::unique_lock<std::mutex> lock(frame_mutex_);
            frame_condition_.wait_for(
                lock, std::chrono::milliseconds(10),
                [this] { return has_frame_ || stop_.load(); });
            if (stop_.load())
                break;
            if (!has_frame_)
                continue;
            frame = latest_frame_;
            has_frame_ = false;
        }

        std::chrono::steady_clock::time_point start =
            std::chrono::steady_clock::now();
        cv::Mat rgb;
        cv::cvtColor(frame, rgb, cv::COLOR_BGR2RGB);
        float scale = 1.f;
        int pad_x = 0;
        int pad_y = 0;
        PrepareInput(rgb, model_input, scale, pad_x, pad_y);

        std::vector<FaceBox> detections;
        std::string error;
        if (!model_->Infer(detections, error))
        {
            std::lock_guard<std::mutex> lock(result_mutex_);
            result_.has_face = false;
            result_.valid = false;
            result_.updated_at = std::chrono::steady_clock::now();
            continue;
        }

        double elapsed_ms =
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
        if (elapsed_ms > 0.0)
        {
            float instant = (float)(1000.0 / elapsed_ms);
            smoothed_fps = smoothed_fps <= 0.f
                               ? instant
                               : smoothed_fps * 0.8f + instant * 0.2f;
        }

        int best = -1;
        int best_area = 0;
        for (size_t i = 0; i < detections.size(); ++i)
        {
            int area = (detections[i].right - detections[i].left) *
                       (detections[i].bottom - detections[i].top);
            if (area > best_area)
            {
                best_area = area;
                best = (int)i;
            }
        }

        FaceResult result;
        result.frame_width = frame.cols;
        result.frame_height = frame.rows;
        result.inference_fps = smoothed_fps;
        result.updated_at = std::chrono::steady_clock::now();
        result.valid = true;
        result.has_face = best >= 0;
        if (best >= 0)
        {
            const FaceBox& detection = detections[best];
            FaceBox& face = result.face;
            face.left = (int)lroundf(
                (detection.left - pad_x) / scale);
            face.top = (int)lroundf(
                (detection.top - pad_y) / scale);
            face.right = (int)lroundf(
                (detection.right - pad_x) / scale);
            face.bottom = (int)lroundf(
                (detection.bottom - pad_y) / scale);
            face.score = detection.score;
            for (int i = 0; i < 5; ++i)
            {
                face.landmarks[i * 2] =
                    (detection.landmarks[i * 2] - pad_x) / scale;
                face.landmarks[i * 2 + 1] =
                    (detection.landmarks[i * 2 + 1] - pad_y) / scale;
            }
            face.left = std::max(0, std::min(face.left, frame.cols - 1));
            face.top = std::max(0, std::min(face.top, frame.rows - 1));
            face.right = std::max(0, std::min(face.right, frame.cols - 1));
            face.bottom = std::max(0, std::min(face.bottom, frame.rows - 1));
            if (face.right <= face.left || face.bottom <= face.top)
                result.has_face = false;
        }

        {
            std::lock_guard<std::mutex> lock(result_mutex_);
            result_ = result;
        }
    }
    running_ = false;
}
