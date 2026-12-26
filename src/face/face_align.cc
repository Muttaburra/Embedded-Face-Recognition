#include "face/face_align.h"

#include <cmath>

#include <opencv2/imgproc.hpp>

bool FaceAligner::Align(const cv::Mat& image, const float landmarks[10],
                        int output_size, cv::Mat& aligned)
{
    static const float kTemplatePoints[5][2] = {
        {38.2946f, 51.6963f},
        {73.5318f, 51.5014f},
        {56.0252f, 71.7366f},
        {41.5493f, 92.3655f},
        {70.7299f, 92.2041f},
    };
    if (image.empty() || landmarks == NULL || output_size <= 0)
        return false;

    cv::Point2f source[5];
    cv::Point2f target[5];
    float mean_sx = 0.f;
    float mean_sy = 0.f;
    float mean_tx = 0.f;
    float mean_ty = 0.f;
    float template_scale = (float)output_size / 112.f;

    for (int i = 0; i < 5; ++i)
    {
        source[i] = cv::Point2f(landmarks[i * 2], landmarks[i * 2 + 1]);
        target[i] = cv::Point2f(kTemplatePoints[i][0] * template_scale,
                                kTemplatePoints[i][1] * template_scale);
        if (!std::isfinite(source[i].x) || !std::isfinite(source[i].y))
            return false;
        mean_sx += source[i].x;
        mean_sy += source[i].y;
        mean_tx += target[i].x;
        mean_ty += target[i].y;
    }
    mean_sx /= 5.f;
    mean_sy /= 5.f;
    mean_tx /= 5.f;
    mean_ty /= 5.f;

    float denominator = 0.f;
    float a_numerator = 0.f;
    float b_numerator = 0.f;
    for (int i = 0; i < 5; ++i)
    {
        float sx = source[i].x - mean_sx;
        float sy = source[i].y - mean_sy;
        float tx = target[i].x - mean_tx;
        float ty = target[i].y - mean_ty;
        denominator += sx * sx + sy * sy;
        a_numerator += sx * tx + sy * ty;
        b_numerator += sx * ty - sy * tx;
    }
    if (denominator <= 1e-6f)
        return false;

    float a = a_numerator / denominator;
    float b = b_numerator / denominator;
    float scale = std::sqrt(a * a + b * b);
    if (!std::isfinite(scale) || scale < 0.01f || scale > 20.f)
        return false;

    cv::Mat transform = (cv::Mat_<float>(2, 3) <<
        a, -b, mean_tx - a * mean_sx + b * mean_sy,
        b,  a, mean_ty - b * mean_sx - a * mean_sy);
    cv::warpAffine(image, aligned, transform,
                   cv::Size(output_size, output_size),
                   cv::INTER_LINEAR, cv::BORDER_CONSTANT,
                   cv::Scalar(0, 0, 0));
    return !aligned.empty();
}
