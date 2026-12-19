#pragma once

#include <memory>
#include <string>
#include <variant>

namespace psi::xml {

class XNode;

/**
 * @brief XName is the name of an element or an attribute as it is written, a prefix included
 * ("row", "x:row", "xml:space"). Namespaces are not resolved.
 *
 */
using XName = std::string;

/**
 * @brief XAttribute is one attribute of an element. The value is the text itself: references
 * such as &amp; are already replaced.
 *
 */
struct XAttribute {
    XName name;
    std::string value;
};

/**
 * @brief XValue is one piece of what an element holds: text or a child element
 *
 */
using XValue = std::variant<std::string, std::unique_ptr<XNode>>;

} // namespace psi::xml
