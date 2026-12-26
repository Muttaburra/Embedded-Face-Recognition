// V4L2 capture helper for USB cameras on Luckfox Pico.
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>

#include "v4l2_capture.h"

#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>


#include <cstdio>
#include <cstring>
#include <climits>

#include "opencv2/highgui/highgui.hpp"
#include <opencv2/imgproc.hpp>

#define USB_CAM_BUFFER_COUNT 4

struct V4l2UsbCamera::Impl
{
    int fd;
    int width;
    int height;
    int buffer_count;
    __u32 pixel_format;
    void *buffers[USB_CAM_BUFFER_COUNT];
    size_t buffer_lengths[USB_CAM_BUFFER_COUNT];
    bool streaming;

    /// @brief 初始化 V4L2 采集内部状态
    /// @return 无
    Impl()
        : fd(-1),
          width(0),
          height(0),
          buffer_count(0),
          pixel_format(0),
          streaming(false)
    {
        memset(buffers, 0, sizeof(buffers));
        memset(buffer_lengths, 0, sizeof(buffer_lengths));
    }
};

int V4l2UsbCamera::IoControl(int fd, unsigned long request, void *arg)
{
    int ret;
    do
    {
        ret = ioctl(fd, request, arg);
    } while (ret < 0 && errno == EINTR);
    return ret;
}

const char *V4l2UsbCamera::FindUvcDevice()
{
    static char path[32];

    for (int i = 0; i < 64; i++)
    {
        snprintf(path, sizeof(path), "/dev/video%d", i);
        int fd = ::open(path, O_RDWR | O_NONBLOCK);
        if (fd < 0)
            continue;

        struct v4l2_capability cap;
        memset(&cap, 0, sizeof(cap));
        bool is_uvc = IoControl(fd, VIDIOC_QUERYCAP, &cap) == 0 &&
                      strncmp((const char *)cap.driver, "uvcvideo", 8) == 0;
        close(fd);

        if (is_uvc)
            return path;
    }

    return NULL;
}

bool V4l2UsbCamera::TrySetFormat(int fd, uint32_t pixel_format,
                                 int width, int height,
                                 int &actual_width, int &actual_height)
{
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));

    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = width;
    fmt.fmt.pix.height = height;
    fmt.fmt.pix.pixelformat = pixel_format;
    fmt.fmt.pix.field = V4L2_FIELD_ANY;

    if (IoControl(fd, VIDIOC_S_FMT, &fmt) < 0)
        return false;
    if (fmt.fmt.pix.pixelformat != pixel_format ||
        fmt.fmt.pix.sizeimage == 0)
        return false;

    actual_width = fmt.fmt.pix.width;
    actual_height = fmt.fmt.pix.height;
    return actual_width > 0 && actual_height > 0;
}

bool V4l2UsbCamera::YuyvToBgr(const unsigned char *src,
                              int width, int height, cv::Mat &bgr)
{
    if (!src || width <= 0 || height <= 0)
        return false;

    cv::Mat yuyv(height, width, CV_8UC2, const_cast<unsigned char *>(src));
    cv::cvtColor(yuyv, bgr, cv::COLOR_YUV2BGR_YUYV);
    return !bgr.empty();
}

bool V4l2UsbCamera::MjpegToBgr(const unsigned char *src,
                               size_t size, cv::Mat &bgr)
{
    if (size == 0 || size > INT_MAX)
        return false;

    cv::Mat encoded(1, (int)size, CV_8UC1, (void *)src);
    cv::Mat decoded = cv::imdecode(encoded, cv::IMREAD_COLOR);
    if (decoded.empty() || decoded.channels() != 3)
        return false;

    bgr = decoded;
    return true;
}

V4l2UsbCamera::V4l2UsbCamera()
    : impl_(new Impl)
{
}

V4l2UsbCamera::~V4l2UsbCamera()
{
    Release();
    delete impl_;
}

bool V4l2UsbCamera::Open(const char *device_path, int width, int height)
{
    Release();

    if (!device_path || width <= 0 || height <= 0)
        return false;

    impl_->fd = ::open(device_path, O_RDWR | O_NONBLOCK, 0);
    if (impl_->fd < 0)
    {
        printf("v4l2: open %s failed: %s\n", device_path, strerror(errno));
        return false;
    }

    struct v4l2_capability cap;
    memset(&cap, 0, sizeof(cap));
    if (IoControl(impl_->fd, VIDIOC_QUERYCAP, &cap) < 0)
    {
        printf("v4l2: VIDIOC_QUERYCAP failed on %s: %s\n", device_path,
               strerror(errno));
        Release();
        return false;
    }

    bool has_capture = (cap.capabilities & V4L2_CAP_VIDEO_CAPTURE) != 0;
    if (cap.capabilities & V4L2_CAP_DEVICE_CAPS)
        has_capture = (cap.device_caps & V4L2_CAP_VIDEO_CAPTURE) != 0;
    if (!has_capture)
    {
        printf("v4l2: %s is not a video capture device\n", device_path);
        Release();
        return false;
    }

    int actual_width = 0;
    int actual_height = 0;

    if (TrySetFormat(impl_->fd, V4L2_PIX_FMT_YUYV, width, height,
                     actual_width, actual_height))
    {
        impl_->pixel_format = V4L2_PIX_FMT_YUYV;
    }
    else if (TrySetFormat(impl_->fd, V4L2_PIX_FMT_MJPEG, width, height,
                          actual_width, actual_height))
    {
        impl_->pixel_format = V4L2_PIX_FMT_MJPEG;
    }
    else
    {
        struct v4l2_fmtdesc desc;
        bool found = false;

        for (int i = 0; ; i++)
        {
            memset(&desc, 0, sizeof(desc));
            desc.index = i;
            desc.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            if (IoControl(impl_->fd, VIDIOC_ENUM_FMT, &desc) < 0)
                break;

            if (desc.pixelformat != V4L2_PIX_FMT_YUYV &&
                desc.pixelformat != V4L2_PIX_FMT_MJPEG)
                continue;

            if (TrySetFormat(impl_->fd, desc.pixelformat, width, height,
                             actual_width, actual_height))
            {
                impl_->pixel_format = desc.pixelformat;
                found = true;
                break;
            }
        }

        if (!found)
        {
            printf("v4l2: no supported YUYV/MJPEG format on %s\n", device_path);
            Release();
            return false;
        }
    }

    impl_->width = actual_width & ~1;
    impl_->height = actual_height;

    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = USB_CAM_BUFFER_COUNT;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;

    if (IoControl(impl_->fd, VIDIOC_REQBUFS, &req) < 0)
    {
        printf("v4l2: VIDIOC_REQBUFS failed: %s\n", strerror(errno));
        Release();
        return false;
    }
    if (req.count < 2 || req.count > USB_CAM_BUFFER_COUNT)
    {
        printf("v4l2: driver returned unsupported buffer count %d\n", req.count);
        Release();
        return false;
    }

    impl_->buffer_count = req.count;
    for (int i = 0; i < impl_->buffer_count; i++)
    {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;

        if (IoControl(impl_->fd, VIDIOC_QUERYBUF, &buf) < 0)
        {
            printf("v4l2: VIDIOC_QUERYBUF failed: %s\n", strerror(errno));
            Release();
            return false;
        }

        impl_->buffers[i] = mmap(NULL, buf.length, PROT_READ | PROT_WRITE,
                                 MAP_SHARED, impl_->fd, buf.m.offset);
        if (impl_->buffers[i] == MAP_FAILED)
        {
            impl_->buffers[i] = NULL;
            printf("v4l2: mmap failed: %s\n", strerror(errno));
            Release();
            return false;
        }
        impl_->buffer_lengths[i] = buf.length;
    }

    for (int i = 0; i < impl_->buffer_count; i++)
    {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;

        if (IoControl(impl_->fd, VIDIOC_QBUF, &buf) < 0)
        {
            printf("v4l2: VIDIOC_QBUF failed: %s\n", strerror(errno));
            Release();
            return false;
        }
    }

    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (IoControl(impl_->fd, VIDIOC_STREAMON, &type) < 0)
    {
        printf("v4l2: VIDIOC_STREAMON failed: %s\n", strerror(errno));
        Release();
        return false;
    }
    impl_->streaming = true;

    return true;
}

bool V4l2UsbCamera::IsOpened() const
{
    return impl_->fd >= 0;
}

void V4l2UsbCamera::Release()
{
    if (impl_->fd < 0)
        return;

    if (impl_->streaming)
    {
        enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        IoControl(impl_->fd, VIDIOC_STREAMOFF, &type);
        impl_->streaming = false;
    }

    for (int i = 0; i < impl_->buffer_count; i++)
    {
        if (impl_->buffers[i])
        {
            munmap(impl_->buffers[i], impl_->buffer_lengths[i]);
            impl_->buffers[i] = NULL;
            impl_->buffer_lengths[i] = 0;
        }
    }

    close(impl_->fd);
    impl_->fd = -1;
    impl_->width = 0;
    impl_->height = 0;
    impl_->buffer_count = 0;
    impl_->pixel_format = 0;
}

bool V4l2UsbCamera::Read(cv::Mat &bgr)
{
    if (impl_->fd < 0 || impl_->buffer_count < 2)
        return false;

    fd_set fds;
    struct timeval timeout;
    FD_ZERO(&fds);
    FD_SET(impl_->fd, &fds);
    // 缩短单次等待，Ctrl+C 后主循环最多约 1 秒即可观察到停止标志。
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;

    int sel = select(impl_->fd + 1, &fds, NULL, NULL, &timeout);
    if (sel < 0)
    {
        printf("v4l2: select failed: %s\n", strerror(errno));
        return false;
    }
    if (sel == 0)
    {
        printf("v4l2: timeout waiting for frame\n");
        return false;
    }

    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;

    if (IoControl(impl_->fd, VIDIOC_DQBUF, &buf) < 0)
    {
        if (errno != EAGAIN)
            printf("v4l2: VIDIOC_DQBUF failed: %s\n", strerror(errno));
        return false;
    }

    if (buf.index >= (unsigned int)impl_->buffer_count)
    {
        printf("v4l2: invalid buffer index %u\n", buf.index);
        return false;
    }

    size_t used = buf.bytesused;
    if (used > impl_->buffer_lengths[buf.index])
        used = impl_->buffer_lengths[buf.index];

    const unsigned char *data =
        (const unsigned char *)impl_->buffers[buf.index];
    bool ok = false;

    if (impl_->pixel_format == V4L2_PIX_FMT_YUYV &&
        used >= (size_t)impl_->width * impl_->height * 2)
    {
        ok = YuyvToBgr(data, impl_->width, impl_->height, bgr);
    }
    else if (impl_->pixel_format == V4L2_PIX_FMT_MJPEG)
    {
        ok = MjpegToBgr(data, used, bgr);
    }
    else
    {
        printf("v4l2: unexpected frame size %d\n", (int)used);
    }

    if (IoControl(impl_->fd, VIDIOC_QBUF, &buf) < 0)
        printf("v4l2: VIDIOC_QBUF failed: %s\n", strerror(errno));

    return ok;
}

int V4l2UsbCamera::Width() const
{
    return impl_->width;
}

int V4l2UsbCamera::Height() const
{
    return impl_->height;
}
