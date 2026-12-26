#include "npu/rknn_model.h"

#include <stdio.h>
#include <string.h>

RknnModel::RknnModel()
    : context_(0)
{
}

RknnModel::~RknnModel()
{
    Release();
}

uint32_t RknnModel::ElementSize(rknn_tensor_type type)
{
    switch (type)
    {
        case RKNN_TENSOR_INT16:
        case RKNN_TENSOR_UINT16:
        case RKNN_TENSOR_FLOAT16:
            return 2;
        case RKNN_TENSOR_INT32:
        case RKNN_TENSOR_UINT32:
        case RKNN_TENSOR_FLOAT32:
            return 4;
        default:
            return 1;
    }
}

std::string RknnModel::TypeString(rknn_tensor_type type)
{
    return get_type_string(type);
}

std::string RknnModel::FormatString(rknn_tensor_format format)
{
    return get_format_string(format);
}

void RknnModel::DumpTensorAttr(const rknn_tensor_attr& attr)
{
    printf("  idx=%d name=%s dims=[%d,%d,%d,%d] n_elems=%d "
           "size=%d fmt=%s type=%s zp=%d scale=%f\n",
           attr.index, attr.name,
           attr.dims[0], attr.dims[1], attr.dims[2], attr.dims[3],
           attr.n_elems, attr.size, FormatString(attr.fmt).c_str(),
           TypeString(attr.type).c_str(), attr.zp, attr.scale);
}

bool RknnModel::CheckTensorIndex(uint32_t index, uint32_t count) const
{
    return index < count;
}

bool RknnModel::Load(const std::string& path,
                     uint32_t expected_inputs,
                     uint32_t expected_outputs,
                     std::string& error)
{
    Release();

    int result = rknn_init(&context_, (char*)path.c_str(), 0, 0, NULL);
    if (result < 0)
    {
        context_ = 0;
        error = "rknn_init failed: " + std::to_string(result);
        return false;
    }

    rknn_input_output_num io_num;
    result = rknn_query(context_, RKNN_QUERY_IN_OUT_NUM,
                        &io_num, sizeof(io_num));
    if (result != RKNN_SUCC)
    {
        error = "RKNN_QUERY_IN_OUT_NUM failed";
        Release();
        return false;
    }
    printf("RKNN input/output: %u/%u\n",
           io_num.n_input, io_num.n_output);
    if (io_num.n_input != expected_inputs ||
        io_num.n_output != expected_outputs)
    {
        error = "unexpected RKNN input/output count";
        Release();
        return false;
    }

    input_attrs_.resize(io_num.n_input);
    output_attrs_.resize(io_num.n_output);
    if (!QueryTensorAttributes(error))
    {
        Release();
        return false;
    }

    input_mems_.assign(io_num.n_input, NULL);
    output_mems_.assign(io_num.n_output, NULL);
    return true;
}

bool RknnModel::QueryTensorAttributes(std::string& error)
{
    for (uint32_t i = 0; i < input_attrs_.size(); ++i)
    {
        memset(&input_attrs_[i], 0, sizeof(rknn_tensor_attr));
        input_attrs_[i].index = i;
        int result = rknn_query(context_, RKNN_QUERY_NATIVE_INPUT_ATTR,
                                &input_attrs_[i],
                                sizeof(rknn_tensor_attr));
        if (result != RKNN_SUCC)
        {
            error = "RKNN native input query failed";
            return false;
        }
        printf("input %u:\n", i);
        DumpTensorAttr(input_attrs_[i]);
    }

    for (uint32_t i = 0; i < output_attrs_.size(); ++i)
    {
        memset(&output_attrs_[i], 0, sizeof(rknn_tensor_attr));
        output_attrs_[i].index = i;
        int result = rknn_query(context_,
                                RKNN_QUERY_NATIVE_NHWC_OUTPUT_ATTR,
                                &output_attrs_[i],
                                sizeof(rknn_tensor_attr));
        if (result != RKNN_SUCC)
        {
            error = "RKNN native output query failed";
            return false;
        }
        printf("output %u:\n", i);
        DumpTensorAttr(output_attrs_[i]);
    }
    return true;
}

bool RknnModel::SetInputTypeFormat(uint32_t index,
                                   rknn_tensor_type type,
                                   rknn_tensor_format format)
{
    if (!CheckTensorIndex(index, InputCount()))
        return false;
    input_attrs_[index].type = type;
    input_attrs_[index].fmt = format;
    return true;
}

bool RknnModel::AllocateTensorMemories(std::string& error)
{
    if (!IsLoaded())
    {
        error = "RKNN model is not loaded";
        return false;
    }

    for (uint32_t i = 0; i < input_attrs_.size(); ++i)
    {
        input_mems_[i] = rknn_create_mem(
            context_, input_attrs_[i].size_with_stride);
        if (input_mems_[i] == NULL)
        {
            error = "RKNN input memory allocation failed";
            return false;
        }
        int result = rknn_set_io_mem(
            context_, input_mems_[i], &input_attrs_[i]);
        if (result < 0)
        {
            error = "RKNN input set_io_mem failed";
            return false;
        }
    }

    for (uint32_t i = 0; i < output_attrs_.size(); ++i)
    {
        output_mems_[i] = rknn_create_mem(
            context_, output_attrs_[i].size_with_stride);
        if (output_mems_[i] == NULL)
        {
            error = "RKNN output memory allocation failed";
            return false;
        }
        int result = rknn_set_io_mem(
            context_, output_mems_[i], &output_attrs_[i]);
        if (result < 0)
        {
            error = "RKNN output set_io_mem failed";
            return false;
        }
    }
    return true;
}

bool RknnModel::Run(std::string& error)
{
    int result = rknn_run(context_, NULL);
    if (result < 0)
    {
        error = "rknn_run failed: " + std::to_string(result);
        return false;
    }
    return true;
}

const rknn_tensor_attr& RknnModel::InputAttr(uint32_t index) const
{
    return input_attrs_.at(index);
}

rknn_tensor_attr& RknnModel::MutableInputAttr(uint32_t index)
{
    return input_attrs_.at(index);
}

const rknn_tensor_attr& RknnModel::OutputAttr(uint32_t index) const
{
    return output_attrs_.at(index);
}

void* RknnModel::InputData(uint32_t index) const
{
    if (!CheckTensorIndex(index, (uint32_t)input_mems_.size()) ||
        input_mems_[index] == NULL)
        return NULL;
    return input_mems_[index]->virt_addr;
}

void* RknnModel::OutputData(uint32_t index) const
{
    if (!CheckTensorIndex(index, (uint32_t)output_mems_.size()) ||
        output_mems_[index] == NULL)
        return NULL;
    return output_mems_[index]->virt_addr;
}

void RknnModel::DestroyTensorMemories()
{
    for (size_t i = 0; i < input_mems_.size(); ++i)
    {
        if (input_mems_[i] != NULL && context_ != 0)
            rknn_destroy_mem(context_, input_mems_[i]);
        input_mems_[i] = NULL;
    }
    for (size_t i = 0; i < output_mems_.size(); ++i)
    {
        if (output_mems_[i] != NULL && context_ != 0)
            rknn_destroy_mem(context_, output_mems_[i]);
        output_mems_[i] = NULL;
    }
}

void RknnModel::Release()
{
    DestroyTensorMemories();
    input_mems_.clear();
    output_mems_.clear();
    input_attrs_.clear();
    output_attrs_.clear();
    if (context_ != 0)
        rknn_destroy(context_);
    context_ = 0;
}
