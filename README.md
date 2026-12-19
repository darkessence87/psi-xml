# Description

Reads and writes XML documents (XML 1.0, UTF-8) as a tree in memory. No third-party code.

- [*XmlParser*](https://github.com/darkessence87/psi-xml/blob/master/psi/include/psi/xml/XmlParser.h) — Entry point. Reads a document from a file or from text into an `XTree`. The text is not trusted: whatever the bytes are, the call returns; for a text that is not well-formed xml the tree is not valid and tells where and why (`line 3, column 14: </b> closes <a>`).
- [*XTree*](https://github.com/darkessence87/psi-xml/blob/master/psi/include/psi/xml/XTree.h) — Owns the document; gives its `root()`, a `toString()` serialiser and `saveToFile()`.
- [*XNode*](https://github.com/darkessence87/psi-xml/blob/master/psi/include/psi/xml/XNode.h) — An element: its name, its attributes and what it holds. Read: `name`, `localName`, `prefix`, `attributes`, `attribute`, `getAttribute`, `content`, `children`, `getChildren`, `child`, `text`, `getChildText`. Change: `setAttribute`, `removeAttribute`, `addChild`, `addText`, `setText`, `removeChild`, `clear`.
- [*XName*](https://github.com/darkessence87/psi-xml/blob/master/psi/include/psi/xml/XTypes.h) — `std::string` name of an element or an attribute as written, a prefix included (`x:row`).
- [*XAttribute*](https://github.com/darkessence87/psi-xml/blob/master/psi/include/psi/xml/XTypes.h) — A name with its value.
- [*XValue*](https://github.com/darkessence87/psi-xml/blob/master/psi/include/psi/xml/XTypes.h) — `std::variant<std::string, std::unique_ptr<XNode>>`: one piece of what an element holds, text or a child element. Text and elements keep their order.

# What is supported

| | |
|---|---|
| Read | elements, attributes, text, CDATA sections, the references `&lt;` `&gt;` `&amp;` `&quot;` `&apos;` and `&#...;`; line ends and whitespace in attribute values are normalised as XML 1.0 says |
| Skipped | comments, processing instructions, a document type declaration |
| Refused with the place and a reason in `XTree::error()` | everything that is not well-formed; encodings other than UTF-8; references to entities other than the five above; elements nested deeper than 512 |
| Written | the declaration `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` and the root element; nothing is added between elements, so a document that was read is written with the same elements and text |

Things to know:
- A document type declaration is never processed: it cannot define entities and nothing is ever loaded from outside the text.
- Namespaces are not resolved: names are given as written. `XNode::localName()` gives the name without its prefix.
- Whitespace between elements is text like any other and is kept.
- When writing, characters with a special meaning become references; what xml cannot hold (control characters, bytes that are not UTF-8) is written as U+FFFD. A tree with a name that is not an xml name (`XNode::isName()`) is not written: `toString()` gives an empty string.
- The whole document is held in memory.

The same verdict and the same content as .NET `System.Xml` on 4500 damaged documents.

# Usage

```cpp
#include "psi/xml/XmlParser.h"

#include <iostream>

using namespace psi::xml;

XTree tree("library");
XNode &book = tree.root()->addChild("book");
book.setAttribute("id", "1");
book.addChild("title").setText("Tom & Jerry");
tree.saveToFile("example.xml");

const XTree loaded = XmlParser::loadFromFile("example.xml");
if (!loaded.isValid()) {
    std::cout << loaded.error() << std::endl;
}
for (const XNode *node : loaded.root()->getChildren("book")) {
    std::cout << node->getAttribute("id") << ": " << node->getChildText("title") << std::endl;
}
```

# Usage examples
* [1 Xml examples](https://github.com/darkessence87/psi-xml/blob/master/psi/examples/1_XmlExamples.cpp)
