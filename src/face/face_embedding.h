#ifndef LUCKFOX_RKNN_FACE_EMBEDDING_H
#define LUCKFOX_RKNN_FACE_EMBEDDING_H

#include <string>
#include <vector>

#include <opencv2/core.hpp>

#include "npu/rknn_model.h"

#define FACE_EMBEDDING_DIM 128

class FaceEmbedding
{
public:
    /// @brief 创建人脸特征提取对象
    /// @return 无
    FaceEmbedding();

    /// @brief 加载人脸特征模型
    /// @param path 模型文件路径
    /// @param error 失败时写入错误信息
    /// @return 加载成功返回 true，失败返回 false
    bool Load(const std::string& path, std::string& error);

    /// @brief 释放人脸特征模型资源
    /// @return 无
    void Release();

    /// @brief 从对齐人脸中提取并归一化特征向量
    /// @param aligned_bgr 对齐后的 BGR 人脸
    /// @param embedding 输出的特征向量
    /// @param error 失败时写入错误信息
    /// @return 提取成功返回 true，失败返回 false
    bool Extract(const cv::Mat& aligned_bgr,
                 std::vector<float>& embedding,
                 std::string& error);

    /// @brief 判断模型是否已加载
    /// @return 已加载返回 true，否则返回 false
    bool IsLoaded() const { return model_.IsLoaded(); }

    /// @brief 获取模型输入宽度
    /// @return 输入宽度
    int Width() const { return width_; }

    /// @brief 获取模型输入高度
    /// @return 输入高度
    int Height() const { return height_; }

    /// @brief 获取输入图像行跨度
    /// @return 行跨度字节数
    int InputRowStride() const { return input_row_stride_; }

    /// @brief 获取模型输入缓冲区地址
    /// @return 输入缓冲区地址
    void* InputData() const { return model_.InputData(0); }

private:
    RknnModel model_;
    int width_;
    int height_;
    int input_row_stride_;
};

#endif
