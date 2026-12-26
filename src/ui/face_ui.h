#ifndef LUCKFOX_RKNN_FACE_UI_H
#define LUCKFOX_RKNN_FACE_UI_H

#include <cstddef>
#include <string>

#include <opencv2/core.hpp>

#include "face/face_types.h"
#include "framebuffer/framebuffer.h"

class FreeTypeTextRenderer;

struct DisplayMapping
{
    float scale;
    int pad_x;
    int pad_y;
};

class OverlayRenderer
{
public:
    /// @brief 在画布上绘制居中文本
    /// @param canvas 目标画布
    /// @param text 文本内容
    /// @param y 文本顶部纵坐标
    /// @param preferred_scale 期望字体缩放
    /// @param color 文本颜色
    /// @param thickness 绘制线宽
    /// @param text_renderer 可选 FreeType 文本渲染器
    /// @return 无
    static void PutCenteredText(cv::Mat& canvas,
                                const std::string& text,
                                int y,
                                double preferred_scale,
                                const cv::Scalar& color,
                                int thickness,
                                FreeTypeTextRenderer* text_renderer = NULL);

    /// @brief 绘制帧缓冲状态提示
    /// @param framebuffer 目标帧缓冲
    /// @param canvas 软件画布
    /// @param line1 第一行文本
    /// @param line2 第二行文本
    /// @param text_renderer 可选 FreeType 文本渲染器
    /// @return 无
    static void DrawStatus(Framebuffer& framebuffer,
                           cv::Mat& canvas,
                           const std::string& line1,
                           const std::string& line2 = std::string(),
                           FreeTypeTextRenderer* text_renderer = NULL);

    /// @brief 将源图像等比缩放并补边到显示画布
    /// @param source 原始图像
    /// @param display 输出显示图像
    /// @return 源图到显示图的坐标映射
    static DisplayMapping Letterbox(const cv::Mat& source,
                                    cv::Mat& display);

    /// @brief 在显示图像上绘制跟踪人脸及标签
    /// @param display 显示图像
    /// @param face 人脸框
    /// @param mapping 源图到显示图的坐标映射
    /// @param color 绘制颜色
    /// @param label 人脸标签
    /// @param text_renderer 可选 FreeType 文本渲染器
    /// @return 无
    static void DrawTrackedFace(cv::Mat& display,
                                const FaceBox& face,
                                const DisplayMapping& mapping,
                                const cv::Scalar& color,
                                const std::string& label,
                                FreeTypeTextRenderer* text_renderer = NULL);
};

#endif
