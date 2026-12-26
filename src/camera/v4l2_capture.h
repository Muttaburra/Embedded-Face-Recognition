#ifndef LUCKFOX_RKNN_V4L2_CAPTURE_H
#define LUCKFOX_RKNN_V4L2_CAPTURE_H

#include <cstddef>
#include <cstdint>

#include "opencv2/core/core.hpp"

class V4l2UsbCamera
{
public:
    /// @brief 创建 V4L2 摄像头对象
    /// @return 无
    V4l2UsbCamera();

    /// @brief 释放摄像头资源
    /// @return 无
    ~V4l2UsbCamera();

    /// @brief 查找可用的 UVC 摄像头设备
    /// @return 设备路径指针，失败返回空指针
    static const char *FindUvcDevice();

    /// @brief 打开并配置摄像头
    /// @param device_path 设备路径
    /// @param width 期望图像宽度
    /// @param height 期望图像高度
    /// @return 打开成功返回 true，失败返回 false
    bool Open(const char *device_path, int width, int height);

    /// @brief 判断摄像头是否已打开
    /// @return 已打开返回 true，否则返回 false
    bool IsOpened() const;

    /// @brief 关闭摄像头并释放采集资源
    /// @return 无
    void Release();

    /// @brief 读取一帧图像
    /// @param bgr 输出的 BGR 图像
    /// @return 读取成功返回 true，失败返回 false
    bool Read(cv::Mat &bgr);

    /// @brief 获取当前采集宽度
    /// @return 图像宽度
    int Width() const;

    /// @brief 获取当前采集高度
    /// @return 图像高度
    int Height() const;

private:
    /// @brief 执行 V4L2 ioctl 并处理中断重试
    /// @param fd 文件描述符
    /// @param request ioctl 请求码
    /// @param arg ioctl 参数
    /// @return ioctl 返回值
    static int IoControl(int fd, unsigned long request, void *arg);

    /// @brief 尝试设置摄像头输出格式
    /// @param fd 设备文件描述符
    /// @param pixel_format 期望像素格式
    /// @param width 期望宽度
    /// @param height 期望高度
    /// @param actual_width 实际宽度
    /// @param actual_height 实际高度
    /// @return 设置成功返回 true，失败返回 false
    static bool TrySetFormat(int fd, uint32_t pixel_format,
                             int width, int height,
                             int &actual_width, int &actual_height);

    /// @brief 将 YUYV 图像转换为 BGR
    /// @param src YUYV 数据指针
    /// @param width 图像宽度
    /// @param height 图像高度
    /// @param bgr 输出的 BGR 图像
    /// @return 转换成功返回 true，失败返回 false
    static bool YuyvToBgr(const unsigned char *src,
                          int width, int height, cv::Mat &bgr);

    /// @brief 将 MJPEG 图像解码为 BGR
    /// @param src MJPEG 数据指针
    /// @param size 数据长度
    /// @param bgr 输出的 BGR 图像
    /// @return 解码成功返回 true，失败返回 false
    static bool MjpegToBgr(const unsigned char *src, size_t size,
                           cv::Mat &bgr);

    struct Impl;
    Impl *impl_;
};

#endif
