#ifndef LUCKFOX_RKNN_FACE_MODEL_H
#define LUCKFOX_RKNN_FACE_MODEL_H

#include <string>
#include <vector>

#include "face/face_types.h"
#include "npu/rknn_model.h"

#define FACE_SCORE_THRESHOLD 0.50f
#define FACE_NMS_THRESHOLD 0.20f
#define FACE_DETECTION_MAX 32

class FaceModel
{
public:
    /// @brief 创建人脸检测模型对象
    /// @return 无
    FaceModel();

    /// @brief 加载 RetinaFace 检测模型
    /// @param path 模型文件路径
    /// @param error 失败时写入错误信息
    /// @return 加载成功返回 true，失败返回 false
    bool Load(const std::string& path, std::string& error);

    /// @brief 释放检测模型资源
    /// @return 无
    void Release();

    /// @brief 执行一次人脸检测
    /// @param faces 输出的人脸框及关键点
    /// @param error 失败时写入错误信息
    /// @return 推理成功返回 true，失败返回 false
    bool Infer(std::vector<FaceBox>& faces, std::string& error);

    /// @brief 判断检测模型是否已加载
    /// @return 已加载返回 true，否则返回 false
    bool IsLoaded() const { return model_.IsLoaded(); }

    /// @brief 获取模型输入宽度
    /// @return 输入宽度
    int Width() const { return width_; }

    /// @brief 获取模型输入高度
    /// @return 输入高度
    int Height() const { return height_; }

    /// @brief 获取模型输入行跨度
    /// @return 行跨度字节数
    int InputRowStride() const { return input_row_stride_; }

    /// @brief 获取模型输入缓冲区地址
    /// @return 输入缓冲区地址
    void* InputData() const { return model_.InputData(0); }

private:
    /// @brief 将数值限制到指定范围
    /// @param value 输入值
    /// @param low 最小值
    /// @param high 最大值
    /// @return 限制后的值
    static float Clamp(float value, float low, float high);

    /// @brief 计算两个人脸框的交并比
    /// @param a 第一个人脸框
    /// @param b 第二个人脸框
    /// @return 交并比
    static float Iou(const FaceBox& a, const FaceBox& b);

    /// @brief 对 16 个 DFL 距离区间分数执行 Softmax
    /// @param logits 输入分数数组
    /// @param probabilities 输出概率数组
    /// @return 无
    static void Softmax16(const float* logits, float* probabilities);

    RknnModel model_;
    int width_;
    int height_;
    int input_row_stride_;
};

#endif
