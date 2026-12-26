#ifndef LUCKFOX_RKNN_FREETYPE_TEXT_RENDERER_H
#define LUCKFOX_RKNN_FREETYPE_TEXT_RENDERER_H

#include <string>

#include <opencv2/core.hpp>

class FreeTypeTextRenderer
{
public:
    /// @brief 创建 FreeType 文本渲染器
    /// @return 无
    FreeTypeTextRenderer();

    /// @brief 释放 FreeType 文本渲染器资源
    /// @return 无
    ~FreeTypeTextRenderer();

    /// @brief 禁止拷贝构造
    /// @param other 被禁用的源对象
    /// @return 无
    FreeTypeTextRenderer(const FreeTypeTextRenderer&) = delete;

    /// @brief 禁止拷贝赋值
    /// @param other 被禁用的源对象
    /// @return 当前对象引用
    FreeTypeTextRenderer& operator=(const FreeTypeTextRenderer&) = delete;

    /// @brief 初始化字体和字形缓存
    /// @param font_path 字体文件路径
    /// @param pixel_size 字体像素大小
    /// @param error 失败时写入错误信息
    /// @return 初始化成功返回 true，失败返回 false
    bool Initialize(const std::string& font_path,
                    int pixel_size,
                    std::string& error);

    /// @brief 释放字体和字形缓存
    /// @return 无
    void Release();

    /// @brief 判断文本渲染器是否已初始化
    /// @return 已初始化返回 true，否则返回 false
    bool IsInitialized() const;

    /// @brief 检查字体是否支持指定文本
    /// @param text 待检查文本
    /// @param error 失败时写入错误信息
    /// @return 支持返回 true，不支持或失败返回 false
    bool SupportsText(const std::string& text,
                      std::string& error) const;

    /// @brief 测量文本渲染尺寸
    /// @param text 待测量文本
    /// @return 文本宽高
    cv::Size Measure(const std::string& text);

    /// @brief 将文本绘制到图像
    /// @param canvas 目标图像
    /// @param text 待绘制文本
    /// @param top_left 文本左上角坐标
    /// @param color 文本颜色
    /// @return 绘制成功返回 true，失败返回 false
    bool Draw(cv::Mat& canvas,
              const std::string& text,
              const cv::Point& top_left,
              const cv::Scalar& color);

private:
    struct Impl;
    Impl* impl_;
};

#endif
