#ifndef LUCKFOX_RKNN_TENSOR_READER_H
#define LUCKFOX_RKNN_TENSOR_READER_H

#include <stddef.h>
#include <stdint.h>

#include "rknn_api.h"

class RknnTensorReader
{
public:
    /// @brief 按张量类型读取指定索引的浮点值
    /// @param attr 张量属性
    /// @param base 张量原始数据指针
    /// @param index 元素索引
    /// @return 转换后的浮点值
    static float Read(const rknn_tensor_attr& attr,
                      const uint8_t* base,
                      size_t index);

private:
    /// @brief 将 IEEE 754 half 浮点转换为 float
    /// @param value half 精度位模式
    /// @return 单精度浮点值
    static float HalfToFloat(uint16_t value);
};

#endif
