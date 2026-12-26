#include "framebuffer.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <opencv2/imgproc.hpp>

uint8_t Framebuffer::Rgb888ToRgb332(uint32_t color)
{
    return ((color >> 19) & 0xE0) |
           ((color >> 13) & 0x1C) |
           ((color >> 6) & 0x03);
}

uint16_t Framebuffer::Rgb888ToRgb565(uint32_t color)
{
    return ((color >> 8) & 0xF800) |
           ((color >> 5) & 0x07E0) |
           ((color >> 3) & 0x001F);
}

uint32_t Framebuffer::ShiftComponent(uint8_t value,
                                     uint32_t length,
                                     uint32_t offset)
{
    if (length == 0)
        return 0;
    if (length >= 8)
        return (uint32_t)value << offset;
    return (uint32_t)(value >> (8 - length)) << offset;
}

uint32_t Framebuffer::Rgb888ToFramebufferPixel(
    uint8_t r, uint8_t g, uint8_t b,
    const struct fb_var_screeninfo &var)
{
    uint32_t pixel = 0;

    pixel |= ShiftComponent(r, var.red.length, var.red.offset);
    pixel |= ShiftComponent(g, var.green.length, var.green.offset);
    pixel |= ShiftComponent(b, var.blue.length, var.blue.offset);
    pixel |= ShiftComponent(0xFF, var.transp.length, var.transp.offset);

    return pixel;
}

Framebuffer::Framebuffer(const char *path)
    : fd_(-1),
      mem_(nullptr),
      memSize_(0),
      visibleSize_(0),
      width_(0),
      height_(0),
      bpp_(0),
      lineLength_(0),
      valid_(false)
{
    memset(&fix_, 0, sizeof(fix_));
    memset(&var_, 0, sizeof(var_));
    valid_ = init(path);
}

Framebuffer::~Framebuffer()
{
    if (mem_ != nullptr)
        munmap(mem_, memSize_);
    if (fd_ >= 0)
        ::close(fd_);
}

bool Framebuffer::init(const char *path)
{
    fd_ = ::open(path, O_RDWR);
    if (fd_ < 0)
        return false;

    if (ioctl(fd_, FBIOGET_VSCREENINFO, &var_) < 0)
    {
        perror("FBIOGET_VSCREENINFO");
        return false;
    }

    if (ioctl(fd_, FBIOGET_FSCREENINFO, &fix_) < 0)
    {
        perror("FBIOGET_FSCREENINFO");
        return false;
    }

    width_ = var_.xres;
    height_ = var_.yres;
    bpp_ = var_.bits_per_pixel;
    lineLength_ = fix_.line_length > 0 ? fix_.line_length
                                       : width_ * bpp_ / 8;
    visibleSize_ = (size_t)lineLength_ * (size_t)height_;

    if (fix_.smem_len < visibleSize_)
        return false;

    memSize_ = fix_.smem_len;
    mem_ = (uint8_t *)mmap(nullptr, memSize_, PROT_READ | PROT_WRITE,
                           MAP_SHARED, fd_, 0);
    if (mem_ == MAP_FAILED)
    {
        mem_ = nullptr;
        perror("mmap");
        return false;
    }

    printf("framebuffer %s: %dx%d, %dbpp, line %d\n",
           path, width_, height_, bpp_, lineLength_);
    return true;
}

int Framebuffer::clear(uint32_t color)
{
    if (!valid_)
        return -1;

    if (color == 0)
    {
        memset(mem_, 0, visibleSize_);
        return 0;
    }

    if (bpp_ == 8)
    {
        memset(mem_, Rgb888ToRgb332(color), visibleSize_);
    }
    else if (bpp_ == 16)
    {
        uint16_t value = Rgb888ToRgb565(color);
        uint16_t *pixel = (uint16_t *)mem_;
        for (size_t i = 0; i < visibleSize_ / 2; i++)
            pixel[i] = value;
    }
    else if (bpp_ == 32)
    {
        uint32_t value = Rgb888ToFramebufferPixel(
            (color >> 16) & 0xFF, (color >> 8) & 0xFF,
            color & 0xFF, var_);
        uint32_t *pixel = (uint32_t *)mem_;
        for (size_t i = 0; i < visibleSize_ / 4; i++)
            pixel[i] = value;
    }
    else
    {
        return -1;
    }

    return 0;
}

int Framebuffer::draw(const cv::Mat &bgr, int x, int y,
                      int dstWidth, int dstHeight)
{
    if (!valid_ || bgr.empty() || bgr.type() != CV_8UC3)
        return -1;

    int dstW = dstWidth > 0 ? dstWidth : bgr.cols;
    int dstH = dstHeight > 0 ? dstHeight : bgr.rows;

    if (dstWidth <= 0 && bgr.cols > width_)
        dstW = width_;
    if (dstHeight <= 0 && bgr.rows > height_)
        dstH = height_;

    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x >= width_ || y >= height_)
        return -1;

    if (x + dstW > width_)
        dstW = width_ - x;
    if (y + dstH > height_)
        dstH = height_ - y;
    if (dstW <= 0 || dstH <= 0)
        return -1;

    cv::Mat scaled = bgr;
    if (dstW != bgr.cols || dstH != bgr.rows)
        cv::resize(bgr, scaled, cv::Size(dstW, dstH), 0, 0, cv::INTER_LINEAR);

    return drawNative(scaled, x, y);
}

int Framebuffer::drawNative(const cv::Mat &scaled, int x, int y)
{
    const int imgWidth = scaled.cols;
    const int imgHeight = scaled.rows;

    if (bpp_ == 16)
    {
        cv::Mat rgb565;
        cv::cvtColor(scaled, rgb565, cv::COLOR_BGR2BGR565);

        for (int row = 0; row < imgHeight; row++)
        {
            uint8_t *dst = mem_ + (size_t)(y + row) * lineLength_
                           + (size_t)x * 2;
            memcpy(dst, rgb565.ptr(row), (size_t)imgWidth * 2);
        }
        return 0;
    }

    if (bpp_ == 24)
    {
        for (int row = 0; row < imgHeight; row++)
        {
            const uint8_t *src = scaled.ptr(row);
            uint8_t *dst = mem_ + (size_t)(y + row) * lineLength_
                           + (size_t)x * 3;

            for (int col = 0; col < imgWidth; col++)
            {
                uint8_t b = src[col * 3 + 0];
                uint8_t g = src[col * 3 + 1];
                uint8_t r = src[col * 3 + 2];
                uint32_t pixel = Rgb888ToFramebufferPixel(r, g, b, var_);
                dst[col * 3 + 0] = pixel & 0xFF;
                dst[col * 3 + 1] = (pixel >> 8) & 0xFF;
                dst[col * 3 + 2] = (pixel >> 16) & 0xFF;
            }
        }
        return 0;
    }

    if (bpp_ == 32)
    {
        for (int row = 0; row < imgHeight; row++)
        {
            const uint8_t *src = scaled.ptr(row);
            uint8_t *dst = mem_ + (size_t)(y + row) * lineLength_
                           + (size_t)x * 4;

            for (int col = 0; col < imgWidth; col++)
            {
                uint8_t b = src[col * 3 + 0];
                uint8_t g = src[col * 3 + 1];
                uint8_t r = src[col * 3 + 2];
                uint32_t pixel = Rgb888ToFramebufferPixel(r, g, b, var_);
                *(uint32_t *)(dst + (size_t)col * 4) = pixel;
            }
        }
        return 0;
    }

    if (bpp_ == 8)
    {
        for (int row = 0; row < imgHeight; row++)
        {
            const uint8_t *src = scaled.ptr(row);
            uint8_t *dst = mem_ + (size_t)(y + row) * lineLength_
                           + (size_t)x;

            for (int col = 0; col < imgWidth; col++)
            {
                uint8_t b = src[col * 3 + 0];
                uint8_t g = src[col * 3 + 1];
                uint8_t r = src[col * 3 + 2];
                uint32_t color = (0xFF << 24) | (r << 16) | (g << 8) | b;
                dst[col] = Rgb888ToRgb332(color);
            }
        }
        return 0;
    }

    fprintf(stderr, "unsupported framebuffer bpp %d\n", bpp_);
    return -1;
}

std::unique_ptr<Framebuffer> FramebufferFactory::open(const char *path)
{
    std::unique_ptr<Framebuffer> fb(new Framebuffer(path));
    if (!fb->isValid())
        return nullptr;
    return fb;
}

std::unique_ptr<Framebuffer> FramebufferFactory::openAny()
{
    for (int i = 0; i < 4; i++)
    {
        char path[32];
        snprintf(path, sizeof(path), "/dev/fb%d", i);
        std::unique_ptr<Framebuffer> fb = open(path);
        if (fb && (fb->bitsPerPixel() == 8 ||
                   fb->bitsPerPixel() == 16 ||
                   fb->bitsPerPixel() == 24 ||
                   fb->bitsPerPixel() == 32))
            return fb;
    }
    return nullptr;
}
