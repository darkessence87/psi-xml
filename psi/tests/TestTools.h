#pragma once

#include "psi/xml/XmlParser.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace psi::xml::test {

/// The same "random" numbers on every run and every machine.
class Random final
{
public:
    explicit Random(uint64_t seed) noexcept
        : m_state(seed * 2 + 1)
    {
    }

    uint32_t next() noexcept
    {
        m_state = m_state * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<uint32_t>(m_state >> 33);
    }

    size_t below(size_t limit) noexcept
    {
        return next() % limit;
    }

private:
    uint64_t m_state;
};

inline std::string readFile(const std::string &name)
{
    std::ifstream file(name, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

/// The xml files of a workbook saved by Excel, in xml_test_data/xlsx.
inline const std::vector<std::string> &xlsxFiles()
{
    static const std::vector<std::string> files = {
        "[Content_Types].xml",
        "_rels/.rels",
        "xl/_rels/workbook.xml.rels",
        "xl/drawings/drawing1.xml",
        "xl/drawings/drawing2.xml",
        "xl/drawings/drawing3.xml",
        "xl/sharedStrings.xml",
        "xl/styles.xml",
        "xl/theme/theme1.xml",
        "xl/workbook.xml",
        "xl/worksheets/_rels/sheet1.xml.rels",
        "xl/worksheets/_rels/sheet2.xml.rels",
        "xl/worksheets/_rels/sheet3.xml.rels",
        "xl/worksheets/sheet1.xml",
        "xl/worksheets/sheet2.xml",
        "xl/worksheets/sheet3.xml",
    };
    return files;
}

inline std::string xlsxPath(const std::string &name)
{
    return "xml_test_data/xlsx/" + name;
}

/// Whether two elements have the same name, attributes in the same order and the same content.
inline bool same(const XNode &a, const XNode &b)
{
    if (a.name() != b.name() || a.attributes().size() != b.attributes().size() || a.content().size() != b.content().size()) {
        return false;
    }
    for (size_t i = 0; i < a.attributes().size(); ++i) {
        if (a.attributes()[i].name != b.attributes()[i].name || a.attributes()[i].value != b.attributes()[i].value) {
            return false;
        }
    }
    for (size_t i = 0; i < a.content().size(); ++i) {
        const XValue &left = a.content()[i];
        const XValue &right = b.content()[i];
        if (left.index() != right.index()) {
            return false;
        }
        if (const auto *text = std::get_if<std::string>(&left)) {
            if (*text != std::get<std::string>(right)) {
                return false;
            }
        } else if (!same(*std::get<std::unique_ptr<XNode>>(left), *std::get<std::unique_ptr<XNode>>(right))) {
            return false;
        }
    }
    return true;
}

inline bool same(const XTree &a, const XTree &b)
{
    if (a.root() == nullptr || b.root() == nullptr) {
        return a.root() == b.root();
    }
    return same(*a.root(), *b.root());
}

/// The number of elements in and below @p node, itself included.
inline size_t countElements(const XNode &node)
{
    size_t count = 1;
    for (const XNode *child : node.children()) {
        count += countElements(*child);
    }
    return count;
}

} // namespace psi::xml::test
