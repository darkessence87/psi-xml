#include "psi/xml/XNode.h"

#include "Chars.h"
#include "Writer.h"

#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"

namespace psi::xml {

namespace detail {

namespace {

/// Append @p text with the characters that have a meaning in xml written as references, and what
/// xml cannot hold written as U+FFFD.
void appendEscaped(std::string &out, std::string_view text, bool inAttribute)
{
    const char *at = text.data();
    const char *const end = at + text.size();
    const char *plain = at; // start of the run that is copied as it is
    const auto flush = [&](const char *upTo) {
        out.append(plain, static_cast<size_t>(upTo - plain));
    };

    while (at != end) {
        const char c = *at;
        const char *replacement = nullptr;
        size_t length = 1;
        switch (c) {
        case '&':
            replacement = "&amp;";
            break;
        case '<':
            replacement = "&lt;";
            break;
        case '>':
            replacement = inAttribute ? nullptr : "&gt;";
            break;
        case '"':
            replacement = inAttribute ? "&quot;" : nullptr;
            break;
        case '\r':
            replacement = "&#13;"; // a reader would turn it into a line feed
            break;
        case '\n':
            replacement = inAttribute ? "&#10;" : nullptr; // a reader would turn these two into spaces
            break;
        case '\t':
            replacement = inAttribute ? "&#9;" : nullptr;
            break;
        default:
            length = charLength(at, end);
            if (length == 0) {
                replacement = "\xEF\xBF\xBD";
                length = 1;
            }
            break;
        }
        if (replacement != nullptr) {
            flush(at);
            out.append(replacement);
            plain = at + length;
        }
        at += length;
    }
    flush(end);
}

} // namespace

bool hasValidNames(const XNode &node)
{
    if (!XNode::isName(node.name())) {
        return false;
    }
    for (const auto &attribute : node.attributes()) {
        if (!XNode::isName(attribute.name)) {
            return false;
        }
    }
    for (const auto &value : node.content()) {
        if (const auto *child = std::get_if<std::unique_ptr<XNode>>(&value)) {
            if (!hasValidNames(**child)) {
                return false;
            }
        }
    }
    return true;
}

void write(std::string &out, const XNode &node)
{
    out.push_back('<');
    out.append(node.name());
    for (const auto &attribute : node.attributes()) {
        out.push_back(' ');
        out.append(attribute.name);
        out.append("=\"");
        appendEscaped(out, attribute.value, true);
        out.push_back('"');
    }
    if (node.content().empty()) {
        out.append("/>");
        return;
    }
    out.push_back('>');
    for (const auto &value : node.content()) {
        if (const auto *text = std::get_if<std::string>(&value)) {
            appendEscaped(out, *text, false);
        } else {
            write(out, *std::get<std::unique_ptr<XNode>>(value));
        }
    }
    out.append("</");
    out.append(node.name());
    out.push_back('>');
}

} // namespace detail

XNode::XNode(XName name)
    : m_name(std::move(name))
{
}

bool XNode::isName(std::string_view name)
{
    if (name.empty() || !detail::isNameStart(name.front())) {
        return false;
    }
    const char *const end = name.data() + name.size();
    for (const char *at = name.data(); at != end;) {
        const size_t length = detail::charLength(at, end);
        if (length == 0 || !detail::isNameChar(*at)) {
            return false;
        }
        at += length;
    }
    return true;
}

const XName &XNode::name() const
{
    return m_name;
}

std::string_view XNode::localName() const
{
    const std::string_view name = m_name;
    const size_t colon = name.find(':');
    return colon == std::string_view::npos ? name : name.substr(colon + 1);
}

std::string_view XNode::prefix() const
{
    const std::string_view name = m_name;
    const size_t colon = name.find(':');
    return colon == std::string_view::npos ? std::string_view() : name.substr(0, colon);
}

const std::vector<XAttribute> &XNode::attributes() const
{
    return m_attributes;
}

const std::string *XNode::attribute(std::string_view name) const
{
    for (const auto &attribute : m_attributes) {
        if (attribute.name == name) {
            return &attribute.value;
        }
    }
    return nullptr;
}

std::string XNode::getAttribute(std::string_view name) const
{
    const std::string *value = attribute(name);
    return value == nullptr ? std::string() : *value;
}

bool XNode::hasAttribute(std::string_view name) const
{
    return attribute(name) != nullptr;
}

void XNode::setAttribute(std::string_view name, std::string_view value)
{
    for (auto &attribute : m_attributes) {
        if (attribute.name == name) {
            attribute.value.assign(value);
            return;
        }
    }
    m_attributes.push_back({XName(name), std::string(value)});
}

bool XNode::removeAttribute(std::string_view name)
{
    for (auto itr = m_attributes.begin(); itr != m_attributes.end(); ++itr) {
        if (itr->name == name) {
            m_attributes.erase(itr);
            return true;
        }
    }
    return false;
}

const std::vector<XValue> &XNode::content() const
{
    return m_content;
}

std::vector<const XNode *> XNode::children() const
{
    std::vector<const XNode *> result;
    result.reserve(m_content.size());
    for (const auto &value : m_content) {
        if (const auto *node = std::get_if<std::unique_ptr<XNode>>(&value)) {
            result.push_back(node->get());
        }
    }
    return result;
}

std::vector<const XNode *> XNode::getChildren(std::string_view name) const
{
    std::vector<const XNode *> result;
    for (const auto &value : m_content) {
        const auto *node = std::get_if<std::unique_ptr<XNode>>(&value);
        if (node != nullptr && (*node)->m_name == name) {
            result.push_back(node->get());
        }
    }
    return result;
}

const XNode *XNode::child(std::string_view name) const
{
    for (const auto &value : m_content) {
        const auto *node = std::get_if<std::unique_ptr<XNode>>(&value);
        if (node != nullptr && (*node)->m_name == name) {
            return node->get();
        }
    }
    return nullptr;
}

XNode *XNode::child(std::string_view name)
{
    return const_cast<XNode *>(static_cast<const XNode *>(this)->child(name));
}

std::string XNode::text() const
{
    std::string result;
    for (const auto &value : m_content) {
        if (const auto *piece = std::get_if<std::string>(&value)) {
            result.append(*piece);
        }
    }
    return result;
}

std::string XNode::getChildText(std::string_view name) const
{
    const XNode *node = child(name);
    return node == nullptr ? std::string() : node->text();
}

XNode &XNode::addChild(XName name)
{
    return addChild(std::make_unique<XNode>(std::move(name)));
}

XNode &XNode::addChild(std::unique_ptr<XNode> node)
{
    XNode &added = *node;
    m_content.emplace_back(std::move(node));
    return added;
}

void XNode::addText(std::string_view text)
{
    if (text.empty()) {
        return;
    }
    // text after text is one piece, as a reader would give it
    if (!m_content.empty()) {
        if (auto *last = std::get_if<std::string>(&m_content.back())) {
            last->append(text);
            return;
        }
    }
    m_content.emplace_back(std::string(text));
}

void XNode::setText(std::string_view text)
{
    m_content.clear();
    addText(text);
}

bool XNode::removeChild(const XNode *node)
{
    for (auto itr = m_content.begin(); itr != m_content.end(); ++itr) {
        const auto *child = std::get_if<std::unique_ptr<XNode>>(&*itr);
        if (child != nullptr && child->get() == node) {
            m_content.erase(itr);
            return true;
        }
    }
    return false;
}

void XNode::clear()
{
    m_content.clear();
}

std::string XNode::toString() const
{
    std::string out;
    appendTo(out);
    return out;
}

void XNode::appendTo(std::string &out) const
{
    if (detail::hasValidNames(*this)) {
        detail::write(out, *this);
    }
}

} // namespace psi::xml
