#pragma once

#include "XTypes.h"

#include <string_view>
#include <vector>

namespace psi::xml {

namespace detail {
struct NodeAccess;
}

/**
 * @brief XNode represents xml element in memory: its name, its attributes and what it holds
 * (text and child elements in their order)
 *
 * All text is UTF-8.
 */
class XNode final
{
public:
    /**
     * @brief Construct a new XNode object
     *
     * @param name name
     */
    explicit XNode(XName name);
    ~XNode() = default;

    /**
     * @brief Tells whether the text can be the name of an element or an attribute
     *
     * @param name name
     * @return true
     * @return false
     */
    static bool isName(std::string_view name);

    /**
     * @brief name
     *
     * @return const XName& name as written, e.g. "x:row"
     */
    const XName &name() const;

    /**
     * @brief Name without the prefix
     *
     * @return std::string_view "row" for "x:row" and for "row"
     */
    std::string_view localName() const;

    /**
     * @brief Prefix of the name
     *
     * @return std::string_view "x" for "x:row", empty for "row"
     */
    std::string_view prefix() const;

    /**
     * @brief Gives access to the attributes in their order
     *
     * @return const std::vector<XAttribute>&
     */
    const std::vector<XAttribute> &attributes() const;

    /**
     * @brief attribute
     *
     * @param name name
     * @return const std::string* value, nullptr if there is no such attribute
     */
    const std::string *attribute(std::string_view name) const;

    /**
     * @brief Get the value of an attribute
     *
     * @param name name
     * @return std::string empty if there is no such attribute
     */
    std::string getAttribute(std::string_view name) const;

    /**
     * @brief hasAttribute
     *
     * @param name name
     * @return true
     * @return false
     */
    bool hasAttribute(std::string_view name) const;

    /**
     * @brief Add an attribute, or give a new value to the attribute with this name
     *
     * @param name name
     * @param value value
     */
    void setAttribute(std::string_view name, std::string_view value);

    /**
     * @brief removeAttribute
     *
     * @param name name
     * @return true
     * @return false there is no such attribute
     */
    bool removeAttribute(std::string_view name);

    /**
     * @brief Gives access to what the element holds: text and child elements in their order
     *
     * @return const std::vector<XValue>&
     */
    const std::vector<XValue> &content() const;

    /**
     * @brief Get the child elements in their order
     *
     * @return std::vector<const XNode *>
     */
    std::vector<const XNode *> children() const;

    /**
     * @brief Get the child elements with this name in their order
     *
     * @param name name
     * @return std::vector<const XNode *>
     */
    std::vector<const XNode *> getChildren(std::string_view name) const;

    /**
     * @brief child
     *
     * @param name name
     * @return const XNode* the first child element with this name, nullptr if there is none
     */
    const XNode *child(std::string_view name) const;

    /**
     * @brief child
     *
     * @param name name
     * @return XNode* the first child element with this name, nullptr if there is none
     */
    XNode *child(std::string_view name);

    /**
     * @brief Get the text of the element: its own text pieces joined (the text of child elements
     * is not included)
     *
     * @return std::string
     */
    std::string text() const;

    /**
     * @brief Get the text of a child element
     *
     * @param name name
     * @return std::string empty if there is no such child
     */
    std::string getChildText(std::string_view name) const;

    /**
     * @brief Add a child element after what the element holds already
     *
     * @param name name
     * @return XNode& the new element
     */
    XNode &addChild(XName name);

    /**
     * @brief Add a child element after what the element holds already
     *
     * @param node node
     * @return XNode& the element
     */
    XNode &addChild(std::unique_ptr<XNode> node);

    /**
     * @brief Add text after what the element holds already
     *
     * @param text text
     */
    void addText(std::string_view text);

    /**
     * @brief Replace everything the element holds by this text
     *
     * @param text text
     */
    void setText(std::string_view text);

    /**
     * @brief removeChild
     *
     * @param node a child element of this element
     * @return true
     * @return false it is no child of this element
     */
    bool removeChild(const XNode *node);

    /**
     * @brief Remove everything the element holds (the attributes stay)
     *
     */
    void clear();

    /**
     * @brief Represents as xml text: the element with all it holds, no xml declaration.
     * See XTree::toString() for what is written and how.
     *
     * @return std::string
     */
    std::string toString() const;

    /**
     * @brief Append the same text as toString() to @p out
     *
     * @param out target string
     */
    void appendTo(std::string &out) const;

private:
    XNode(const XNode &) = delete;
    XNode &operator=(const XNode &) = delete;

private:
    XName m_name;
    std::vector<XAttribute> m_attributes;
    std::vector<XValue> m_content;

    friend struct detail::NodeAccess;
};

} // namespace psi::xml
