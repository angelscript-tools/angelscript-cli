#include "runtime/MiniJson.h"

#include <cstdint>
#include <cstdlib>

namespace runtime::json
{
namespace
{
constexpr int MaxDepth = 64;

class Parser
{
  public:
    Parser(std::string_view text, std::string& error) : text(text), error(error)
    {
    }

    std::optional<Value> Run()
    {
        SkipSpace();
        Value value;
        if (!ParseValue(value, 0))
            return std::nullopt;
        SkipSpace();
        if (position != text.size())
            return Fail("unexpected data after the value");
        return value;
    }

  private:
    std::nullopt_t Fail(const std::string& message)
    {
        if (error.empty())
            error = message + " at byte " + std::to_string(position);
        return std::nullopt;
    }

    bool Reject(const std::string& message)
    {
        Fail(message);
        return false;
    }

    void SkipSpace()
    {
        while (position < text.size() &&
               (text[position] == ' ' || text[position] == '\t' || text[position] == '\n' || text[position] == '\r'))
            ++position;
    }

    bool Consume(char expected)
    {
        if (position < text.size() && text[position] == expected)
        {
            ++position;
            return true;
        }
        return false;
    }

    bool ConsumeWord(std::string_view word)
    {
        if (text.substr(position, word.size()) != word)
            return false;
        position += word.size();
        return true;
    }

    bool ParseValue(Value& value, int depth)
    {
        if (depth > MaxDepth)
            return Reject("nesting is deeper than 64 levels");
        if (position >= text.size())
            return Reject("unexpected end of text");
        switch (text[position])
        {
        case '{':
            return ParseObject(value, depth);
        case '[':
            return ParseArray(value, depth);
        case '"':
            value.kind = Value::Kind::String;
            return ParseString(value.string);
        case 't':
            value.kind = Value::Kind::Bool;
            value.boolean = true;
            return ConsumeWord("true") || Reject("invalid literal");
        case 'f':
            value.kind = Value::Kind::Bool;
            return ConsumeWord("false") || Reject("invalid literal");
        case 'n':
            return ConsumeWord("null") || Reject("invalid literal");
        default:
            return ParseNumber(value);
        }
    }

    bool ParseObject(Value& value, int depth)
    {
        value.kind = Value::Kind::Object;
        ++position;
        SkipSpace();
        if (Consume('}'))
            return true;
        for (;;)
        {
            SkipSpace();
            std::string key;
            if (position >= text.size() || text[position] != '"')
                return Reject("expected a string key");
            if (!ParseString(key))
                return false;
            SkipSpace();
            if (!Consume(':'))
                return Reject("expected ':'");
            SkipSpace();
            Value member;
            if (!ParseValue(member, depth + 1))
                return false;
            value.keys.push_back(std::move(key));
            value.values.push_back(std::move(member));
            SkipSpace();
            if (Consume(','))
                continue;
            if (Consume('}'))
                return true;
            return Reject("expected ',' or '}'");
        }
    }

    bool ParseArray(Value& value, int depth)
    {
        value.kind = Value::Kind::Array;
        ++position;
        SkipSpace();
        if (Consume(']'))
            return true;
        for (;;)
        {
            SkipSpace();
            Value item;
            if (!ParseValue(item, depth + 1))
                return false;
            value.values.push_back(std::move(item));
            SkipSpace();
            if (Consume(','))
                continue;
            if (Consume(']'))
                return true;
            return Reject("expected ',' or ']'");
        }
    }

    static void AppendUtf8(std::string& out, std::uint32_t code)
    {
        if (code < 0x80)
            out += static_cast<char>(code);
        else if (code < 0x800)
        {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        else if (code < 0x10000)
        {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        else
        {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }

    bool ParseHex4(std::uint32_t& code)
    {
        if (position + 4 > text.size())
            return Reject("truncated \\u escape");
        code = 0;
        for (int i = 0; i < 4; ++i)
        {
            const char c = text[position++];
            code <<= 4;
            if (c >= '0' && c <= '9')
                code |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f')
                code |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                code |= static_cast<std::uint32_t>(c - 'A' + 10);
            else
                return Reject("invalid \\u escape");
        }
        return true;
    }

    bool ParseString(std::string& out)
    {
        ++position; // The opening quote.
        for (;;)
        {
            if (position >= text.size())
                return Reject("unterminated string");
            const unsigned char c = static_cast<unsigned char>(text[position++]);
            if (c == '"')
                return true;
            if (c < 0x20)
                return Reject("control character in a string");
            if (c != '\\')
            {
                out += static_cast<char>(c);
                continue;
            }
            if (position >= text.size())
                return Reject("unterminated escape");
            const char escape = text[position++];
            switch (escape)
            {
            case '"':
                out += '"';
                break;
            case '\\':
                out += '\\';
                break;
            case '/':
                out += '/';
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'u':
            {
                std::uint32_t code = 0;
                if (!ParseHex4(code))
                    return false;
                if (code >= 0xD800 && code <= 0xDBFF)
                {
                    std::uint32_t low = 0;
                    if (!ConsumeWord("\\u") || !ParseHex4(low) || low < 0xDC00 || low > 0xDFFF)
                        return Reject("invalid surrogate pair");
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                }
                else if (code >= 0xDC00 && code <= 0xDFFF)
                    return Reject("lone low surrogate");
                AppendUtf8(out, code);
                break;
            }
            default:
                return Reject("invalid escape");
            }
        }
    }

    bool ParseNumber(Value& value)
    {
        const std::size_t start = position;
        Consume('-');
        if (position >= text.size())
            return Reject("invalid number");
        if (text[position] == '0')
            ++position;
        else if (text[position] >= '1' && text[position] <= '9')
            while (position < text.size() && text[position] >= '0' && text[position] <= '9')
                ++position;
        else
            return Reject("unexpected character");
        if (Consume('.'))
        {
            const std::size_t digits = position;
            while (position < text.size() && text[position] >= '0' && text[position] <= '9')
                ++position;
            if (position == digits)
                return Reject("invalid number");
        }
        if (position < text.size() && (text[position] == 'e' || text[position] == 'E'))
        {
            ++position;
            if (position < text.size() && (text[position] == '+' || text[position] == '-'))
                ++position;
            const std::size_t digits = position;
            while (position < text.size() && text[position] >= '0' && text[position] <= '9')
                ++position;
            if (position == digits)
                return Reject("invalid number");
        }
        value.kind = Value::Kind::Number;
        value.number = std::strtod(std::string(text.substr(start, position - start)).c_str(), nullptr);
        return true;
    }

    std::string_view text;
    std::string& error;
    std::size_t position = 0;
};
} // namespace

const Value* Value::Find(std::string_view key) const
{
    if (kind != Kind::Object)
        return nullptr;
    for (std::size_t i = 0; i < keys.size(); ++i)
        if (keys[i] == key)
            return &values[i];
    return nullptr;
}

std::optional<Value> Parse(std::string_view text, std::string& error)
{
    if (text.starts_with("\xEF\xBB\xBF"))
        text.remove_prefix(3);
    Parser parser(text, error);
    return parser.Run();
}
} // namespace runtime::json
