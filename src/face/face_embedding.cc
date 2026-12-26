#include "face/face_embedding.h"

#include <math.h>

#include <algorithm>

#include <opencv2/imgproc.hpp>

#include "npu/rknn_tensor_reader.h"

FaceEmbedding::FaceEmbedding()
    : width_(0),
      height_(0),
      input_row_stride_(0)
{
}

bool FaceEmbedding::Load(const std::string& path, std::string& error)
{
    Release();
    if (!model_.Load(path, 1, 1, error))
        return false;
    if (!model_.SetInputTypeFormat(
            0, RKNN_TENSOR_UINT8, RKNN_TENSOR_NHWC))
    {
        error = "failed to configure MobileFaceNet input";
        Release();
        return false;
    }
    if (!model_.AllocateTensorMemories(error))
    {
        Release();
        return false;
    }

    const rknn_tensor_attr& input = model_.InputAttr(0);
    height_ = input.dims[1];
    width_ = input.dims[2];
    if (input.dims[3] != 3 || width_ <= 0 || height_ <= 0)
    {
        error = "unsupported MobileFaceNet input dimensions";
        Release();
        return false;
    }
    const rknn_tensor_attr& output = model_.OutputAttr(0);
    if (output.n_elems < FACE_EMBEDDING_DIM)
    {
        error = "MobileFaceNet output dimension too small";
        Release();
        return false;
    }
    int width_stride = input.w_stride > 0 ? (int)input.w_stride : width_;
    input_row_stride_ = std::max(width_, width_stride) * 3;
    printf("MobileFaceNet input: %dx%d stride=%d\n",
           width_, height_, input_row_stride_);
    return true;
}

void FaceEmbedding::Release()
{
    model_.Release();
    width_ = 0;
    height_ = 0;
    input_row_stride_ = 0;
}

bool FaceEmbedding::Extract(const cv::Mat& aligned_bgr,
                            std::vector<float>& embedding,
                            std::string& error)
{
    if (aligned_bgr.empty() || aligned_bgr.type() != CV_8UC3)
    {
        error = "invalid aligned face image";
        return false;
    }

    cv::Mat model_input(height_, width_, CV_8UC3,
                        model_.InputData(0), input_row_stride_);
    if (aligned_bgr.cols == width_ && aligned_bgr.rows == height_)
        aligned_bgr.copyTo(model_input);
    else
        cv::resize(aligned_bgr, model_input, cv::Size(width_, height_),
                   0, 0, cv::INTER_LINEAR);

    if (!model_.Run(error))
        return false;

    const rknn_tensor_attr& attr = model_.OutputAttr(0);
    const uint8_t* output = (const uint8_t*)model_.OutputData(0);
    if (output == NULL)
    {
        error = "MobileFaceNet output buffer is null";
        return false;
    }

    embedding.resize(FACE_EMBEDDING_DIM);
    double square_sum = 0.0;
    for (int i = 0; i < FACE_EMBEDDING_DIM; ++i)
    {
        embedding[i] =
            RknnTensorReader::Read(attr, output, (size_t)i);
        if (!std::isfinite(embedding[i]))
        {
            error = "invalid MobileFaceNet output value";
            return false;
        }
        square_sum += (double)embedding[i] * embedding[i];
    }
    double norm = std::sqrt(square_sum);
    if (!std::isfinite(norm) || norm <= 1e-8)
    {
        error = "invalid MobileFaceNet feature norm";
        return false;
    }
    for (int i = 0; i < FACE_EMBEDDING_DIM; ++i)
        embedding[i] = (float)(embedding[i] / norm);
    return true;
}
