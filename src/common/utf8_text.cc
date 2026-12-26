#include "common/utf8_text.h"

#include <cstdio>

namespace
{
const size_t kMaxNameCharacters = 16;
}

bool Utf8Text::NextCodePoint(const std::string& text,
                             size_t& offset,
                             uint32_t& code_point)
{
    if (offset >= text.size())
        return false;

    const unsigned char* bytes =
        reinterpret_cast<const unsigned char*>(text.data());
    size_t position = offset;
    unsigned char first = bytes[position];
    size_t length = 0;
    uint32_t value = 0;
    uint32_t minimum = 0;

    if (first < 0x80)
    {
        length = 1;
        value = first;
        minimum = 0;
    }
    else if ((first & 0xE0) == 0xC0)
    {
        length = 2;
        value = first & 0x1F;
        minimum = 0x80;
    }
    else if ((first & 0xF0) == 0xE0)
    {
        length = 3;
        value = first & 0x0F;
        minimum = 0x800;
    }
    else if ((first & 0xF8) == 0xF0)
    {
        length = 4;
        value = first & 0x07;
        minimum = 0x10000;
    }
    else
    {
        return false;
    }

    if (position + length > text.size())
        return false;
    for (size_t i = 1; i < length; ++i)
    {
        unsigned char next = bytes[position + i];
        if ((next & 0xC0) != 0x80)
            return false;
        value = (value << 6) | (next & 0x3F);
    }
    if ((length > 1 && value < minimum) ||
        value > 0x10FFFF ||
        (value >= 0xD800 && value <= 0xDFFF))
    {
        return false;
    }

    offset = position + length;
    code_point = value;
    return true;
}

bool Utf8Text::ValidateName(const std::string& name,
                            std::string& error)
{
    if (name.empty())
    {
        error = "name cannot be empty";
        return false;
    }

    size_t offset = 0;
    size_t count = 0;
    while (offset < name.size())
    {
        uint32_t code_point = 0;
        if (!NextCodePoint(name, offset, code_point))
        {
            error = "name is not valid UTF-8";
            return false;
        }
        if (!IsAsciiNameCharacter(code_point) &&
            !IsChineseCharacter(code_point))
        {
            error = "name may contain only letters, digits and Chinese Han characters";
            return false;
        }
        ++count;
        if (count > kMaxNameCharacters)
        {
            error = "name cannot exceed 16 Unicode characters";
            return false;
        }
    }

    error.clear();
    return true;
}

size_t Utf8Text::CodePointCount(const std::string& text)
{
    size_t offset = 0;
    size_t count = 0;
    while (offset < text.size())
    {
        uint32_t code_point = 0;
        if (!NextCodePoint(text, offset, code_point))
            return 0;
        ++count;
    }
    return count;
}

bool Utf8Text::IsAsciiNameCharacter(uint32_t code_point)
{
    return (code_point >= 'A' && code_point <= 'Z') ||
           (code_point >= 'a' && code_point <= 'z') ||
           (code_point >= '0' && code_point <= '9');
}

bool Utf8Text::IsChineseCharacter(uint32_t code_point)
{
    return (code_point >= 0x3400 && code_point <= 0x4DBF) ||
           (code_point >= 0x4E00 && code_point <= 0x9FFF) ||
           (code_point >= 0xF900 && code_point <= 0xFAFF) ||
           (code_point >= 0x20000 && code_point <= 0x2FA1F) ||
           (code_point >= 0x30000 && code_point <= 0x323AF);
}
