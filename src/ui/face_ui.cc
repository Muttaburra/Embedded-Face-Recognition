#include "ui/face_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <opencv2/imgproc.hpp>

#include "ui/freetype_text_renderer.h"

void OverlayRenderer::PutCenteredText(cv::Mat& canvas,
                                      const std::string& text,
                                      int y,
                                      double preferred_scale,
                                      const cv::Scalar& color,
                                      int thickness,
                                      FreeTypeTextRenderer* text_renderer)
{
    if (text_renderer != NULL && text_renderer->IsInitialized())
    {
        cv::Size size = text_renderer->Measure(text);
        if (size.width <= 0 || size.height <= 0)
            return;
        int x = std::max(8, (canvas.cols - size.width) / 2);
        int top = y - size.height / 2;
        top = std::max(0, std::min(top, canvas.rows - size.height));
        text_renderer->Draw(canvas, text, cv::Point(x, top), color);
        return;
    }

    int baseline = 0;
    cv::Size size = cv::getTextSize(
        text, cv::FONT_HERSHEY_SIMPLEX, preferred_scale, thickness, &baseline);
    double scale = preferred_scale;
    int max_width = std::max(1, canvas.cols - 16);
    if (size.width > max_width)
        scale *= (double)max_width / (double)size.width;
    scale = std::max(0.3, scale);
    size = cv::getTextSize(
        text, cv::FONT_HERSHEY_SIMPLEX, scale, thickness, &baseline);
    int x = std::max(8, (canvas.cols - size.width) / 2);
    cv::putText(canvas, text, cv::Point(x, y),
                cv::FONT_HERSHEY_SIMPLEX, scale, color, thickness);
}

void OverlayRenderer::DrawStatus(Framebuffer& fb, cv::Mat& canvas,
                                 const std::string& line1,
                                 const std::string& line2,
                                 FreeTypeTextRenderer* text_renderer)
{
    canvas.setTo(cv::Scalar(0, 0, 0));
    int y = canvas.rows / 2 - (line2.empty() ? 0 : 10);
    PutCenteredText(canvas, line1, y, 0.65,
                    cv::Scalar(0, 255, 255), 2, text_renderer);
    if (!line2.empty())
        PutCenteredText(canvas, line2, y + 28, 0.45,
                        cv::Scalar(220, 220, 220), 1, text_renderer);
    fb.draw(canvas);
}

DisplayMapping OverlayRenderer::Letterbox(const cv::Mat& source,
                                          cv::Mat& display)
{
    DisplayMapping mapping = {1.f, 0, 0};
    if (source.empty() || display.empty())
        return mapping;

    mapping.scale =
        std::min((float)display.cols / (float)source.cols,
                 (float)display.rows / (float)source.rows);
    int new_w = std::max(
        1, (int)lroundf((float)source.cols * mapping.scale));
    int new_h = std::max(
        1, (int)lroundf((float)source.rows * mapping.scale));
    cv::Mat resized;
    cv::resize(source, resized, cv::Size(new_w, new_h),
               0, 0, cv::INTER_LINEAR);
    display.setTo(cv::Scalar(114, 114, 114));
    mapping.pad_x = (display.cols - new_w) / 2;
    mapping.pad_y = (display.rows - new_h) / 2;
    resized.copyTo(display(
        cv::Rect(mapping.pad_x, mapping.pad_y, new_w, new_h)));
    return mapping;
}

void OverlayRenderer::DrawTrackedFace(cv::Mat& display,
                                      const FaceBox& face,
                                      const DisplayMapping& mapping,
                                      const cv::Scalar& color,
                                      const std::string& label,
                                      FreeTypeTextRenderer* text_renderer)
{
    int left = (int)lroundf(mapping.pad_x + face.left * mapping.scale);
    int top = (int)lroundf(mapping.pad_y + face.top * mapping.scale);
    int right = (int)lroundf(mapping.pad_x + face.right * mapping.scale);
    int bottom = (int)lroundf(mapping.pad_y + face.bottom * mapping.scale);
    left = std::max(0, std::min(left, display.cols - 1));
    top = std::max(0, std::min(top, display.rows - 1));
    right = std::max(0, std::min(right, display.cols - 1));
    bottom = std::max(0, std::min(bottom, display.rows - 1));
    if (right <= left || bottom <= top)
        return;

    cv::rectangle(display, cv::Point(left, top),
                  cv::Point(right, bottom), color, 2);
    if (label.empty())
        return;

    if (text_renderer != NULL && text_renderer->IsInitialized())
    {
        cv::Size text_size = text_renderer->Measure(label);
        if (text_size.width <= 0 || text_size.height <= 0)
            return;

        int text_x = left;
        int text_y = top - text_size.height - 2;
        if (text_y < 0)
            text_y = bottom + 2;
        text_x = std::min(std::max(0, text_x),
                          std::max(0, display.cols - text_size.width));
        text_y = std::min(std::max(0, text_y),
                          std::max(0, display.rows - text_size.height));
        text_renderer->Draw(display, label,
                            cv::Point(text_x, text_y), color);
        return;
    }

    double font_scale = 0.55;
    const int thickness = 1;
    int baseline = 0;
    cv::Size text_size = cv::getTextSize(
        label, cv::FONT_HERSHEY_SIMPLEX, font_scale, thickness, &baseline);
    int available_width = std::max(1, display.cols - left - 1);
    if (text_size.width > available_width)
        font_scale *= (double)available_width / (double)text_size.width;
    font_scale = std::max(0.3, font_scale);
    text_size = cv::getTextSize(
        label, cv::FONT_HERSHEY_SIMPLEX, font_scale, thickness, &baseline);
    int text_x = left;
    int text_y = top - 7;
    if (text_y < text_size.height + 2)
        text_y = bottom + text_size.height + 4;
    text_x = std::min(std::max(0, text_x),
                      std::max(0, display.cols - text_size.width - 1));

    cv::putText(display, label, cv::Point(text_x + 1, text_y + 1),
                cv::FONT_HERSHEY_SIMPLEX, font_scale,
                cv::Scalar(0, 0, 0), thickness + 1);
    cv::putText(display, label, cv::Point(text_x, text_y),
                cv::FONT_HERSHEY_SIMPLEX, font_scale, color, thickness);
}
