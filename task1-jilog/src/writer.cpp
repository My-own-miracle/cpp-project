#include "jilog/writer.hpp"

#include "detail/utf8.hpp"

#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <system_error>

namespace jilog {
namespace {

constexpr const char* kHexDigits = "0123456789abcdef";

void append_u_escape(std::string& out, char32_t code_point) {
    out += "\\u";
    out.push_back(kHexDigits[(code_point >> 12) & 0xF]);
    out.push_back(kHexDigits[(code_point >> 8) & 0xF]);
    out.push_back(kHexDigits[(code_point >> 4) & 0xF]);
    out.push_back(kHexDigits[code_point & 0xF]);
}

void append_code_point_escape(std::string& out, char32_t code_point) {
    if (code_point <= 0xFFFF) {
        append_u_escape(out, code_point);
        return;
    }
    const char32_t offset = code_point - 0x10000;
    const auto high = static_cast<char32_t>(0xD800 + (offset >> 10));
    const auto low = static_cast<char32_t>(0xDC00 + (offset & 0x3FF));
    append_u_escape(out, high);
    append_u_escape(out, low);
}

// Каноническая запись числа для варианта A = 1.
std::string format_number(double value) {
    const bool negative = std::signbit(value);
    if (value == 0.0) {
        return negative ? "-0" : "0";
    }
    if (std::trunc(value) == value && std::fabs(value) < 9007199254740992.0) {
        return std::to_string(static_cast<long long>(value));
    }

    char buffer[4096];
    const auto result =
        std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
    if (result.ec != std::errc()) {
        // Сюда попадать не должны; безопасный запасной вариант.
        return std::to_string(value);
    }
    std::string text(buffer, result.ptr);
    if (std::trunc(value) == value && text.find('.') == std::string::npos) {
        text += ".0";
    }
    return text;
}

void append_quoted(std::string& out, std::string_view text, bool escape_non_ascii) {
    out.push_back('"');
    std::size_t i = 0;
    while (i < text.size()) {
        const auto byte = static_cast<unsigned char>(text[i]);
        if (byte < 0x80) {
            const char32_t code_point = byte;
            ++i;
            switch (code_point) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (code_point < 0x20) {
                    append_u_escape(out, code_point);
                } else if (escape_non_ascii && code_point >= 0x7F) {
                    append_u_escape(out, code_point);
                } else {
                    out.push_back(static_cast<char>(code_point));
                }
                break;
            }
            continue;
        }

        const auto decoded = detail::decode_utf8(text, i);
        if (!decoded.ok) {
            // Защитно: вход должен быть валидным UTF-8.
            append_u_escape(out, 0xFFFD);
            ++i;
            continue;
        }
        if (escape_non_ascii) {
            append_code_point_escape(out, decoded.code_point);
        } else {
            out.append(text.substr(i, decoded.length));
        }
        i += decoded.length;
    }
    out.push_back('"');
}

void write_compact(const node& value, std::string& out, bool escape_non_ascii) {
    switch (value.get_kind()) {
    case node::kind::blank:
        out += "null";
        break;
    case node::kind::flag:
        out += value.as_flag() ? "true" : "false";
        break;
    case node::kind::number:
        out += format_number(value.as_number());
        break;
    case node::kind::text:
        append_quoted(out, value.as_text(), escape_non_ascii);
        break;
    case node::kind::list: {
        out.push_back('[');
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (i != 0) {
                out.push_back(',');
            }
            write_compact(value[i], out, escape_non_ascii);
        }
        out.push_back(']');
        break;
    }
    case node::kind::table: {
        out.push_back('{');
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (i != 0) {
                out.push_back(',');
            }
            append_quoted(out, value.key_at(i), escape_non_ascii);
            out.push_back(':');
            write_compact(value.value_at(i), out, escape_non_ascii);
        }
        out.push_back('}');
        break;
    }
    }
}

void append_indent(std::string& out, std::size_t level, std::size_t width) {
    out.append(level * width, ' ');
}

void write_pretty(const node& value, std::string& out, std::size_t level,
                  const writer::options& options) {
    switch (value.get_kind()) {
    case node::kind::list: {
        if (value.empty()) {
            out += "[]";
            return;
        }
        out += "[\n";
        for (std::size_t i = 0; i < value.size(); ++i) {
            append_indent(out, level + 1, options.indent);
            write_pretty(value[i], out, level + 1, options);
            if (i + 1 < value.size()) {
                out.push_back(',');
            }
            out.push_back('\n');
        }
        append_indent(out, level, options.indent);
        out.push_back(']');
        return;
    }
    case node::kind::table: {
        if (value.empty()) {
            out += "{}";
            return;
        }
        out += "{\n";
        for (std::size_t i = 0; i < value.size(); ++i) {
            append_indent(out, level + 1, options.indent);
            append_quoted(out, value.key_at(i), options.escape_non_ascii);
            out += ": ";
            write_pretty(value.value_at(i), out, level + 1, options);
            if (i + 1 < value.size()) {
                out.push_back(',');
            }
            out.push_back('\n');
        }
        append_indent(out, level, options.indent);
        out.push_back('}');
        return;
    }
    default:
        write_compact(value, out, options.escape_non_ascii);
        return;
    }
}

} // namespace

std::string writer::dump(const node& value) const {
    std::string out;
    if (options_.pretty) {
        write_pretty(value, out, 0, options_);
        out.push_back('\n');
    } else {
        write_compact(value, out, options_.escape_non_ascii);
    }
    return out;
}

std::ostream& operator<<(std::ostream& os, const node& value) {
    const writer default_writer;
    os << default_writer.dump(value);
    return os;
}

} // namespace jilog
