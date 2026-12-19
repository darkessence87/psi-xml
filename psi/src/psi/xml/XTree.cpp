#include "psi/xml/XTree.h"

#include <fstream>

#include "Writer.h"

namespace psi::xml {

XTree::XTree(XName rootName)
    : m_root(std::make_unique<XNode>(std::move(rootName)))
{
}

bool XTree::isValid() const
{
    return m_valid;
}

const std::string &XTree::error() const
{
    return m_error;
}

const XNode *XTree::root() const
{
    return m_root.get();
}

XNode *XTree::root()
{
    return m_root.get();
}

XNode &XTree::setRoot(XName name)
{
    m_root = std::make_unique<XNode>(std::move(name));
    return *m_root;
}

std::string XTree::toString() const
{
    std::string out;
    if (m_root == nullptr || !detail::hasValidNames(*m_root)) {
        return out;
    }
    out.append("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
    detail::write(out, *m_root);
    return out;
}

bool XTree::saveToFile(const std::string &fName)
{
    return saveToPath(std::filesystem::path(fName));
}

bool XTree::saveToFile(const std::wstring &fName)
{
    return saveToPath(std::filesystem::path(fName));
}

bool XTree::saveToPath(const std::filesystem::path &path)
{
    const std::string text = toString();
    if (text.empty()) {
        m_error = m_root == nullptr ? "the document has no root element" : "the document has a name that is not an xml name";
        return false;
    }
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        m_error = "cannot open the file for writing";
        return false;
    }
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();
    if (file.fail()) {
        m_error = "cannot write the file";
        return false;
    }
    return true;
}

} // namespace psi::xml
