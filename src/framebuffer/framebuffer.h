#ifndef LUCKFOX_RKNN_FRAMEBUFFER_H
#define LUCKFOX_RKNN_FRAMEBUFFER_H

#include <cstdint>
#include <memory>

#include <linux/fb.h>

#include <opencv2/core.hpp>

class Framebuffer
{
public:
    /// @brief 销毁帧缓冲对象并释放映射
    /// @return 无
    ~Framebuffer();

    /// @brief 禁止拷贝构造
    /// @param other 被禁用的源对象
    /// @return 无
    Framebuffer(const Framebuffer &) = delete;

    /// @brief 禁止拷贝赋值
    /// @param other 被禁用的源对象
    /// @return 当前对象引用
    Framebuffer &operator=(const Framebuffer &) = delete;

    /// @brief 获取帧缓冲宽度
    /// @return 宽度
    int width() const { return width_; }

    /// @brief 获取帧缓冲高度
    /// @return 高度
    int height() const { return height_; }

    /// @brief 获取每像素位数
    /// @return 每像素位数
    int bitsPerPixel() const { return bpp_; }

    /// @brief 获取每行字节长度
    /// @return 行字节长度
    int lineLength() const { return lineLength_; }

    /// @brief 判断帧缓冲是否有效
    /// @return 有效返回 true，否则返回 false
    bool isValid() const { return valid_; }

    /// @brief 使用指定颜色清空帧缓冲
    /// @param color 像素颜色
    /// @return 成功返回 0，失败返回负数
    int clear(uint32_t color = 0x000000);

    /// @brief 将 BGR 图像绘制到帧缓冲
    /// @param bgr 输入 BGR 图像
    /// @param x 目标左上角横坐标
    /// @param y 目标左上角纵坐标
    /// @param dstWidth 目标宽度
    /// @param dstHeight 目标高度
    /// @return 成功返回 0，失败返回负数
    int draw(const cv::Mat &bgr, int x = 0, int y = 0,
             int dstWidth = 0, int dstHeight = 0);

private:
    friend class FramebufferFactory;

    /// @brief 打开并初始化指定帧缓冲设备
    /// @param path 帧缓冲设备路径
    /// @return 无
    explicit Framebuffer(const char *path);

    /// @brief 将 RGB888 转换为 RGB332
    /// @param color RGB888 颜色值
    /// @return RGB332 像素值
    static uint8_t Rgb888ToRgb332(uint32_t color);

    /// @brief 将 RGB888 转换为 RGB565
    /// @param color RGB888 颜色值
    /// @return RGB565 像素值
    static uint16_t Rgb888ToRgb565(uint32_t color);

    /// @brief 将颜色分量移动到目标位域
    /// @param value 分量值
    /// @param length 位域长度
    /// @param offset 位域偏移
    /// @return 移位后的像素分量
    static uint32_t ShiftComponent(uint8_t value,
                                   uint32_t length,
                                   uint32_t offset);

    /// @brief 将 RGB888 转换为帧缓冲原生像素格式
    /// @param r 红色分量
    /// @param g 绿色分量
    /// @param b 蓝色分量
    /// @param var 帧缓冲可变参数
    /// @return 帧缓冲像素值
    static uint32_t Rgb888ToFramebufferPixel(
        uint8_t r, uint8_t g, uint8_t b,
        const struct fb_var_screeninfo &var);

    /// @brief 初始化帧缓冲映射
    /// @param path 帧缓冲设备路径
    /// @return 初始化成功返回 true，失败返回 false
    bool init(const char *path);

    /// @brief 绘制已缩放到目标尺寸的图像
    /// @param scaled 已缩放的 BGR 图像
    /// @param x 目标左上角横坐标
    /// @param y 目标左上角纵坐标
    /// @return 成功返回 0，失败返回负数
    int drawNative(const cv::Mat &scaled, int x, int y);

    int fd_;
    struct fb_fix_screeninfo fix_;
    struct fb_var_screeninfo var_;
    uint8_t *mem_;
    size_t memSize_;
    size_t visibleSize_;
    int width_;
    int height_;
    int bpp_;
    int lineLength_;
    bool valid_;
};

class FramebufferFactory
{
public:
    /// @brief 打开指定帧缓冲设备
    /// @param path 帧缓冲设备路径
    /// @return 帧缓冲对象智能指针
    static std::unique_ptr<Framebuffer> open(const char *path = "/dev/fb0");

    /// @brief 自动查找并打开可用帧缓冲
    /// @return 帧缓冲对象智能指针
    static std::unique_ptr<Framebuffer> openAny();
};

#endif
