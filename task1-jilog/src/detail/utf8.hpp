#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace jilog::detail {

struct decoded {
    char32_t code_point = 0;
    std::size_t length = 0;
    bool ok = false;
};

// Строгое декодирование одной UTF-8 последовательности в позиции pos.
// Отвергает обрезанные/overlong последовательности, суррогаты и коды > U+10FFFF.
inline decoded decode_utf8(std::string_view text, std::size_t pos) {
    if (pos >= text.size()) {
        return {};
    }
    const auto b0 = static_cast<unsigned char>(text[pos]);
    if (b0 < 0x80) {
        return {static_cast<char32_t>(b0), 1, true};
    }

    std::size_t length = 0;
    char32_t code_point = 0;
    if ((b0 & 0xE0) == 0xC0) {
        length = 2;
        code_point = b0 & 0x1Fu;
    } else if ((b0 & 0xF0) == 0xE0) {
        length = 3;
        code_point = b0 & 0x0Fu;
    } else if ((b0 & 0xF8) == 0xF0) {
        length = 4;
        code_point = b0 & 0x07u;
    } else {
        return {};
    }

    if (pos + length > text.size()) {
        return {};
    }
    for (std::size_t i = 1; i < length; ++i) {
        const auto b = static_cast<unsigned char>(text[pos + i]);
        if ((b & 0xC0) != 0x80) {
            return {};
        }
        code_point = (code_point << 6) | (b & 0x3Fu);
    }

    if (length == 2 && code_point < 0x80) {
        return {};
    }
    if (length == 3 && code_point < 0x800) {
        return {};
    }
    if (length == 4 && code_point < 0x10000) {
        return {};
    }
    if (code_point > 0x10FFFF) {
        return {};
    }
    if (code_point >= 0xD800 && code_point <= 0xDFFF) {
        return {};
    }
    return {code_point, length, true};
}

inline void append_utf8(std::string& out, char32_t code_point) {
    if (code_point < 0x80) {
        out.push_back(static_cast<char>(code_point));
    } else if (code_point < 0x800) {
        out.push_back(static_cast<char>(0xC0u | (code_point >> 6)));
        out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    } else if (code_point < 0x10000) {
        out.push_back(static_cast<char>(0xE0u | (code_point >> 12)));
        out.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (code_point >> 18)));
        out.push_back(static_cast<char>(0x80u | ((code_point >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    }
}

} // namespace jilog::detail
