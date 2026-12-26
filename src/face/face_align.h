#ifndef LUCKFOX_RKNN_FACE_ALIGN_H
#define LUCKFOX_RKNN_FACE_ALIGN_H

#include <opencv2/core.hpp>

class FaceAligner
{
public:
    // RetinaFace landmark order:
    // left eye, right eye, nose, left mouth corner, right mouth corner.
    /// @brief 根据五点关键点对齐并裁剪人脸
    /// @param image 原始 BGR 图像
    /// @param landmarks 五个关键点坐标数组
    /// @param output_size 对齐后图像的边长
    /// @param aligned 输出的对齐人脸图像
    /// @return 对齐成功返回 true，失败返回 false
    static bool Align(const cv::Mat& image, const float landmarks[10],
                      int output_size, cv::Mat& aligned);
};

#endif
