#pragma once

#include "psi/xml/XNode.h"

namespace psi::xml::detail {

/// Whether the element, its attributes and everything below it have names that xml accepts.
bool hasValidNames(const XNode &node);

/// Append the element with all it holds as xml text. The names are not checked.
void write(std::string &out, const XNode &node);

} // namespace psi::xml::detail
