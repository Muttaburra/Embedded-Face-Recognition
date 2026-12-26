#ifndef LUCKFOX_RKNN_UTF8_TEXT_H
#define LUCKFOX_RKNN_UTF8_TEXT_H

#include <cstddef>
#include <cstdint>
#include <string>

class Utf8Text
{
public:
    /// @brief 从文本中读取下一个 UTF-8 码点
    /// @param text UTF-8 文本
    /// @param offset 当前字节偏移，读取后更新
    /// @param code_point 输出的 Unicode 码点
    /// @return 读取成功返回 true，失败返回 false
    static bool NextCodePoint(const std::string& text,
                              size_t& offset,
                              uint32_t& code_point);

    /// @brief 校验注册姓名是否符合规则
    /// @param name 待校验姓名
    /// @param error 失败时写入错误信息
    /// @return 姓名合法返回 true，失败返回 false
    static bool ValidateName(const std::string& name,
                             std::string& error);

    /// @brief 统计 UTF-8 文本中的码点数量
    /// @param text UTF-8 文本
    /// @return 码点数量
    static size_t CodePointCount(const std::string& text);

private:
    /// @brief 判断码点是否为允许的 ASCII 姓名字符
    /// @param code_point Unicode 码点
    /// @return 允许返回 true，否则返回 false
    static bool IsAsciiNameCharacter(uint32_t code_point);

    /// @brief 判断码点是否为中文字符
    /// @param code_point Unicode 码点
    /// @return 是中文字符返回 true，否则返回 false
    static bool IsChineseCharacter(uint32_t code_point);
};

#endif
