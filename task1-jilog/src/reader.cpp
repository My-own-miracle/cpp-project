#include "jilog/reader.hpp"

#include "detail/utf8.hpp"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <set>
#include <string>
#include <system_error>
#include <utility>

namespace jilog {
namespace {

enum class token_kind {
    end,
    null_lit,
    true_lit,
    false_lit,
    number,
    string,
    lbrace,
    rbrace,
    lbracket,
    rbracket,
    colon,
    comma
};

struct token {
    token_kind kind = token_kind::end;
    position pos{};
    double number = 0.0;
    std::string text;
};

bool is_digit(int byte) { return byte >= '0' && byte <= '9'; }

int hex_digit(int byte) {
    if (byte >= '0' && byte <= '9') {
        return byte - '0';
    }
    if (byte >= 'a' && byte <= 'f') {
        return byte - 'a' + 10;
    }
    if (byte >= 'A' && byte <= 'F') {
        return byte - 'A' + 10;
    }
    return -1;
}

// Разбор числа в double по правилам варианта A = 1 с проверкой диапазона.
double convert_number(const std::string& lexeme, const position& start) {
    double value = 0.0;
    const char* first = lexeme.data();
    const char* last = lexeme.data() + lexeme.size();
    const auto result = std::from_chars(first, last, value, std::chars_format::general);
    if (result.ec == std::errc()) {
        if (result.ptr != last) {
            throw syntax_error(start, "недопустим диапазон числа (хвост не разобран)");
        }
    } else if (result.ec == std::errc::result_out_of_range) {
        // Отличаем переполнение (inf) от потери порядка (underflow -> 0).
        errno = 0;
        char* end = nullptr;
        const double probe = std::strtod(lexeme.c_str(), &end);
        if (std::isinf(probe)) {
            throw syntax_error(start, "недопустим диапазон числа (вне double)");
        }
        value = 0.0;
    } else {
        throw syntax_error(start, "недопустим диапазон числа (не разобрано)");
    }

    // Всё, что меньше минимального нормального double, по варианту считается 0.
    if (value != 0.0 && std::fabs(value) < 2.2e-308) {
        value = std::copysign(0.0, value);
    }
    return value;
}

class tokenizer {
public:
    explicit tokenizer(std::string_view source) : src_(source) {}

    token next() {
        skip_whitespace();
        const position start = here();
        const int byte = peek_byte();
        if (byte < 0) {
            return make(token_kind::end, start);
        }
        switch (byte) {
        case '{':
            advance_ascii();
            return make(token_kind::lbrace, start);
        case '}':
            advance_ascii();
            return make(token_kind::rbrace, start);
        case '[':
            advance_ascii();
            return make(token_kind::lbracket, start);
        case ']':
            advance_ascii();
            return make(token_kind::rbracket, start);
        case ':':
            advance_ascii();
            return make(token_kind::colon, start);
        case ',':
            advance_ascii();
            return make(token_kind::comma, start);
        case '"':
            return lex_string(start);
        case 't':
            match_literal("true", start);
            return make(token_kind::true_lit, start);
        case 'f':
            match_literal("false", start);
            return make(token_kind::false_lit, start);
        case 'n':
            match_literal("null", start);
            return make(token_kind::null_lit, start);
        default:
            if (byte == '-' || is_digit(byte)) {
                return lex_number(start);
            }
            if (byte >= 0x80) {
                const auto decoded = detail::decode_utf8(src_, pos_);
                if (!decoded.ok) {
                    throw syntax_error(start, "недопустим некорректный UTF-8");
                }
                throw syntax_error(start,
                                   "недопустим символ вне строки (допустим только ASCII)");
            }
            throw syntax_error(start,
                               std::string("недопустим символ '") + static_cast<char>(byte) + "'");
        }
    }

private:
    token make(token_kind kind, const position& pos) {
        token result;
        result.kind = kind;
        result.pos = pos;
        return result;
    }

    position here() const { return {line_, column_}; }

    int peek_byte() const {
        return pos_ < src_.size() ? static_cast<unsigned char>(src_[pos_]) : -1;
    }

    void skip_whitespace() {
        for (;;) {
            const int byte = peek_byte();
            if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n') {
                advance_ascii();
            } else {
                break;
            }
        }
    }

    void advance_ascii() {
        const auto byte = static_cast<unsigned char>(src_[pos_]);
        ++pos_;
        if (byte == '\n') {
            ++line_;
            column_ = 1;
        } else if (byte == '\r') {
            // CR не сдвигает столбец.
        } else {
            ++column_;
        }
    }

    void advance_code_point(std::size_t length) {
        pos_ += length;
        ++column_;
    }

    void match_literal(std::string_view literal, const position& start) {
        for (const char expected : literal) {
            const int byte = peek_byte();
            if (byte < 0 || static_cast<unsigned char>(expected) != byte) {
                throw syntax_error(start,
                                   "ожидался токен: литерал '" + std::string(literal) + "'");
            }
            advance_ascii();
        }
    }

    char32_t read_hex4(const position& escape_pos) {
        char32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            const int byte = peek_byte();
            const int digit = hex_digit(byte);
            if (digit < 0) {
                throw syntax_error(escape_pos, "ожидался токен: 4 hex-цифры в \\u escape");
            }
            value = static_cast<char32_t>(value * 16 + static_cast<char32_t>(digit));
            advance_ascii();
        }
        return value;
    }

    token lex_string(const position& start) {
        advance_ascii(); // открывающая кавычка
        std::string text;
        for (;;) {
            const int byte = peek_byte();
            if (byte < 0) {
                throw syntax_error(here(), "ожидался токен: закрывающая кавычка '\"'");
            }
            if (byte == '"') {
                advance_ascii();
                break;
            }
            if (byte == '\\') {
                const position escape_pos = here();
                advance_ascii();
                const int escape = peek_byte();
                if (escape < 0) {
                    throw syntax_error(escape_pos, "ожидался токен: escape-символ");
                }
                switch (escape) {
                case '"':
                    text.push_back('"');
                    advance_ascii();
                    break;
                case '\\':
                    text.push_back('\\');
                    advance_ascii();
                    break;
                case '/':
                    text.push_back('/');
                    advance_ascii();
                    break;
                case 'b':
                    text.push_back('\b');
                    advance_ascii();
                    break;
                case 'f':
                    text.push_back('\f');
                    advance_ascii();
                    break;
                case 'n':
                    text.push_back('\n');
                    advance_ascii();
                    break;
                case 'r':
                    text.push_back('\r');
                    advance_ascii();
                    break;
                case 't':
                    text.push_back('\t');
                    advance_ascii();
                    break;
                case 'u': {
                    advance_ascii(); // 'u'
                    char32_t code_point = read_hex4(escape_pos);
                    if (code_point >= 0xD800 && code_point <= 0xDBFF) {
                        if (peek_byte() != '\\') {
                            throw syntax_error(escape_pos, "недопустим одиночный суррогат");
                        }
                        advance_ascii();
                        if (peek_byte() != 'u') {
                            throw syntax_error(escape_pos, "недопустим одиночный суррогат");
                        }
                        advance_ascii();
                        const char32_t low = read_hex4(escape_pos);
                        if (low < 0xDC00 || low > 0xDFFF) {
                            throw syntax_error(escape_pos, "недопустим одиночный суррогат");
                        }
                        code_point = 0x10000 + ((code_point - 0xD800) << 10) + (low - 0xDC00);
                    } else if (code_point >= 0xDC00 && code_point <= 0xDFFF) {
                        throw syntax_error(escape_pos, "недопустим одиночный суррогат");
                    }
                    detail::append_utf8(text, code_point);
                    break;
                }
                default:
                    throw syntax_error(escape_pos, "недопустим escape-символ");
                }
                continue;
            }
            if (byte < 0x20) {
                throw syntax_error(here(), "недопустим управляющий символ в строке");
            }
            if (byte < 0x80) {
                text.push_back(static_cast<char>(byte));
                advance_ascii();
                continue;
            }
            const auto decoded = detail::decode_utf8(src_, pos_);
            if (!decoded.ok) {
                throw syntax_error(here(), "недопустим некорректный UTF-8");
            }
            text.append(src_.substr(pos_, decoded.length));
            advance_code_point(decoded.length);
        }
        token result;
        result.kind = token_kind::string;
        result.pos = start;
        result.text = std::move(text);
        return result;
    }

    token lex_number(const position& start) {
        const std::size_t begin = pos_;
        if (peek_byte() == '-') {
            advance_ascii();
        }
        int byte = peek_byte();
        if (!is_digit(byte)) {
            throw syntax_error(here(), "ожидался токен: цифра в числе");
        }
        if (byte == '0') {
            advance_ascii();
        } else {
            while (is_digit(peek_byte())) {
                advance_ascii();
            }
        }
        if (peek_byte() == '.') {
            advance_ascii();
            if (!is_digit(peek_byte())) {
                throw syntax_error(here(), "ожидался токен: цифра после '.'");
            }
            while (is_digit(peek_byte())) {
                advance_ascii();
            }
        }
        byte = peek_byte();
        if (byte == 'e' || byte == 'E') {
            advance_ascii();
            byte = peek_byte();
            if (byte == '+' || byte == '-') {
                advance_ascii();
            }
            if (!is_digit(peek_byte())) {
                throw syntax_error(here(), "ожидался токен: цифра в экспоненте");
            }
            while (is_digit(peek_byte())) {
                advance_ascii();
            }
        }
        const std::string lexeme{src_.substr(begin, pos_ - begin)};
        token result;
        result.kind = token_kind::number;
        result.pos = start;
        result.number = convert_number(lexeme, start);
        return result;
    }

    std::string_view src_;
    std::size_t pos_ = 0;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
};

class parser {
public:
    parser(std::string_view source, std::size_t max_depth)
        : tok_(source), max_depth_(max_depth), current_(tok_.next()) {}

    node parse_document() {
        node result = parse_value(1);
        if (current_.kind != token_kind::end) {
            throw syntax_error(current_.pos, "ожидался токен: конец документа");
        }
        return result;
    }

private:
    void advance() { current_ = tok_.next(); }

    node parse_value(std::size_t level) {
        switch (current_.kind) {
        case token_kind::null_lit: {
            advance();
            return node::make_blank();
        }
        case token_kind::true_lit: {
            advance();
            return node::make_flag(true);
        }
        case token_kind::false_lit: {
            advance();
            return node::make_flag(false);
        }
        case token_kind::number: {
            const double value = current_.number;
            advance();
            return node::make_number(value);
        }
        case token_kind::string: {
            std::string text = std::move(current_.text);
            advance();
            return node::make_text(std::move(text));
        }
        case token_kind::lbracket:
            return parse_list(level);
        case token_kind::lbrace:
            return parse_table(level);
        default:
            throw syntax_error(current_.pos, "ожидался токен: значение");
        }
    }

    node parse_list(std::size_t level) {
        const position open = current_.pos;
        if (level > max_depth_) {
            throw syntax_error(open, "недопустим уровень вложенности больше max_depth");
        }
        advance(); // '['
        node list = node::make_list();
        if (current_.kind == token_kind::rbracket) {
            advance();
            return list;
        }
        for (;;) {
            list.push_back(parse_value(level + 1));
            if (current_.kind == token_kind::comma) {
                advance();
                continue;
            }
            if (current_.kind == token_kind::rbracket) {
                advance();
                break;
            }
            throw syntax_error(current_.pos, "ожидался токен: ',' или ']'");
        }
        return list;
    }

    node parse_table(std::size_t level) {
        const position open = current_.pos;
        if (level > max_depth_) {
            throw syntax_error(open, "недопустим уровень вложенности больше max_depth");
        }
        advance(); // '{'
        node table = node::make_table();
        if (current_.kind == token_kind::rbrace) {
            advance();
            return table;
        }
        std::set<std::string> seen_keys;
        for (;;) {
            if (current_.kind != token_kind::string) {
                throw syntax_error(current_.pos, "ожидался токен: строка-ключ таблицы");
            }
            std::string key = std::move(current_.text);
            const position key_pos = current_.pos;
            advance();
            if (!seen_keys.insert(key).second) {
                throw syntax_error(key_pos, "недопустим повтор ключа таблицы");
            }
            if (current_.kind != token_kind::colon) {
                throw syntax_error(current_.pos, "ожидался токен: ':'");
            }
            advance();
            node value = parse_value(level + 1);
            table.set(std::move(key), std::move(value));
            if (current_.kind == token_kind::comma) {
                advance();
                continue;
            }
            if (current_.kind == token_kind::rbrace) {
                advance();
                break;
            }
            throw syntax_error(current_.pos, "ожидался токен: ',' или '}'");
        }
        return table;
    }

    tokenizer tok_;
    std::size_t max_depth_;
    token current_;
};

} // namespace

node reader::parse(std::string_view text) const {
    parser parser_impl(text, options_.max_depth);
    return parser_impl.parse_document();
}

node reader::parse_stream(std::istream& in) const {
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(text);
}

} // namespace jilog
