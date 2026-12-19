#pragma once

#include "XTree.h"

namespace psi::xml {

/**
 * @brief XmlParser reads xml documents (XML 1.0, UTF-8).
 *
 * The text is not trusted: whatever the bytes are, a call returns a tree. When the text is not
 * well-formed xml, the tree is not valid (XTree::isValid()) and XTree::error() tells where and
 * why.
 *
 * Read: elements, attributes, text, CDATA sections, the references &lt; &gt; &amp; &quot; &apos;
 * and &#...; .
 * Skipped: comments, processing instructions, a document type declaration.
 * Refused: encodings other than UTF-8, references to entities other than the five above (a
 * document type declaration cannot define any: it is never processed), elements nested deeper
 * than 512.
 * Not done: namespaces are not resolved - names are given as written, see XNode::localName().
 */
class XmlParser
{
public:
    /// Elements may not be nested deeper than this.
    static constexpr size_t MAX_DEPTH = 512;

    /**
     * @brief loadFromFile
     *
     * @param fName fName
     * @return XTree
     */
    static XTree loadFromFile(const std::string &fName);

    /**
     * @brief loadFromFile
     *
     * @param fName fName
     * @return XTree
     */
    static XTree loadFromFile(const std::wstring &fName);

    /**
     * @brief loadFromString
     *
     * @param str the document
     * @return XTree
     */
    static XTree loadFromString(std::string_view str);

private:
    static XTree loadFromPath(const auto &path);
    static XTree failed(std::string text);
};

} // namespace psi::xml
