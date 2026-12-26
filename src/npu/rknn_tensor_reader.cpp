#include "npu/rknn_tensor_reader.h"

#include <string.h>

float RknnTensorReader::HalfToFloat(uint16_t h)
{
    uint32_t sign = ((uint32_t)h & 0x8000u) << 16;
    uint32_t exp = ((uint32_t)h >> 10) & 0x1fu;
    uint32_t mant = (uint32_t)h & 0x3ffu;
    uint32_t bits;

    if (exp == 0)
    {
        if (mant == 0)
        {
            bits = sign;
        }
        else
        {
            exp = 127 - 15 + 1;
            while ((mant & 0x400u) == 0)
            {
                mant <<= 1;
                exp--;
            }
            mant &= 0x3ffu;
            bits = sign | (exp << 23) | (mant << 13);
        }
    }
    else if (exp == 31)
    {
        bits = sign | 0x7f800000u | (mant << 13);
    }
    else
    {
        bits = sign | ((exp - 15 + 127) << 23) | (mant << 13);
    }

    float result;
    memcpy(&result, &bits, sizeof(result));
    return result;
}

float RknnTensorReader::Read(const rknn_tensor_attr& attr,
                             const uint8_t* base,
                             size_t index)
{
    switch (attr.type)
    {
        case RKNN_TENSOR_FLOAT32:
            return ((const float*)base)[index];
        case RKNN_TENSOR_FLOAT16:
            return HalfToFloat(((const uint16_t*)base)[index]);
        case RKNN_TENSOR_INT16:
            return ((float)((const int16_t*)base)[index] -
                    (float)attr.zp) * attr.scale;
        case RKNN_TENSOR_INT32:
            return ((float)((const int32_t*)base)[index] -
                    (float)attr.zp) * attr.scale;
        case RKNN_TENSOR_UINT8:
            return ((float)base[index] - (float)attr.zp) * attr.scale;
        case RKNN_TENSOR_INT8:
        default:
            return ((float)((const int8_t*)base)[index] -
                    (float)attr.zp) * attr.scale;
    }
}
