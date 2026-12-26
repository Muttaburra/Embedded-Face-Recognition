#ifndef LUCKFOX_RKNN_FACE_DETECTOR_THREAD_H
#define LUCKFOX_RKNN_FACE_DETECTOR_THREAD_H

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <opencv2/core.hpp>

#include "face/face_model.h"
#include "face/face_types.h"

class FaceDetectorThread
{
public:
    /// @brief 创建人脸检测线程对象
    /// @return 无
    FaceDetectorThread();

    /// @brief 停止线程并释放检测资源
    /// @return 无
    ~FaceDetectorThread();

    /// @brief 初始化人脸检测线程
    /// @param model 人脸检测模型指针
    /// @param model_width 模型输入宽度
    /// @param model_height 模型输入高度
    /// @return 初始化成功返回 true，失败返回 false
    bool Init(FaceModel* model, int model_width, int model_height);

    /// @brief 启动检测工作线程
    /// @return 启动成功返回 true，失败返回 false
    bool Start();

    /// @brief 停止检测工作线程
    /// @return 停止成功返回 true，失败返回 false
    bool Stop();

    /// @brief 提交最新待检测图像
    /// @param bgr 输入 BGR 图像
    /// @return 提交成功返回 true，失败返回 false
    bool PutFrame(const cv::Mat& bgr);

    /// @brief 获取最新检测结果
    /// @param result 输出的检测结果
    /// @return 获取成功返回 true，失败返回 false
    bool GetResult(FaceResult& result);

    /// @brief 判断检测线程是否正在运行
    /// @return 正在运行返回 true，否则返回 false
    bool IsRunning() const { return running_.load(); }

private:
    /// @brief 将输入图像等比缩放并补边为模型输入
    /// @param source 原始图像
    /// @param destination 模型输入图像
    /// @param scale 缩放比例
    /// @param pad_x 左侧补边宽度
    /// @param pad_y 顶部补边高度
    /// @return 无
    static void PrepareInput(const cv::Mat& source,
                             cv::Mat& destination,
                             float& scale,
                             int& pad_x,
                             int& pad_y);

    /// @brief 检测线程主循环
    /// @return 无
    void Loop();

    FaceModel* model_;
    int model_width_;
    int model_height_;

    std::mutex frame_mutex_;
    std::condition_variable frame_condition_;
    cv::Mat latest_frame_;
    bool has_frame_;

    std::mutex result_mutex_;
    FaceResult result_;

    std::atomic<bool> stop_;
    std::atomic<bool> running_;
    std::thread thread_;
    bool initialized_;
};

#endif
