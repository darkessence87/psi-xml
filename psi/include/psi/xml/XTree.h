#pragma once

#include "XNode.h"

#include <filesystem>

namespace psi::xml {

class XmlParser;

/**
 * @brief XTree represents xml document in memory: its root element
 *
 */
class XTree final
{
public:
    /**
     * @brief Construct a new XTree object (a document without a root element)
     *
     */
    XTree() = default;

    /**
     * @brief Construct a new XTree object
     *
     * @param rootName name of the root element
     */
    explicit XTree(XName rootName);

    XTree(const XTree &) = delete;
    XTree operator=(const XTree &) = delete;
    XTree(XTree &&) = default;
    XTree &operator=(XTree &&) = default;

    /**
     * @brief Tells whether the document was read. A tree given by XmlParser for a text that is
     * not well-formed xml is not valid and has no root; error() tells why.
     *
     * @return true
     * @return false
     */
    bool isValid() const;

    /**
     * @brief Why the document was not read ("line 3, column 14: ..."), or why the last
     * saveToFile() failed
     *
     * @return const std::string&
     */
    const std::string &error() const;

    /**
     * @brief root
     *
     * @return const XNode* the root element, nullptr if there is none
     */
    const XNode *root() const;

    /**
     * @brief root
     *
     * @return XNode* the root element, nullptr if there is none
     */
    XNode *root();

    /**
     * @brief Replace the root element by a new empty one
     *
     * @param name name
     * @return XNode& the new root
     */
    XNode &setRoot(XName name);

    /**
     * @brief Represents as xml text in UTF-8: the declaration
     * <?xml version="1.0" encoding="UTF-8" standalone="yes"?> and the root element.
     *
     * Nothing is added between elements (no line breaks, no indentation), so a document that was
     * read is written with the same text and elements. Characters with a special meaning are
     * written as references. What xml cannot hold (control characters, bytes that are not UTF-8)
     * is written as U+FFFD.
     *
     * @return std::string empty if there is no root or an element or attribute has a name that
     * is not an xml name (see XNode::isName())
     */
    std::string toString() const;

    /**
     * @brief saveToFile
     *
     * @param fName fName
     * @return true
     * @return false the document cannot be represented or the file cannot be written; see error()
     */
    bool saveToFile(const std::string &fName);

    /**
     * @brief saveToFile
     *
     * @param fName fName
     * @return true
     * @return false
     */
    bool saveToFile(const std::wstring &fName);

private:
    bool saveToPath(const std::filesystem::path &path);

private:
    std::unique_ptr<XNode> m_root;
    std::string m_error;
    bool m_valid = true;

    friend class XmlParser;
};

} // namespace psi::xml
