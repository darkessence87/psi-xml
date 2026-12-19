#include "psi/test/TestHelper.h"
#include "psi/test/psi_mock.h"
#include "psi/test/psi_test.h"

#include "psi/xml/XmlParser.h"

#include "TestTools.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace psi::xml;
using namespace psi::xml::test;
using namespace psi::test;

namespace {

const std::string DECLARATION = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";

} // namespace

TEST(XTreeTests, a_new_tree_has_no_root)
{
    XTree tree;
    EXPECT_TRUE(tree.isValid());
    EXPECT_TRUE(tree.root() == nullptr);
    EXPECT_EQ(tree.toString(), "");
    EXPECT_FALSE(tree.saveToFile(std::string("never_written.xml")));
    EXPECT_EQ(tree.error(), "the document has no root element");

    XNode &root = tree.setRoot("a");
    EXPECT_TRUE(tree.root() == &root);
    EXPECT_EQ(tree.toString(), DECLARATION + "<a/>");
    tree.setRoot("b");
    EXPECT_EQ(tree.toString(), DECLARATION + "<b/>");
}

TEST(XTreeTests, a_document_is_built_and_written)
{
    XTree tree("library");
    XNode *root = tree.root();
    ASSERT_TRUE(root != nullptr);
    root->setAttribute("name", "city");
    XNode &book = root->addChild("book");
    book.setAttribute("id", "1");
    book.addChild("title").setText("First");
    book.addChild("year").addText("1990");
    root->addChild("empty");
    root->addText("tail");

    EXPECT_EQ(tree.toString(), DECLARATION + "<library name=\"city\"><book id=\"1\"><title>First</title><year>1990</year></book>"
                                             "<empty/>tail</library>");
    EXPECT_EQ(book.toString(), "<book id=\"1\"><title>First</title><year>1990</year></book>");
    std::string out = "before ";
    book.child("title")->appendTo(out);
    EXPECT_EQ(out, "before <title>First</title>");

    const XTree back = XmlParser::loadFromString(tree.toString());
    ASSERT_TRUE(back.isValid()) << back.error();
    EXPECT_TRUE(same(tree, back));
}

TEST(XTreeTests, attributes_are_set_replaced_and_removed)
{
    XNode node("n");
    node.setAttribute("a", "1");
    node.setAttribute("b", "2");
    node.setAttribute("c", "3");
    node.setAttribute("b", "two"); // a new value at the same place
    ASSERT_EQ(node.attributes().size(), 3u);
    EXPECT_EQ(node.toString(), "<n a=\"1\" b=\"two\" c=\"3\"/>");
    ASSERT_TRUE(node.attribute("b") != nullptr);
    EXPECT_EQ(*node.attribute("b"), "two");

    EXPECT_FALSE(node.removeAttribute("missing"));
    EXPECT_TRUE(node.removeAttribute("a"));
    EXPECT_FALSE(node.hasAttribute("a"));
    EXPECT_EQ(node.toString(), "<n b=\"two\" c=\"3\"/>");
    node.setAttribute("empty", "");
    EXPECT_TRUE(node.hasAttribute("empty"));
    EXPECT_EQ(node.toString(), "<n b=\"two\" c=\"3\" empty=\"\"/>");
}

TEST(XTreeTests, content_is_added_replaced_and_removed)
{
    XNode node("n");
    node.addText("");
    EXPECT_EQ(node.content().size(), 0u);
    node.addText("one");
    node.addText(" two"); // text after text is one piece
    ASSERT_EQ(node.content().size(), 1u);
    EXPECT_EQ(node.text(), "one two");

    XNode &first = node.addChild("c");
    node.addText("three");
    auto made = std::make_unique<XNode>("d");
    made->setAttribute("k", "v");
    XNode &second = node.addChild(std::move(made));
    XNode &third = node.addChild("c");
    EXPECT_EQ(node.toString(), "<n>one two<c/>three<d k=\"v\"/><c/></n>");
    EXPECT_EQ(node.text(), "one twothree");
    EXPECT_EQ(node.children().size(), 3u);
    EXPECT_EQ(node.getChildren("c").size(), 2u);
    EXPECT_TRUE(node.child("c") == &first);
    EXPECT_TRUE(node.child("d") == &second);
    EXPECT_TRUE(node.child("x") == nullptr);

    // a change through the pointer given by child()
    node.child("d")->setText("inside");
    EXPECT_EQ(node.getChildText("d"), "inside");

    EXPECT_FALSE(node.removeChild(nullptr));
    EXPECT_FALSE(node.removeChild(&node));
    EXPECT_TRUE(node.removeChild(&first));
    EXPECT_TRUE(node.child("c") == &third);
    EXPECT_EQ(node.toString(), "<n>one twothree<d k=\"v\">inside</d><c/></n>");

    node.setAttribute("kept", "yes");
    node.setText("only text");
    EXPECT_EQ(node.toString(), "<n kept=\"yes\">only text</n>");
    node.clear();
    EXPECT_EQ(node.toString(), "<n kept=\"yes\"/>");
}

TEST(XTreeTests, characters_with_a_meaning_are_written_as_references_and_come_back)
{
    const std::vector<std::string> texts = {
        "plain",
        "1 < 2 && 3 > 2",
        "<tag attr=\"v\">&amp;</tag>",
        "quotes \" and '",
        "]]>",
        " leading and trailing ",
        "   ",
        "tab\there",
        "line\nfeed",
        "carriage\rreturn",
        "both\r\nof them",
        "\r\n\t \r",
        "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xE2\x82\xAC \xF0\x9F\x98\x80",
        "&#65; is not a reference here",
    };
    for (const auto &text : texts) {
        XTree tree("a");
        tree.root()->setAttribute("v", text);
        tree.root()->addChild("t").setText(text);
        const std::string written = tree.toString();
        const XTree back = XmlParser::loadFromString(written);
        ASSERT_TRUE(back.isValid()) << back.error() << "\n" << written;
        EXPECT_EQ(back.root()->getAttribute("v"), text) << written;
        EXPECT_EQ(back.root()->getChildText("t"), text) << written;
        EXPECT_TRUE(same(tree, back)) << written;
    }

    XNode node("a");
    node.setAttribute("v", "<&>\"'\t\n\r");
    node.setText("<&>\"'\t\n\r");
    EXPECT_EQ(node.toString(), "<a v=\"&lt;&amp;>&quot;'&#9;&#10;&#13;\">&lt;&amp;&gt;\"'\t\n&#13;</a>");
}

TEST(XTreeTests, what_xml_cannot_hold_is_written_as_the_replacement_character)
{
    using namespace std::string_literals;
    XNode node("a");
    node.setAttribute("v", "x\x01y");
    node.setText("a\0b\x1F" "c\xFF" "d\xC3" "e\xED\xA0\x80" "f\xEF\xBF\xBFg\xE2\x82"s);
    const std::string written = node.toString();
    EXPECT_EQ(written, "<a v=\"x\xEF\xBF\xBDy\">a\xEF\xBF\xBD" "b\xEF\xBF\xBD" "c\xEF\xBF\xBD" "d\xEF\xBF\xBD"
                       "e\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD" "f\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBDg\xEF\xBF\xBD\xEF\xBF\xBD</a>");
    // so what is written can always be read
    EXPECT_TRUE(XmlParser::loadFromString(written).isValid());
}

TEST(XTreeTests, a_name_that_is_not_an_xml_name_is_not_written)
{
    for (const std::string name : {"a", "A", "_a", ":a", "a1", "a-b", "a.b", "a_b", "x:row", "xml:space", "\xD0\xB8\xD0\xBC\xD1\x8F", "a\xC3\xA9"}) {
        EXPECT_TRUE(XNode::isName(name)) << name;
    }
    for (const std::string name : {"", "1a", "-a", ".a", "a b", " a", "a<", "a>", "a&", "a=", "a\"", "a/", "a\n", "a\xFF", "\xC3"}) {
        EXPECT_FALSE(XNode::isName(name)) << name;
    }

    XTree badRoot("1bad");
    EXPECT_EQ(badRoot.toString(), "");
    EXPECT_EQ(badRoot.root()->toString(), "");
    EXPECT_FALSE(badRoot.saveToFile(std::string("never_written.xml")));
    EXPECT_EQ(badRoot.error(), "the document has a name that is not an xml name");

    XTree badAttribute("a");
    badAttribute.root()->addChild("b").addChild("c").setAttribute("bad name", "v");
    EXPECT_EQ(badAttribute.toString(), "");
    std::string out = "kept";
    badAttribute.root()->appendTo(out);
    EXPECT_EQ(out, "kept");

    XTree badChild("a");
    badChild.root()->addChild("b").addChild("");
    EXPECT_EQ(badChild.toString(), "");
    // the part of the tree without the bad name is written
    EXPECT_EQ(badAttribute.root()->child("b")->child("c")->toString(), "");
    badAttribute.root()->child("b")->child("c")->removeAttribute("bad name");
    EXPECT_EQ(badAttribute.toString(), DECLARATION + "<a><b><c/></b></a>");
}

TEST(XTreeTests, the_files_of_a_workbook_are_written_and_read_again_without_a_change)
{
    for (const auto &name : xlsxFiles()) {
        const XTree tree = XmlParser::loadFromFile(xlsxPath(name));
        ASSERT_TRUE(tree.isValid()) << name << ": " << tree.error();
        const std::string written = tree.toString();
        ASSERT_TRUE(!written.empty()) << name;
        const XTree back = XmlParser::loadFromString(written);
        ASSERT_TRUE(back.isValid()) << name << ": " << back.error();
        EXPECT_TRUE(same(tree, back)) << name;
        // written again it is the same text
        EXPECT_TRUE(back.toString() == written) << name;
        // nothing is added. The text may get a little shorter: <v></v> is written as <v/>, and a
        // quote in text as it is, not as &quot;
        const std::string original = readFile(xlsxPath(name));
        EXPECT_TRUE(written.size() <= original.size() + 2 && written.size() + original.size() / 100 + 64 > original.size())
            << name << ": " << original.size() << " -> " << written.size();
    }
}

TEST(XTreeTests, a_document_is_saved_to_a_file_and_loaded_from_it)
{
    XTree tree("root");
    tree.root()->setAttribute("a", "\xD0\xB6 & <");
    tree.root()->addChild("child").setText("text\nwith lines\r\n");

    ASSERT_TRUE(tree.saveToFile(std::string("xml_saved_narrow.xml"))) << tree.error();
    ASSERT_TRUE(tree.saveToFile(std::wstring(L"xml_saved_wide.xml"))) << tree.error();
    EXPECT_TRUE(readFile("xml_saved_narrow.xml") == tree.toString());
    EXPECT_TRUE(readFile("xml_saved_wide.xml") == tree.toString());

    const XTree narrow = XmlParser::loadFromFile(std::string("xml_saved_narrow.xml"));
    const XTree wide = XmlParser::loadFromFile(std::wstring(L"xml_saved_wide.xml"));
    ASSERT_TRUE(narrow.isValid()) << narrow.error();
    ASSERT_TRUE(wide.isValid()) << wide.error();
    EXPECT_TRUE(same(tree, narrow));
    EXPECT_TRUE(same(tree, wide));

    EXPECT_FALSE(tree.saveToFile(std::string("no_such_directory/saved.xml")));
    EXPECT_EQ(tree.error(), "cannot open the file for writing");

    std::remove("xml_saved_narrow.xml");
    std::remove("xml_saved_wide.xml");
}
