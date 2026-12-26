#include "face/face_model.h"

#include <math.h>

#include <algorithm>

#include "npu/rknn_tensor_reader.h"
#include "rknn_box_priors.h"

FaceModel::FaceModel()
    : width_(0),
      height_(0),
      input_row_stride_(0)
{
}

float FaceModel::Clamp(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

float FaceModel::Iou(const FaceBox& a, const FaceBox& b)
{
    float x1 = (float)std::max(a.left, b.left);
    float y1 = (float)std::max(a.top, b.top);
    float x2 = (float)std::min(a.right, b.right);
    float y2 = (float)std::min(a.bottom, b.bottom);
    float inter = std::max(0.f, x2 - x1) * std::max(0.f, y2 - y1);
    float area_a = (float)(a.right - a.left) * (float)(a.bottom - a.top);
    float area_b = (float)(b.right - b.left) * (float)(b.bottom - b.top);
    float uni = area_a + area_b - inter;
    return uni > 0.f ? inter / uni : 0.f;
}

void FaceModel::Softmax16(const float* logits, float* probabilities)
{
    float maximum = logits[0];
    for (int i = 1; i < 16; ++i)
        maximum = std::max(maximum, logits[i]);
    float sum = 0.f;
    for (int i = 0; i < 16; ++i)
    {
        probabilities[i] = expf(logits[i] - maximum);
        sum += probabilities[i];
    }
    for (int i = 0; i < 16; ++i)
        probabilities[i] /= sum;
}

bool FaceModel::Load(const std::string& path, std::string& error)
{
    Release();
    if (!model_.Load(path, 1, 3, error))
        return false;

    if (!model_.SetInputTypeFormat(
            0, RKNN_TENSOR_UINT8, RKNN_TENSOR_NHWC))
    {
        error = "failed to configure RetinaFace input";
        Release();
        return false;
    }
    if (!model_.AllocateTensorMemories(error))
    {
        Release();
        return false;
    }

    const rknn_tensor_attr& input = model_.InputAttr(0);
    height_ = input.dims[1];
    width_ = input.dims[2];
    if (input.dims[3] != 3 ||
        !((width_ == 320 && height_ == 320) ||
          (width_ == 640 && height_ == 640)))
    {
        error = "unsupported RetinaFace input dimensions";
        Release();
        return false;
    }
    int width_stride = input.w_stride > 0 ? (int)input.w_stride : width_;
    input_row_stride_ = std::max(width_, width_stride) * 3;
    printf("RetinaFace input: %dx%d stride=%d\n",
           width_, height_, input_row_stride_);
    return true;
}

void FaceModel::Release()
{
    model_.Release();
    width_ = 0;
    height_ = 0;
    input_row_stride_ = 0;
}

bool FaceModel::Infer(std::vector<FaceBox>& faces, std::string& error)
{
    faces.clear();
    if (!model_.Run(error))
        return false;

    const float(*prior_ptr)[4] = NULL;
    int prior_count = 0;
    if (width_ == 320)
    {
        prior_ptr = BOX_PRIORS_320;
        prior_count = 4200;
    }
    else if (width_ == 640)
    {
        prior_ptr = BOX_PRIORS_640;
        prior_count = 16800;
    }
    else
    {
        error = "unsupported RetinaFace anchor size";
        return false;
    }

    const rknn_tensor_attr& loc_attr = model_.OutputAttr(0);
    const rknn_tensor_attr& score_attr = model_.OutputAttr(1);
    const rknn_tensor_attr& landmark_attr = model_.OutputAttr(2);
    const uint8_t* locations =
        (const uint8_t*)model_.OutputData(0);
    const uint8_t* scores =
        (const uint8_t*)model_.OutputData(1);
    const uint8_t* landmarks =
        (const uint8_t*)model_.OutputData(2);
    if (locations == NULL || scores == NULL || landmarks == NULL)
    {
        error = "RetinaFace output buffer is null";
        return false;
    }

    std::vector<FaceBox> candidates;
    candidates.reserve(128);
    const float variances[2] = {0.1f, 0.2f};

    for (int i = 0; i < prior_count; ++i)
    {
        float raw_score =
            RknnTensorReader::Read(score_attr, scores, (size_t)i * 2 + 1);
        if (!std::isfinite(raw_score) ||
            raw_score < FACE_SCORE_THRESHOLD)
            continue;

        float dx = RknnTensorReader::Read(
            loc_attr, locations, (size_t)i * 4 + 0);
        float dy = RknnTensorReader::Read(
            loc_attr, locations, (size_t)i * 4 + 1);
        float dw = RknnTensorReader::Read(
            loc_attr, locations, (size_t)i * 4 + 2);
        float dh = RknnTensorReader::Read(
            loc_attr, locations, (size_t)i * 4 + 3);
        float cx = dx * variances[0] * prior_ptr[i][2] + prior_ptr[i][0];
        float cy = dy * variances[0] * prior_ptr[i][3] + prior_ptr[i][1];
        float box_w = expf(dw * variances[1]) * prior_ptr[i][2];
        float box_h = expf(dh * variances[1]) * prior_ptr[i][3];

        FaceBox face;
        face.left = (int)Clamp(
            (cx - box_w * 0.5f) * width_, 0.f, (float)width_);
        face.top = (int)Clamp(
            (cy - box_h * 0.5f) * height_, 0.f, (float)height_);
        face.right = (int)Clamp(
            (cx + box_w * 0.5f) * width_, 0.f, (float)width_);
        face.bottom = (int)Clamp(
            (cy + box_h * 0.5f) * height_, 0.f, (float)height_);
        face.score = 1.f / (1.f + expf(-raw_score));
        for (int j = 0; j < 5; ++j)
        {
            float lx = RknnTensorReader::Read(
                landmark_attr, landmarks, (size_t)i * 10 + j * 2);
            float ly = RknnTensorReader::Read(
                landmark_attr, landmarks, (size_t)i * 10 + j * 2 + 1);
            face.landmarks[j * 2] = Clamp(
                (lx * variances[0] * prior_ptr[i][2] +
                 prior_ptr[i][0]) * width_, 0.f, (float)width_);
            face.landmarks[j * 2 + 1] = Clamp(
                (ly * variances[0] * prior_ptr[i][3] +
                 prior_ptr[i][1]) * height_, 0.f, (float)height_);
        }
        if (face.right > face.left && face.bottom > face.top)
            candidates.push_back(face);
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const FaceBox& a, const FaceBox& b) {
                  return a.score > b.score;
              });

    for (size_t i = 0; i < candidates.size(); ++i)
    {
        bool keep = true;
        for (size_t j = 0; j < faces.size(); ++j)
        {
            if (Iou(candidates[i], faces[j]) > FACE_NMS_THRESHOLD)
            {
                keep = false;
                break;
            }
        }
        if (keep)
        {
            faces.push_back(candidates[i]);
            if (faces.size() >= FACE_DETECTION_MAX)
                break;
        }
    }
    return true;
}
