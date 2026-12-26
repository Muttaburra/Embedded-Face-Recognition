#ifndef LUCKFOX_RKNN_MODEL_H
#define LUCKFOX_RKNN_MODEL_H

#include <string>
#include <vector>

#include "rknn_api.h"

class RknnModel
{
public:
    /// @brief 创建空白 RKNN 模型对象
    /// @return 无
    RknnModel();

    /// @brief 释放模型并销毁 RKNN 上下文
    /// @return 无
    ~RknnModel();

    /// @brief 禁止拷贝构造
    /// @param other 被禁用的源对象
    /// @return 无
    RknnModel(const RknnModel&) = delete;

    /// @brief 禁止拷贝赋值
    /// @param other 被禁用的源对象
    /// @return 当前对象引用
    RknnModel& operator=(const RknnModel&) = delete;

    /// @brief 加载 RKNN 模型并校验输入输出数量
    /// @param path 模型文件路径
    /// @param expected_inputs 期望输入数量
    /// @param expected_outputs 期望输出数量
    /// @param error 失败时写入错误信息
    /// @return 加载成功返回 true，失败返回 false
    bool Load(const std::string& path,
              uint32_t expected_inputs,
              uint32_t expected_outputs,
              std::string& error);

    /// @brief 释放模型、张量属性和内存
    /// @return 无
    void Release();

    /// @brief 设置输入张量类型和格式
    /// @param index 输入张量索引
    /// @param type 张量数据类型
    /// @param format 张量布局格式
    /// @return 设置成功返回 true，失败返回 false
    bool SetInputTypeFormat(uint32_t index,
                            rknn_tensor_type type,
                            rknn_tensor_format format);

    /// @brief 为输入输出分配零拷贝内存
    /// @param error 失败时写入错误信息
    /// @return 分配成功返回 true，失败返回 false
    bool AllocateTensorMemories(std::string& error);

    /// @brief 执行一次模型推理
    /// @param error 失败时写入错误信息
    /// @return 推理成功返回 true，失败返回 false
    bool Run(std::string& error);

    /// @brief 判断模型是否已加载
    /// @return 已加载返回 true，否则返回 false
    bool IsLoaded() const { return context_ != 0; }

    /// @brief 获取 RKNN 上下文
    /// @return RKNN 上下文句柄
    rknn_context Context() const { return context_; }

    /// @brief 获取输入张量数量
    /// @return 输入数量
    uint32_t InputCount() const { return (uint32_t)input_attrs_.size(); }

    /// @brief 获取输出张量数量
    /// @return 输出数量
    uint32_t OutputCount() const { return (uint32_t)output_attrs_.size(); }

    /// @brief 获取只读输入张量属性
    /// @param index 输入张量索引
    /// @return 输入属性引用
    const rknn_tensor_attr& InputAttr(uint32_t index) const;

    /// @brief 获取可修改输入张量属性
    /// @param index 输入张量索引
    /// @return 输入属性引用
    rknn_tensor_attr& MutableInputAttr(uint32_t index);

    /// @brief 获取只读输出张量属性
    /// @param index 输出张量索引
    /// @return 输出属性引用
    const rknn_tensor_attr& OutputAttr(uint32_t index) const;

    /// @brief 获取输入内存虚拟地址
    /// @param index 输入张量索引
    /// @return 输入数据指针，无效时返回空指针
    void* InputData(uint32_t index) const;

    /// @brief 获取输出内存虚拟地址
    /// @param index 输出张量索引
    /// @return 输出数据指针，无效时返回空指针
    void* OutputData(uint32_t index) const;

    /// @brief 获取张量类型对应的元素字节数
    /// @param type 张量数据类型
    /// @return 元素字节数
    static uint32_t ElementSize(rknn_tensor_type type);

    /// @brief 获取张量类型名称
    /// @param type 张量数据类型
    /// @return 类型名称字符串
    static std::string TypeString(rknn_tensor_type type);

    /// @brief 获取张量格式名称
    /// @param format 张量布局格式
    /// @return 格式名称字符串
    static std::string FormatString(rknn_tensor_format format);

private:
    /// @brief 查询输入输出张量属性
    /// @param error 失败时写入错误信息
    /// @return 查询成功返回 true，失败返回 false
    bool QueryTensorAttributes(std::string& error);

    /// @brief 销毁已分配的张量内存
    /// @return 无
    void DestroyTensorMemories();

    /// @brief 打印张量属性
    /// @param attr 张量属性
    /// @return 无
    static void DumpTensorAttr(const rknn_tensor_attr& attr);

    /// @brief 检查张量索引是否合法
    /// @param index 张量索引
    /// @param count 张量数量
    /// @return 合法返回 true，否则返回 false
    bool CheckTensorIndex(uint32_t index, uint32_t count) const;

    rknn_context context_;
    std::vector<rknn_tensor_attr> input_attrs_;
    std::vector<rknn_tensor_attr> output_attrs_;
    std::vector<rknn_tensor_mem*> input_mems_;
    std::vector<rknn_tensor_mem*> output_mems_;
};

#endif
