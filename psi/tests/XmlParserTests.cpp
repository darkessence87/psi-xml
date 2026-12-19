#include "psi/test/TestHelper.h"
#include "psi/test/psi_mock.h"
#include "psi/test/psi_test.h"

#include "psi/xml/XmlParser.h"

#include "TestTools.h"

#include <string>
#include <utility>
#include <vector>

using namespace psi::xml;
using namespace psi::xml::test;
using namespace psi::test;

namespace {

/// The error for a text that is not xml; "valid" if it was read.
std::string errorOf(const std::string &text)
{
    const XTree tree = XmlParser::loadFromString(text);
    if (tree.isValid()) {
        return "valid";
    }
    return tree.root() == nullptr ? tree.error() : "not valid, but has a root";
}

/// The text of the root of a document that must be valid.
std::string rootText(const std::string &text)
{
    const XTree tree = XmlParser::loadFromString(text);
    return tree.isValid() ? tree.root()->text() : "ERROR " + tree.error();
}

} // namespace

TEST(XmlParserTests, elements_attributes_and_text_are_read)
{
    const XTree tree = XmlParser::loadFromString(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<library name=\"city\" open='yes'>"
        "<book id=\"1\"><title>First</title><year>1990</year></book>"
        "<book id=\"2\"><title>Second</title></book>"
        "<empty/>"
        "</library>\n");
    ASSERT_TRUE(tree.isValid()) << tree.error();
    EXPECT_EQ(tree.error(), "");
    const XNode *root = tree.root();
    ASSERT_TRUE(root != nullptr);

    EXPECT_EQ(root->name(), "library");
    ASSERT_EQ(root->attributes().size(), 2u);
    EXPECT_EQ(root->attributes()[0].name, "name");
    EXPECT_EQ(root->attributes()[0].value, "city");
    EXPECT_EQ(root->attributes()[1].name, "open");
    EXPECT_EQ(root->getAttribute("open"), "yes");
    EXPECT_TRUE(root->hasAttribute("name"));
    EXPECT_FALSE(root->hasAttribute("missing"));
    EXPECT_TRUE(root->attribute("missing") == nullptr);
    EXPECT_EQ(root->getAttribute("missing"), "");

    const auto children = root->children();
    ASSERT_EQ(children.size(), 3u);
    EXPECT_EQ(children[0]->name(), "book");
    EXPECT_EQ(children[2]->name(), "empty");
    EXPECT_EQ(children[2]->content().size(), 0u);

    const auto books = root->getChildren("book");
    ASSERT_EQ(books.size(), 2u);
    EXPECT_EQ(books[0]->getAttribute("id"), "1");
    EXPECT_EQ(books[0]->getChildText("title"), "First");
    EXPECT_EQ(books[0]->getChildText("year"), "1990");
    EXPECT_EQ(books[1]->getChildText("title"), "Second");
    EXPECT_EQ(books[1]->getChildText("year"), "");
    EXPECT_TRUE(books[1]->child("year") == nullptr);
    EXPECT_TRUE(root->child("book") == books[0]);
    EXPECT_EQ(root->text(), "");
    EXPECT_EQ(countElements(*root), 7u);
}

TEST(XmlParserTests, what_stands_around_the_root_is_skipped)
{
    const std::vector<std::string> documents = {
        "<a/>",
        "<a></a>",
        "<a ></a >",
        "  \r\n\t<a/>\n\n",
        "\xEF\xBB\xBF<a/>",
        "\xEF\xBB\xBF<?xml version=\"1.0\"?><a/>",
        "<?xml version='1.0' encoding='utf-8' standalone='yes'?><a/>",
        "<?xml version=\"1.0\" encoding = \"US-ASCII\" ?>\r\n<a/>",
        "<!-- before --><a/><!-- after -->",
        "<?xml version=\"1.0\"?><!-- c --><?pi data?><a/><?pi?><!---->",
        "<!DOCTYPE a><a/>",
        "<!DOCTYPE a SYSTEM \"a>.dtd\"><a/>",
        "<!DOCTYPE a [ <!ELEMENT a EMPTY> <!-- ] > --> <!ENTITY e \"]>\"> ]>\n<a/>",
    };
    for (const auto &document : documents) {
        const XTree tree = XmlParser::loadFromString(document);
        ASSERT_TRUE(tree.isValid()) << document << ": " << tree.error();
        EXPECT_EQ(tree.root()->name(), "a") << document;
        EXPECT_EQ(tree.root()->content().size(), 0u) << document;
        EXPECT_EQ(tree.root()->attributes().size(), 0u) << document;
    }
}

TEST(XmlParserTests, references_are_replaced)
{
    EXPECT_EQ(rootText("<a>&lt;&gt;&amp;&quot;&apos;</a>"), "<>&\"'");
    EXPECT_EQ(rootText("<a>1 &lt; 2 &amp;&amp; 3 &gt; 2</a>"), "1 < 2 && 3 > 2");
    EXPECT_EQ(rootText("<a>&#65;&#x42;&#x63;&#0000000000000000000000100;</a>"), "ABcd");
    EXPECT_EQ(rootText("<a>&#xE9;&#x20AC;&#x1F600;&#x10FFFF;</a>"), "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\xF4\x8F\xBF\xBF");
    EXPECT_EQ(rootText("<a>&#9;&#10;&#13;&#xD7FF;&#xE000;&#xFFFD;</a>"), "\t\n\r\xED\x9F\xBF\xEE\x80\x80\xEF\xBF\xBD");
    // a reference is replaced once: its result is text
    EXPECT_EQ(rootText("<a>&amp;lt;&#38;amp;</a>"), "&lt;&amp;");

    const XTree tree = XmlParser::loadFromString("<a b=\"&lt;&quot;&apos;&amp;&#x41;\" c='\"' d=\"'\"/>");
    ASSERT_TRUE(tree.isValid()) << tree.error();
    EXPECT_EQ(tree.root()->getAttribute("b"), "<\"'&A");
    EXPECT_EQ(tree.root()->getAttribute("c"), "\"");
    EXPECT_EQ(tree.root()->getAttribute("d"), "'");
}

TEST(XmlParserTests, text_between_elements_keeps_its_place)
{
    const XTree tree = XmlParser::loadFromString("<p>one <b>two</b> three<i/> <!-- c -->four<![CDATA[ <five> & ]]>six</p>");
    ASSERT_TRUE(tree.isValid()) << tree.error();
    const auto &content = tree.root()->content();
    ASSERT_EQ(content.size(), 5u);
    EXPECT_EQ(std::get<std::string>(content[0]), "one ");
    EXPECT_EQ(std::get<std::unique_ptr<XNode>>(content[1])->name(), "b");
    EXPECT_EQ(std::get<std::string>(content[2]), " three");
    EXPECT_EQ(std::get<std::unique_ptr<XNode>>(content[3])->name(), "i");
    // a comment and a CDATA section do not cut the text in pieces
    EXPECT_EQ(std::get<std::string>(content[4]), " four <five> & six");
    EXPECT_EQ(tree.root()->text(), "one  three four <five> & six");
    EXPECT_EQ(tree.root()->getChildText("b"), "two");

    EXPECT_EQ(rootText("<a><![CDATA[]]></a>"), "");
    EXPECT_EQ(rootText("<a><![CDATA[]]]]><![CDATA[>]]></a>"), "]]>");
    EXPECT_EQ(rootText("<a><![CDATA[&lt;<a>]]></a>"), "&lt;<a>");
    EXPECT_EQ(rootText("<a>x<?pi y?>z</a>"), "xz");
}

TEST(XmlParserTests, whitespace_is_kept_and_line_ends_become_line_feeds)
{
    EXPECT_EQ(rootText("<a>  x  </a>"), "  x  ");
    EXPECT_EQ(rootText("<a> </a>"), " ");
    EXPECT_EQ(rootText("<a>1\r\n2\r3\n4\r\r\n5\r</a>"), "1\n2\n3\n4\n\n5\n");
    EXPECT_EQ(rootText("<a><![CDATA[1\r\n2\r]]></a>"), "1\n2\n");
    // written as a reference a carriage return stays
    EXPECT_EQ(rootText("<a>1&#13;&#10;2</a>"), "1\r\n2");

    const XTree pretty = XmlParser::loadFromString("<a>\n  <b/>\n  <c/>\n</a>");
    ASSERT_TRUE(pretty.isValid());
    EXPECT_EQ(pretty.root()->content().size(), 5u);
    EXPECT_EQ(pretty.root()->children().size(), 2u);
    EXPECT_EQ(pretty.root()->text(), "\n  \n  \n");

    // in an attribute value a tab or a line end written as it is becomes one space
    const XTree tree = XmlParser::loadFromString("<a b=\"1\t2\n3\r\n4\r5  6\" c='&#9;&#10;&#13;'/>");
    ASSERT_TRUE(tree.isValid()) << tree.error();
    EXPECT_EQ(tree.root()->getAttribute("b"), "1 2 3 4 5  6");
    EXPECT_EQ(tree.root()->getAttribute("c"), "\t\n\r");
}

TEST(XmlParserTests, names_are_given_as_written)
{
    const XTree tree = XmlParser::loadFromString(
        "<x:sheet xmlns:x=\"urn:main\" xmlns=\"urn:other\" xml:space=\"preserve\" x:id-1.a_b=\"v\">"
        "<x:row/><row/><\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xBA\xD0\xB0 \xD0\xB8\xD0\xBC\xD1\x8F=\"1\"/></x:sheet>");
    ASSERT_TRUE(tree.isValid()) << tree.error();
    const XNode *root = tree.root();
    EXPECT_EQ(root->name(), "x:sheet");
    EXPECT_TRUE(root->localName() == "sheet");
    EXPECT_TRUE(root->prefix() == "x");
    EXPECT_EQ(root->getAttribute("xmlns:x"), "urn:main");
    EXPECT_EQ(root->getAttribute("xml:space"), "preserve");
    EXPECT_EQ(root->getAttribute("x:id-1.a_b"), "v");

    const auto children = root->children();
    ASSERT_EQ(children.size(), 3u);
    EXPECT_TRUE(children[0]->localName() == "row");
    EXPECT_TRUE(children[0]->prefix() == "x");
    EXPECT_TRUE(children[1]->localName() == "row");
    EXPECT_TRUE(children[1]->prefix().empty());
    EXPECT_EQ(children[2]->name(), "\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xBA\xD0\xB0");
    EXPECT_EQ(children[2]->getAttribute("\xD0\xB8\xD0\xBC\xD1\x8F"), "1");
    // a lookup is by the name as written
    EXPECT_TRUE(root->child("row") == children[1]);
    EXPECT_TRUE(root->child("x:row") == children[0]);
}

TEST(XmlParserTests, a_text_that_is_not_xml_is_refused_with_the_place_and_the_reason)
{
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"", "line 1, column 1: no root element"},
        {"   ", "line 1, column 4: no root element"},
        {"<!-- only a comment -->", "line 1, column 24: no root element"},
        {"text", "line 1, column 1: text before the root element"},
        {"</a>", "line 1, column 1: the root element is expected"},
        {"<![CDATA[x]]>", "line 1, column 1: the root element is expected"},
        {"<a>", "line 1, column 4: the element <a> is not closed"},
        {"<a><b></b>", "line 1, column 11: the element <a> is not closed"},
        {"<a", "line 1, column 3: the tag <a is not closed"},
        {"<a b='1'", "line 1, column 9: the tag <a is not closed"},
        {"<a></a", "line 1, column 7: '>' is expected"},
        {"<a></a b>", "line 1, column 8: '>' is expected"},
        {"<a><b></a>", "line 1, column 7: </a> closes <b>"},
        {"<a></A>", "line 1, column 4: </A> closes <a>"},
        {"<a>\n<b>\n</c></b></a>", "line 3, column 1: </c> closes <b>"},
        {"<a></a><b/>", "line 1, column 8: content after the root element"},
        {"<a/>x", "line 1, column 5: content after the root element"},
        {"<a/><!DOCTYPE a>", "line 1, column 5: content after the root element"},
        {"<a b='1' b='2'/>", "line 1, column 10: the attribute b is given twice"},
        {"<a b=1/>", "line 1, column 6: a quoted value is expected for the attribute b"},
        {"<a b/>", "line 1, column 5: '=' is expected after the attribute name b"},
        {"<a b='1'c='2'/>", "line 1, column 9: whitespace is expected before an attribute"},
        {"<a/ >", "line 1, column 3: whitespace is expected before an attribute"},
        {"<a b='<'/>", "line 1, column 7: '<' in an attribute value; write &lt;"},
        {"<a b='1/>", "line 1, column 6: an attribute value is not closed"},
        {"<a b=\"1'/>", "line 1, column 6: an attribute value is not closed"},
        {"<1a/>", "line 1, column 2: a name is expected"},
        {"< a/>", "line 1, column 2: a name is expected"},
        {"<a><-b/></a>", "line 1, column 5: a name is expected"},
        {"<a 1='2'/>", "line 1, column 4: a name is expected"},
        {"<a><!ELEMENT b></a>", "line 1, column 5: a name is expected"},
        {"<a>&nbsp;</a>", "line 1, column 4: unknown entity &nbsp;"},
        {"<a>&#;</a>", "line 1, column 4: unknown entity &#;"},
        {"<a>&;</a>", "line 1, column 4: unknown entity &;"},
        {"<a b='&e;'/>", "line 1, column 7: unknown entity &e;"},
        {"<a>a & b</a>", "line 1, column 6: '&' does not start a reference; write &amp;"},
        {"<a>&lt</a>", "line 1, column 4: '&' does not start a reference; write &amp;"},
        {"<a>&#x;</a>", "line 1, column 4: bad character reference"},
        {"<a>&#12a;</a>", "line 1, column 4: bad character reference"},
        {"<a>&#xG;</a>", "line 1, column 4: bad character reference"},
        {"<a>&#0;</a>", "line 1, column 4: a reference to a character that xml cannot hold"},
        {"<a>&#8;</a>", "line 1, column 4: a reference to a character that xml cannot hold"},
        {"<a>&#xD800;</a>", "line 1, column 4: a reference to a character that xml cannot hold"},
        {"<a>&#xFFFE;</a>", "line 1, column 4: a reference to a character that xml cannot hold"},
        {"<a>&#x110000;</a>", "line 1, column 4: a reference to a character that xml cannot hold"},
        {"<a>&#99999999999999999999;</a>", "line 1, column 4: a reference to a character that xml cannot hold"},
        {"<a><!-- x</a>", "line 1, column 4: a comment is not closed"},
        {"<a><!--></a>", "line 1, column 4: a comment is not closed"},
        {"<a><![CDATA[x</a>", "line 1, column 4: a CDATA section is not closed"},
        {"<a><?pi x</a>", "line 1, column 4: a processing instruction is not closed"},
        {"<a><?></a>", "line 1, column 6: a name is expected"},
        {"<a><?p:i$ x?></a>", "line 1, column 9: whitespace is expected after the name of a processing instruction"},
        {"<a><!-- a -- b --></a>", "line 1, column 11: '--' inside a comment"},
        {"<a>x]]>y</a>", "line 1, column 5: ']]>' in text; write ]]&gt;"},
        {"<?xml version='1.0'", "line 1, column 20: bad xml declaration"},
        {"<?xml version='1.0'encoding='UTF-8'?><a/>", "line 1, column 20: bad xml declaration"},
        {"<?xml version='1.0' standalone='maybe'?><a/>", "line 1, column 21: bad xml declaration"},
        {"<?xml version='1.0' standalone='yes' encoding='UTF-8'?><a/>", "line 1, column 38: bad xml declaration"},
        {"<?xml version='2.0'?><a/>", "line 1, column 7: bad xml declaration: version=\"1.0\" is expected"},
        {"<?xml encoding='UTF-8'?><a/>", "line 1, column 7: bad xml declaration: version=\"1.0\" is expected"},
        {"<?xml  ?><a/>", "line 1, column 8: bad xml declaration: version=\"1.0\" is expected"},
        {"<a/><?xml version='1.0'?>", "line 1, column 5: an xml declaration may only stand at the very start of the document"},
        {" <?xml version='1.0'?><a/>", "line 1, column 2: an xml declaration may only stand at the very start of the document"},
        {"<a><?XML x?></a>", "line 1, column 4: an xml declaration may only stand at the very start of the document"},
        {"<!DOCTYPE a [", "line 1, column 1: the document type declaration is not closed"},
        {"<!DOCTYPE a \"><a/>", "line 1, column 1: the document type declaration is not closed"},
        {"<a>\xC3\xA9&x;</a>", "line 1, column 5: unknown entity &x;"},
        {"<a>\n\xD0\xB6\xD0\xB6</b>", "line 2, column 3: </b> closes <a>"},
    };
    for (const auto &[text, error] : cases) {
        EXPECT_EQ(errorOf(text), error) << text;
    }
}

TEST(XmlParserTests, only_utf8_is_read)
{
    using namespace std::string_literals;
    EXPECT_EQ(errorOf("\xFF\xFE<\0a\0/\0>\0"s), "line 1, column 1: the document is in UTF-16; only UTF-8 is supported");
    EXPECT_EQ(errorOf("\xFE\xFF\0<\0a\0/\0>"s), "line 1, column 1: the document is in UTF-16; only UTF-8 is supported");
    EXPECT_EQ(errorOf("<?xml version=\"1.0\" encoding=\"windows-1251\"?><a/>"),
              "line 1, column 21: the document is in windows-1251; only UTF-8 is supported");
    EXPECT_EQ(errorOf("<?xml version=\"1.0\" encoding='UTF-16'?><a/>"),
              "line 1, column 21: the document is in utf-16; only UTF-8 is supported");
    EXPECT_EQ(errorOf("<?xml version=\"1.0\" encoding=utf-8?><a/>"), "line 1, column 30: bad xml declaration");

    // bytes that are not UTF-8, wherever they stand
    EXPECT_EQ(errorOf("<a>\xFF</a>"), "line 1, column 4: the text is not UTF-8");
    EXPECT_EQ(errorOf("<a>\x80</a>"), "line 1, column 4: the text is not UTF-8");
    EXPECT_EQ(errorOf("<a>\xC0\x80</a>"), "line 1, column 4: the text is not UTF-8");     // overlong form of U+0000
    EXPECT_EQ(errorOf("<a>\xE0\x80\xAF</a>"), "line 1, column 4: the text is not UTF-8"); // overlong form of '/'
    EXPECT_EQ(errorOf("<a>\xED\xA0\x80</a>"), "line 1, column 4: the text is not UTF-8"); // half of a surrogate pair
    EXPECT_EQ(errorOf("<a>\xEF\xBF\xBF</a>"), "line 1, column 4: the text is not UTF-8"); // U+FFFF
    EXPECT_EQ(errorOf("<a>\xF4\x90\x80\x80</a>"), "line 1, column 4: the text is not UTF-8"); // above U+10FFFF
    EXPECT_EQ(errorOf("<a>\xE2\x82"), "line 1, column 4: the text is not UTF-8");
    EXPECT_EQ(errorOf("<a b='\xC3'/>"), "line 1, column 7: the text is not UTF-8");
    EXPECT_EQ(errorOf("<!-- \xFF --><a/>"), "line 1, column 6: the text is not UTF-8");

    // control characters
    EXPECT_EQ(errorOf("<a>\x01</a>"), "line 1, column 4: a control character that xml cannot hold");
    EXPECT_EQ(errorOf("<a>\x1F</a>"), "line 1, column 4: a control character that xml cannot hold");
    EXPECT_EQ(errorOf("<a>x\0y</a>"s), "line 1, column 5: a control character that xml cannot hold");
    EXPECT_EQ(errorOf("<a b='\x0B'/>"), "line 1, column 7: a control character that xml cannot hold");

    // what is allowed: every length of UTF-8 and the three control characters
    EXPECT_EQ(rootText("<a>\t\n\x7F\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBD\xF0\x90\x80\x80\xF4\x8F\xBF\xBF</a>"),
              "\t\n\x7F\xC2\x80\xDF\xBF\xE0\xA0\x80\xEF\xBF\xBD\xF0\x90\x80\x80\xF4\x8F\xBF\xBF");
}

TEST(XmlParserTests, elements_may_be_nested_512_deep_and_no_deeper)
{
    const auto nested = [](size_t depth) {
        std::string text;
        for (size_t i = 0; i < depth; ++i) {
            text += "<e>";
        }
        for (size_t i = 0; i < depth; ++i) {
            text += "</e>";
        }
        return text;
    };
    const XTree deepest = XmlParser::loadFromString(nested(XmlParser::MAX_DEPTH));
    ASSERT_TRUE(deepest.isValid()) << deepest.error();
    EXPECT_EQ(countElements(*deepest.root()), XmlParser::MAX_DEPTH);

    EXPECT_EQ(errorOf(nested(XmlParser::MAX_DEPTH + 1)), "line 1, column 1537: elements are nested deeper than 512");
    // a million open tags: refused at once, the memory and the stack are not at risk
    std::string bomb;
    for (int i = 0; i < 1000000; ++i) {
        bomb += "<e>";
    }
    EXPECT_EQ(errorOf(bomb), "line 1, column 1537: elements are nested deeper than 512");

    // empty elements next to each other are not nested
    std::string wide = "<r>";
    for (int i = 0; i < 100000; ++i) {
        wide += "<e/>";
    }
    wide += "</r>";
    const XTree tree = XmlParser::loadFromString(wide);
    ASSERT_TRUE(tree.isValid()) << tree.error();
    EXPECT_EQ(tree.root()->content().size(), 100000u);
}

TEST(XmlParserTests, the_files_of_a_workbook_saved_by_excel_are_read)
{
    const std::vector<std::pair<std::string, std::string>> roots = {
        {"[Content_Types].xml", "Types"},
        {"_rels/.rels", "Relationships"},
        {"xl/workbook.xml", "workbook"},
        {"xl/sharedStrings.xml", "sst"},
        {"xl/styles.xml", "styleSheet"},
        {"xl/theme/theme1.xml", "a:theme"},
        {"xl/drawings/drawing1.xml", "xdr:wsDr"},
        {"xl/worksheets/sheet1.xml", "worksheet"},
    };
    for (const auto &[name, root] : roots) {
        const XTree tree = XmlParser::loadFromFile(xlsxPath(name));
        ASSERT_TRUE(tree.isValid()) << name << ": " << tree.error();
        EXPECT_EQ(tree.root()->name(), root) << name;
    }
    for (const auto &name : xlsxFiles()) {
        const XTree tree = XmlParser::loadFromFile(xlsxPath(name));
        ASSERT_TRUE(tree.isValid()) << name << ": " << tree.error();
        const XTree wide = XmlParser::loadFromFile(std::wstring(L"xml_test_data/xlsx/") + std::wstring(name.begin(), name.end()));
        ASSERT_TRUE(wide.isValid()) << name;
        EXPECT_TRUE(same(tree, wide)) << name;
    }

    // what the workbook says about itself
    const XTree workbook = XmlParser::loadFromFile(xlsxPath("xl/workbook.xml"));
    ASSERT_TRUE(workbook.isValid());
    const XNode *sheets = workbook.root()->child("sheets");
    ASSERT_TRUE(sheets != nullptr);
    const auto sheetList = sheets->getChildren("sheet");
    ASSERT_EQ(sheetList.size(), 3u);
    for (const XNode *sheet : sheetList) {
        EXPECT_TRUE(!sheet->getAttribute("name").empty());
        EXPECT_TRUE(!sheet->getAttribute("r:id").empty());
    }

    // the shared strings: as many <si> as the table says
    const XTree strings = XmlParser::loadFromFile(xlsxPath("xl/sharedStrings.xml"));
    ASSERT_TRUE(strings.isValid());
    EXPECT_EQ(std::to_string(strings.root()->getChildren("si").size()), strings.root()->getAttribute("uniqueCount"));

    // a sheet: rows with cells
    const XTree sheet = XmlParser::loadFromFile(xlsxPath("xl/worksheets/sheet1.xml"));
    ASSERT_TRUE(sheet.isValid());
    const XNode *data = sheet.root()->child("sheetData");
    ASSERT_TRUE(data != nullptr);
    const auto rows = data->getChildren("row");
    ASSERT_TRUE(rows.size() > 10u);
    size_t cells = 0;
    for (const XNode *row : rows) {
        EXPECT_TRUE(!row->getAttribute("r").empty());
        cells += row->getChildren("c").size();
    }
    EXPECT_TRUE(cells > rows.size());

    const XTree missing = XmlParser::loadFromFile("xml_test_data/no_such_file.xml");
    EXPECT_FALSE(missing.isValid());
    EXPECT_EQ(missing.error(), "cannot open the file");
    EXPECT_TRUE(missing.root() == nullptr);
}

TEST(XmlParserTests, a_document_cut_anywhere_is_refused)
{
    const std::string document = readFile(xlsxPath("xl/workbook.xml"));
    ASSERT_TRUE(!document.empty());
    ASSERT_TRUE(XmlParser::loadFromString(document).isValid());
    ASSERT_TRUE(document.back() == '>');

    size_t refused = 0;
    for (size_t size = 0; size < document.size(); ++size) {
        const XTree tree = XmlParser::loadFromString(std::string_view(document).substr(0, size));
        if (!tree.isValid() && tree.root() == nullptr && !tree.error().empty()) {
            ++refused;
        }
    }
    EXPECT_EQ(refused, document.size());
}

TEST(XmlParserTests, damaged_documents_never_read_outside_and_what_is_accepted_can_be_written_and_read_again)
{
    // The address sanitizer must stay silent whatever the bytes are.
    Random random(31);
    size_t accepted = 0;
    size_t total = 0;
    for (const std::string name : {"xl/workbook.xml", "xl/worksheets/_rels/sheet2.xml.rels", "[Content_Types].xml"}) {
        const std::string document = readFile(xlsxPath(name));
        ASSERT_TRUE(!document.empty());
        for (int i = 0; i < 15000; ++i) {
            std::string damaged = document;
            const size_t changes = 1 + random.below(3);
            for (size_t c = 0; c < changes; ++c) {
                const size_t at = random.below(damaged.size());
                switch (random.below(4)) {
                case 0:
                    damaged[at] = static_cast<char>(random.next());
                    break;
                case 1:
                    damaged[at] = "<>&\"'/=;#![]-? \n"[random.below(16)];
                    break;
                case 2:
                    damaged.erase(at, 1 + random.below(8));
                    break;
                default:
                    damaged.insert(at, damaged.substr(random.below(damaged.size()), random.below(12)));
                    break;
                }
                if (damaged.empty()) {
                    damaged = "<";
                }
            }
            ++total;
            const XTree tree = XmlParser::loadFromString(damaged);
            if (!tree.isValid()) {
                EXPECT_TRUE(tree.root() == nullptr);
                EXPECT_TRUE(!tree.error().empty());
                continue;
            }
            ++accepted;
            const std::string written = tree.toString();
            EXPECT_TRUE(!written.empty());
            const XTree again = XmlParser::loadFromString(written);
            EXPECT_TRUE(again.isValid()) << again.error() << "\n" << written;
            EXPECT_TRUE(same(tree, again)) << written;
        }
    }
    // most damage breaks the document, some does not (a changed letter in a value)
    EXPECT_TRUE(accepted > 0u);
    EXPECT_TRUE(accepted < total);

    for (int i = 0; i < 20000; ++i) {
        std::string garbage(1 + random.below(60), '\0');
        for (char &c : garbage) {
            c = "<>&\"'/=;#![]-?x a\n\xC3\xA9"[random.below(20)];
        }
        XmlParser::loadFromString(garbage);
    }
}
