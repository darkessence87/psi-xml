#pragma once

#include <cstddef>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"

namespace psi::xml::detail {

/// Tab, line feed, carriage return, space.
inline bool isSpace(char c) noexcept
{
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
}

/// May start a name. Every character outside ASCII is taken as a letter.
inline bool isNameStart(char c) noexcept
{
    const auto u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_' || u == ':' || u >= 0x80;
}

/// May follow in a name.
inline bool isNameChar(char c) noexcept
{
    return isNameStart(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

/// A code point that an xml document may hold (XML 1.0, production Char).
inline bool isXmlChar(unsigned long code) noexcept
{
    if (code < 0x20) {
        return code == 0x9 || code == 0xA || code == 0xD;
    }
    return code <= 0xD7FF || (code >= 0xE000 && code <= 0xFFFD) || (code >= 0x10000 && code <= 0x10FFFF);
}

/**
 * @brief The number of bytes of the character at @p p, given in well-formed UTF-8 (no overlong
 * forms, no surrogates), if xml may hold it.
 * @param p the first byte, before @p end
 * @return 1 to 4, or 0 if there is no such character at @p p
 */
inline size_t charLength(const char *p, const char *end) noexcept
{
    const auto byte = [p](size_t i) { return static_cast<unsigned char>(p[i]); };
    const auto follows = [&](size_t i) { return (byte(i) & 0xC0u) == 0x80u; };
    const unsigned c = byte(0);
    const auto left = static_cast<size_t>(end - p);

    if (c < 0x80) {
        return isXmlChar(c) ? 1 : 0;
    }
    if (c < 0xC2) {
        return 0; // a byte that only follows, or an overlong form
    }
    if (c < 0xE0) {
        return left >= 2 && follows(1) ? 2 : 0;
    }
    if (c < 0xF0) {
        if (left < 3 || !follows(1) || !follows(2)) {
            return 0;
        }
        if ((c == 0xE0 && byte(1) < 0xA0) || (c == 0xED && byte(1) >= 0xA0)) {
            return 0; // overlong; surrogates
        }
        if (c == 0xEF && byte(1) == 0xBF && byte(2) >= 0xBE) {
            return 0; // U+FFFE, U+FFFF
        }
        return 3;
    }
    if (c < 0xF5) {
        if (left < 4 || !follows(1) || !follows(2) || !follows(3)) {
            return 0;
        }
        if ((c == 0xF0 && byte(1) < 0x90) || (c == 0xF4 && byte(1) >= 0x90)) {
            return 0; // overlong; above U+10FFFF
        }
        return 4;
    }
    return 0;
}

} // namespace psi::xml::detail

#pragma clang diagnostic pop
