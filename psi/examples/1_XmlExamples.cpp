#include "psi/xml/XmlParser.h"

#include <iostream>

using namespace psi::xml;

int main()
{
    // build a document and save it
    XTree tree("library");
    XNode &book = tree.root()->addChild("book");
    book.setAttribute("id", "1");
    book.addChild("title").setText("Tom & Jerry <collected>");
    book.addChild("year").setText("1940");
    if (!tree.saveToFile("example.xml")) {
        std::cout << "cannot save: " << tree.error() << std::endl;
        return 1;
    }
    std::cout << tree.toString() << std::endl;

    // read it back
    const XTree loaded = XmlParser::loadFromFile("example.xml");
    if (!loaded.isValid()) {
        std::cout << "cannot read: " << loaded.error() << std::endl;
        return 1;
    }
    for (const XNode *node : loaded.root()->getChildren("book")) {
        std::cout << "book " << node->getAttribute("id") << ": " << node->getChildText("title") << ", "
                  << node->getChildText("year") << std::endl;
    }

    // a text that is not xml
    const XTree broken = XmlParser::loadFromString("<a><b></a>");
    std::cout << broken.error() << std::endl;
    return 0;
}
