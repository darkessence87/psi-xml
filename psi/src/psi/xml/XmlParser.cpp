#include "psi/xml/XmlParser.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "Chars.h"

#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage-in-libc-call"

namespace psi::xml {

namespace detail {

/// Lets the reader fill an element without a search for every attribute.
struct NodeAccess {
    static std::vector<XAttribute> &attributes(XNode &node) noexcept
    {
        return node.m_attributes;
    }
};

} // namespace detail

namespace {

using namespace detail;

/// Reads one document. Every function that returns bool returns false after fail() was called.
class Reader final
{
public:
    explicit Reader(std::string_view text) noexcept
        : m_begin(text.data())
        , m_at(text.data())
        , m_end(text.data() + text.size())
    {
    }

    const std::string &error() const noexcept
    {
        return m_error;
    }

    bool parse(std::unique_ptr<XNode> &root)
    {
        if (left() >= 2 && ((byte(0) == 0xFE && byte(1) == 0xFF) || (byte(0) == 0xFF && byte(1) == 0xFE))) {
            return fail(m_at, "the document is in UTF-16; only UTF-8 is supported");
        }
        if (startsWith("\xEF\xBB\xBF")) {
            m_at += 3; // byte order mark
        }
        if (!checkCharacters() || !parseDeclaration() || !skipMisc(true)) {
            return false;
        }
        if (m_at == m_end) {
            return fail(m_at, "no root element");
        }
        if (*m_at != '<') {
            return fail(m_at, "text before the root element");
        }
        if (!parseElements(root) || !skipMisc(false)) {
            return false;
        }
        if (m_at != m_end) {
            return fail(m_at, "content after the root element");
        }
        return true;
    }

private:
    size_t left() const noexcept
    {
        return static_cast<size_t>(m_end - m_at);
    }

    unsigned char byte(size_t i) const noexcept
    {
        return static_cast<unsigned char>(m_at[i]);
    }

    bool startsWith(std::string_view what) const noexcept
    {
        return left() >= what.size() && std::memcmp(m_at, what.data(), what.size()) == 0;
    }

    /// Remember the error with the line and the column (in characters) of @p where.
    bool fail(const char *where, const std::string &text)
    {
        size_t line = 1;
        size_t column = 1;
        for (const char *p = m_begin; p < where; ++p) {
            if (*p == '\n') {
                ++line;
                column = 1;
            } else if ((static_cast<unsigned char>(*p) & 0xC0u) != 0x80u) {
                ++column;
            }
        }
        m_error = "line " + std::to_string(line) + ", column " + std::to_string(column) + ": " + text;
        return false;
    }

    /// The whole document must be characters that xml may hold, in well-formed UTF-8.
    bool checkCharacters()
    {
        constexpr uint64_t HIGH = 0x8080808080808080ull;
        constexpr uint64_t ONES = 0x0101010101010101ull;
        for (const char *p = m_at; p != m_end;) {
            // eight bytes at once while all of them are 0x20..0x7F
            while (m_end - p >= 8) {
                uint64_t word;
                std::memcpy(&word, p, 8);
                if (((word | (word - ONES * 0x20)) & HIGH) != 0) {
                    break;
                }
                p += 8;
            }
            if (p == m_end) {
                break;
            }
            const auto c = static_cast<unsigned char>(*p);
            if (c >= 0x20 && c < 0x80) {
                ++p;
                continue;
            }
            const size_t length = charLength(p, m_end);
            if (length == 0) {
                return fail(p, c < 0x80 ? "a control character that xml cannot hold" : "the text is not UTF-8");
            }
            p += length;
        }
        return true;
    }

    /// @return whether anything was skipped.
    bool skipSpace() noexcept
    {
        const char *start = m_at;
        while (m_at != m_end && isSpace(*m_at)) {
            ++m_at;
        }
        return m_at != start;
    }

    /// Go behind the next @p terminator that follows the @p opener bytes at the present place.
    bool skipBehind(size_t opener, std::string_view terminator, const char *what)
    {
        const char *start = m_at;
        const std::string_view rest(m_at, left());
        const size_t found = rest.find(terminator, opener);
        if (found == std::string_view::npos) {
            return fail(start, std::string(what) + " is not closed");
        }
        m_at += found + terminator.size();
        return true;
    }

    /// At "<!--": go behind the comment. "--" may not stand inside it (XML 1.0, 2.5).
    bool skipComment()
    {
        const char *start = m_at;
        const std::string_view rest(m_at, left());
        const size_t found = rest.find("--", 4);
        if (found == std::string_view::npos || found + 2 >= rest.size()) {
            return fail(start, "a comment is not closed");
        }
        if (rest[found + 2] != '>') {
            return fail(start + found, "'--' inside a comment");
        }
        m_at += found + 3;
        return true;
    }

    /// At "<?": go behind the processing instruction. It starts with a name, which is not "xml".
    bool skipInstruction()
    {
        const char *start = m_at;
        m_at += 2;
        std::string_view target;
        if (!parseName(target)) {
            return false;
        }
        if (target.size() == 3 && (target[0] == 'x' || target[0] == 'X') && (target[1] == 'm' || target[1] == 'M')
            && (target[2] == 'l' || target[2] == 'L')) {
            return fail(start, "an xml declaration may only stand at the very start of the document");
        }
        if (m_at != m_end && !isSpace(*m_at) && !startsWith("?>")) {
            return fail(m_at, "whitespace is expected after the name of a processing instruction");
        }
        m_at = start;
        return skipBehind(2, "?>", "a processing instruction");
    }

    /// In the xml declaration: key="value", if @p key comes next.
    /// @param present set to whether it was there
    bool parsePseudoAttribute(std::string_view key, std::string_view &value, bool &present)
    {
        const char *before = m_at;
        const bool spaced = skipSpace();
        if (!startsWith(key)) {
            m_at = before;
            present = false;
            return true;
        }
        if (!spaced) {
            return fail(m_at, "bad xml declaration");
        }
        m_at += key.size();
        skipSpace();
        if (m_at == m_end || *m_at != '=') {
            return fail(m_at, "bad xml declaration");
        }
        ++m_at;
        skipSpace();
        if (m_at == m_end || (*m_at != '"' && *m_at != '\'')) {
            return fail(m_at, "bad xml declaration");
        }
        const char quote = *m_at++;
        const char *close = static_cast<const char *>(std::memchr(m_at, quote, left()));
        if (close == nullptr) {
            return fail(m_at, "bad xml declaration");
        }
        value = std::string_view(m_at, static_cast<size_t>(close - m_at));
        m_at = close + 1;
        present = true;
        return true;
    }

    /// <?xml version="1.0" encoding="UTF-8" standalone="yes"?>, if the document starts with it
    /// (XML 1.0, 2.8).
    bool parseDeclaration()
    {
        if (!startsWith("<?xml") || left() < 6 || !isSpace(m_at[5])) {
            return true;
        }
        m_at += 5;
        std::string_view value;
        bool present = false;

        // where the next key stands, for the error message
        const auto nextKey = [this]() {
            const char *p = m_at;
            while (p != m_end && isSpace(*p)) {
                ++p;
            }
            return p;
        };

        const char *at = nextKey();
        if (!parsePseudoAttribute("version", value, present)) {
            return false;
        }
        bool good = present && value.size() >= 3 && value[0] == '1' && value[1] == '.';
        for (size_t i = 2; good && i < value.size(); ++i) {
            good = value[i] >= '0' && value[i] <= '9';
        }
        if (!good) {
            return fail(at, "bad xml declaration: version=\"1.0\" is expected");
        }

        at = nextKey();
        if (!parsePseudoAttribute("encoding", value, present)) {
            return false;
        }
        if (present) {
            std::string encoding(value);
            good = !encoding.empty();
            for (char &c : encoding) {
                c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
                good = good && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.');
            }
            if (!good) {
                return fail(at, "bad xml declaration");
            }
            if (encoding != "utf-8" && encoding != "utf8" && encoding != "us-ascii" && encoding != "ascii") {
                return fail(at, "the document is in " + encoding + "; only UTF-8 is supported");
            }
        }

        at = nextKey();
        if (!parsePseudoAttribute("standalone", value, present)) {
            return false;
        }
        if (present && value != "yes" && value != "no") {
            return fail(at, "bad xml declaration");
        }
        skipSpace();
        if (!startsWith("?>")) {
            return fail(m_at, "bad xml declaration");
        }
        m_at += 2;
        return true;
    }

    /// What may stand around the root element: whitespace, comments, processing instructions,
    /// and before it one document type declaration.
    bool skipMisc(bool beforeRoot)
    {
        for (;;) {
            skipSpace();
            if (startsWith("<!--")) {
                if (!skipComment()) {
                    return false;
                }
            } else if (startsWith("<?")) {
                if (!skipInstruction()) {
                    return false;
                }
            } else if (beforeRoot && startsWith("<!DOCTYPE")) {
                if (!skipDoctype()) {
                    return false;
                }
            } else {
                return true;
            }
        }
    }

    /// The document type declaration is not processed: go behind it. It ends with a '>' that is
    /// not inside quotes, a comment or the square brackets of its internal part.
    bool skipDoctype()
    {
        const char *start = m_at;
        int brackets = 0;
        while (m_at != m_end) {
            const char c = *m_at;
            if (c == '"' || c == '\'') {
                ++m_at;
                const char *close = static_cast<const char *>(std::memchr(m_at, c, left()));
                if (close == nullptr) {
                    break;
                }
                m_at = close + 1;
            } else if (startsWith("<!--")) {
                if (!skipComment()) {
                    return false;
                }
            } else if (c == '[') {
                ++brackets;
                ++m_at;
            } else if (c == ']') {
                --brackets;
                ++m_at;
            } else if (c == '>' && brackets <= 0) {
                ++m_at;
                return true;
            } else {
                ++m_at;
            }
        }
        return fail(start, "the document type declaration is not closed");
    }

    bool parseName(std::string_view &name)
    {
        const char *start = m_at;
        if (m_at == m_end || !isNameStart(*m_at)) {
            return fail(m_at, "a name is expected");
        }
        while (m_at != m_end && isNameChar(*m_at)) {
            ++m_at;
        }
        name = std::string_view(start, static_cast<size_t>(m_at - start));
        return true;
    }

    /// At '&': append what the reference stands for.
    bool parseReference(std::string &out)
    {
        const char *start = m_at;
        const size_t limit = left() < 32 ? left() : 32; // the longest is &#x10FFFF; leading zeros may make it longer
        const char *close = static_cast<const char *>(std::memchr(m_at, ';', limit));
        if (close == nullptr) {
            return fail(start, "'&' does not start a reference; write &amp;");
        }
        const std::string_view name(m_at + 1, static_cast<size_t>(close - m_at - 1));
        m_at = close + 1;

        if (name == "lt") {
            out.push_back('<');
        } else if (name == "gt") {
            out.push_back('>');
        } else if (name == "amp") {
            out.push_back('&');
        } else if (name == "quot") {
            out.push_back('"');
        } else if (name == "apos") {
            out.push_back('\'');
        } else if (name.size() >= 2 && name[0] == '#') {
            const bool hex = name[1] == 'x';
            unsigned long code = 0;
            const std::string_view digits = name.substr(hex ? 2 : 1);
            if (digits.empty()) {
                return fail(start, "bad character reference");
            }
            for (const char c : digits) {
                unsigned long digit = 0;
                if (c >= '0' && c <= '9') {
                    digit = static_cast<unsigned long>(c - '0');
                } else if (hex && c >= 'a' && c <= 'f') {
                    digit = static_cast<unsigned long>(c - 'a' + 10);
                } else if (hex && c >= 'A' && c <= 'F') {
                    digit = static_cast<unsigned long>(c - 'A' + 10);
                } else {
                    return fail(start, "bad character reference");
                }
                code = code * (hex ? 16 : 10) + digit;
                if (code > 0x10FFFF) {
                    return fail(start, "a reference to a character that xml cannot hold");
                }
            }
            if (!isXmlChar(code)) {
                return fail(start, "a reference to a character that xml cannot hold");
            }
            if (code < 0x80) {
                out.push_back(static_cast<char>(code));
            } else if (code < 0x800) {
                out.push_back(static_cast<char>(0xC0 | (code >> 6)));
                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
            } else if (code < 0x10000) {
                out.push_back(static_cast<char>(0xE0 | (code >> 12)));
                out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xF0 | (code >> 18)));
                out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
            }
        } else {
            return fail(start, "unknown entity &" + std::string(name) + ";");
        }
        return true;
    }

    /// Append [from, to) with every line end (CR LF or CR alone) as one line feed.
    static void appendLines(std::string &out, const char *from, const char *to)
    {
        while (from != to) {
            const char *cr = static_cast<const char *>(std::memchr(from, '\r', static_cast<size_t>(to - from)));
            if (cr == nullptr) {
                out.append(from, static_cast<size_t>(to - from));
                return;
            }
            out.append(from, static_cast<size_t>(cr - from));
            out.push_back('\n');
            from = cr + 1;
            if (from != to && *from == '\n') {
                ++from;
            }
        }
    }

    /// Text up to the next '<' or the end.
    bool parseText(std::string &out)
    {
        for (;;) {
            const char *start = m_at;
            while (m_at != m_end && *m_at != '<' && *m_at != '&') {
                ++m_at;
            }
            const size_t bad = std::string_view(start, static_cast<size_t>(m_at - start)).find("]]>");
            if (bad != std::string_view::npos) {
                return fail(start + bad, "']]>' in text; write ]]&gt;");
            }
            appendLines(out, start, m_at);
            if (m_at == m_end || *m_at == '<') {
                return true;
            }
            if (!parseReference(out)) {
                return false;
            }
        }
    }

    /// At the opening quote: the value up to the same quote. Tabs and line ends written as they
    /// are become spaces (XML 1.0, 3.3.3); written as references they stay.
    bool parseAttributeValue(std::string &out)
    {
        const char quote = *m_at;
        const char *open = m_at++;
        for (;;) {
            if (m_at == m_end) {
                return fail(open, "an attribute value is not closed");
            }
            const char c = *m_at;
            if (c == quote) {
                ++m_at;
                return true;
            }
            if (c == '<') {
                return fail(m_at, "'<' in an attribute value; write &lt;");
            }
            if (c == '&') {
                if (!parseReference(out)) {
                    return false;
                }
                continue;
            }
            if (c == '\r' && m_at + 1 != m_end && m_at[1] == '\n') {
                ++m_at; // CR LF is one line end: one space
            }
            out.push_back(c == '\r' || c == '\n' || c == '\t' ? ' ' : c);
            ++m_at;
        }
    }

    /// Behind the name of a start tag: the attributes and the end of the tag.
    /// @param empty set if the tag ends with "/>"
    bool parseAttributes(XNode &node, bool &empty)
    {
        // gathered here first: the element then takes them with one allocation of the right size
        std::vector<XAttribute> &found = m_attributes;
        found.clear();
        const auto give = [&]() {
            if (!found.empty()) {
                NodeAccess::attributes(node).assign(std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
            }
            return true;
        };
        for (;;) {
            const bool spaced = skipSpace();
            if (m_at == m_end) {
                return fail(m_at, "the tag <" + node.name() + " is not closed");
            }
            if (*m_at == '>') {
                ++m_at;
                empty = false;
                return give();
            }
            if (startsWith("/>")) {
                m_at += 2;
                empty = true;
                return give();
            }
            if (!spaced) {
                return fail(m_at, "whitespace is expected before an attribute");
            }
            const char *start = m_at;
            std::string_view name;
            if (!parseName(name)) {
                return false;
            }
            skipSpace();
            if (m_at == m_end || *m_at != '=') {
                return fail(m_at, "'=' is expected after the attribute name " + std::string(name));
            }
            ++m_at;
            skipSpace();
            if (m_at == m_end || (*m_at != '"' && *m_at != '\'')) {
                return fail(m_at, "a quoted value is expected for the attribute " + std::string(name));
            }
            for (const XAttribute &earlier : found) {
                if (earlier.name == name) {
                    // told after the value is read, as before: an error in the value comes first
                    const char *at = m_at;
                    std::string unused;
                    if (!parseAttributeValue(unused)) {
                        return false;
                    }
                    m_at = at;
                    return fail(start, "the attribute " + std::string(name) + " is given twice");
                }
            }
            found.push_back({XName(name), std::string()});
            if (!parseAttributeValue(found.back().value)) {
                return false;
            }
        }
    }

    /// At the '<' of the root's start tag: the root element with everything in it.
    bool parseElements(std::unique_ptr<XNode> &root)
    {
        std::vector<XNode *> open; // the elements that are not closed yet, the innermost last
        std::string text;

        if (startsWith("</") || startsWith("<!")) {
            return fail(m_at, "the root element is expected");
        }
        for (;;) {
            // from the second round on there is an open element: the root's start tag comes first
            if (m_at == m_end) {
                return fail(m_at, "the element <" + open.back()->name() + "> is not closed");
            }
            if (*m_at != '<') {
                text.clear();
                if (!parseText(text)) {
                    return false;
                }
                open.back()->addText(text);
                continue;
            }
            if (startsWith("<!--")) {
                if (!skipComment()) {
                    return false;
                }
                continue;
            }
            if (startsWith("<![CDATA[")) {
                const char *start = m_at + 9;
                if (!skipBehind(9, "]]>", "a CDATA section")) {
                    return false;
                }
                text.clear();
                appendLines(text, start, m_at - 3);
                open.back()->addText(text);
                continue;
            }
            if (startsWith("<?")) {
                if (!skipInstruction()) {
                    return false;
                }
                continue;
            }
            if (startsWith("</")) {
                const char *start = m_at;
                m_at += 2;
                std::string_view name;
                if (!parseName(name)) {
                    return false;
                }
                if (name != open.back()->name()) {
                    return fail(start, "</" + std::string(name) + "> closes <" + open.back()->name() + ">");
                }
                skipSpace();
                if (m_at == m_end || *m_at != '>') {
                    return fail(m_at, "'>' is expected");
                }
                ++m_at;
                open.pop_back();
                if (open.empty()) {
                    return true;
                }
                continue;
            }

            // a start tag
            const char *start = m_at;
            ++m_at;
            std::string_view name;
            if (!parseName(name)) {
                return false;
            }
            if (open.size() >= XmlParser::MAX_DEPTH) {
                return fail(start, "elements are nested deeper than " + std::to_string(XmlParser::MAX_DEPTH));
            }
            XNode *node = nullptr;
            if (open.empty()) {
                root = std::make_unique<XNode>(XName(name));
                node = root.get();
            } else {
                node = &open.back()->addChild(XName(name));
            }
            bool empty = false;
            if (!parseAttributes(*node, empty)) {
                return false;
            }
            if (!empty) {
                open.push_back(node);
            } else if (open.empty()) {
                return true; // the root is an empty element
            }
        }
    }

    const char *m_begin;
    const char *m_at;
    const char *m_end;
    std::string m_error;
    std::vector<XAttribute> m_attributes; ///< of the start tag being read
};

} // namespace

XTree XmlParser::failed(std::string text)
{
    XTree tree;
    tree.m_valid = false;
    tree.m_error = std::move(text);
    return tree;
}

XTree XmlParser::loadFromPath(const auto &path)
{
    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file.is_open()) {
        return failed("cannot open the file");
    }
    file.seekg(0, std::ios::end);
    const auto size = file.tellg();
    if (size < 0) {
        return failed("cannot read the file");
    }
    file.seekg(0, std::ios::beg);
    std::string text(static_cast<size_t>(size), '\0');
    file.read(text.data(), size);
    if (file.gcount() != size) {
        return failed("cannot read the file");
    }
    return loadFromString(text);
}

XTree XmlParser::loadFromFile(const std::string &fName)
{
    return loadFromPath(fName);
}

XTree XmlParser::loadFromFile(const std::wstring &fName)
{
    return loadFromPath(fName);
}

XTree XmlParser::loadFromString(std::string_view str)
{
    Reader reader(str);
    std::unique_ptr<XNode> root;
    if (!reader.parse(root)) {
        return failed(reader.error());
    }
    XTree tree;
    tree.m_root = std::move(root);
    return tree;
}

} // namespace psi::xml
