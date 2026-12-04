/* =========================================================================
 * This file is part of six.sicd-c++
 * =========================================================================
 *
 * (C) Copyright 2026, The Strategem Group, LLC, a CACI, INC. - FEDERAL Company
 *
 * six.sicd-c++ is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this program; If not,
 * see <http://www.gnu.org/licenses/>.
 *
 */

#include <string>
#include <vector>
#include <std/optional>

#include <xml/lite/MinidomParser.h>
#include <xml/lite/Document.h>
#include <io/StringStream.h>
#include <str/Convert.h>

#include <import/six/sicd.h>
#include <six/XmlLite.h>
#include <six/sicd/DataParser.h>

#ifdef _MSC_VER
#pragma warning(disable: 4464) // relative include path contains '..'
#endif
#include "../tests/TestUtilities.h"

#include "TestCase.h"

namespace
{
std::unique_ptr<xml::lite::Element> createWithAttr(
        const std::string& name,
        const std::string& value,
        const std::string& attributeName,
        const std::string& attributeValue)
{
    auto element = xml::lite::Element::create(name);
    if (!value.empty())
    {
        element->setCharacterData(value);
    }
    auto qname = xml::lite::QName("", attributeName);
    element->getAttributes().add(xml::lite::AttributeNode(qname, attributeValue));
    return element;
}
};

TEST_CASE(testGridWeights)
{
    // Construct an example ComplexData object representing a SICD and convert
    // it to an xml lite document
    auto data = createData<six::zfloat>(types::RowCol<size_t>(10, 10));

    six::sicd::ComplexXMLControl control;
    std::vector<std::string> schemaPaths;
    const std::unique_ptr<xml::lite::Document> doc(control.toXML(data.get(), schemaPaths));

    // Modify the document manually to add the child elements in a specific way
    const auto& root = doc->getRootElement();
    xml::lite::Element* grid = root->getElementsByTagName("Grid", true)[0];
    xml::lite::Element* row = grid->getElementsByTagName("Row", false)[0];

    auto wgtFunct = createWithAttr("WgtFunct", "", "size", "4");
    // Add individual Wgt elements out of order to test that SIX uses the index
    // attribute correctly
    wgtFunct->addChild(createWithAttr("Wgt", "1.1", "index", "1"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.3", "index", "3"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.4", "index", "4"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.2", "index", "2"));
    row->addChild(wgtFunct.release());

    // Convert the xml lite document to a string
    io::U8StringStream oss;
    getRootElement(*doc).print(oss);
    auto xml = oss.stream().str();

    // Parse the string holding xml string into a ComplexData object
    auto pComplexData = six::sicd::Utilities::parseDataFromString(xml, nullptr /*pSchemaPaths*/);

    // Confirm that SIX has reordered the child elements by consulting the index
    // attribute
    TEST_ASSERT_EQ(pComplexData->grid->row->weights[0], 1.1);
    TEST_ASSERT_EQ(pComplexData->grid->row->weights[1], 1.2);
    TEST_ASSERT_EQ(pComplexData->grid->row->weights[2], 1.3);
    TEST_ASSERT_EQ(pComplexData->grid->row->weights[3], 1.4);
}

TEST_CASE(testMissing)
{
    // Construct an example ComplexData object representing a SICD and convert
    // it to an xml lite document
    auto data = createData<six::zfloat>(types::RowCol<size_t>(10, 10));

    six::sicd::ComplexXMLControl control;
    std::vector<std::string> schemaPaths;
    const std::unique_ptr<xml::lite::Document> doc(control.toXML(data.get(), schemaPaths));

    // Modify the document manually to add the child elements in a specific way
    const auto& root = doc->getRootElement();
    xml::lite::Element* grid = root->getElementsByTagName("Grid", true)[0];
    xml::lite::Element* row = grid->getElementsByTagName("Row", false)[0];

    auto wgtFunct = createWithAttr("WgtFunct", "", "size", "4");
    // Add individual Wgt elements out of order to test that SIX uses the index
    // attribute correctly
    wgtFunct->addChild(createWithAttr("Wgt", "1.1", "index", "1"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.2", "index", "2"));
    row->addChild(wgtFunct.release());

    // Convert the xml lite document to a string
    io::U8StringStream oss;
    getRootElement(*doc).print(oss);
    auto xml = oss.stream().str();

    // Parsing should fail because there are missing Wgt elements
    TEST_EXCEPTION(six::sicd::Utilities::parseDataFromString(xml, nullptr /*pSchemaPaths*/));
}

TEST_CASE(testDuplicate)
{
    // Construct an example ComplexData object representing a SICD and convert
    // it to an xml lite document
    auto data = createData<six::zfloat>(types::RowCol<size_t>(10, 10));

    six::sicd::ComplexXMLControl control;
    std::vector<std::string> schemaPaths;
    const std::unique_ptr<xml::lite::Document> doc(control.toXML(data.get(), schemaPaths));

    // Modify the document manually to add the child elements in a specific way
    const auto& root = doc->getRootElement();
    xml::lite::Element* grid = root->getElementsByTagName("Grid", true)[0];
    xml::lite::Element* row = grid->getElementsByTagName("Row", false)[0];

    auto wgtFunct = createWithAttr("WgtFunct", "", "size", "4");
    // Add individual Wgt elements out of order to test that SIX uses the index
    // attribute correctly
    wgtFunct->addChild(createWithAttr("Wgt", "1.1", "index", "1"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.3", "index", "3"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.4", "index", "4"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.2", "index", "2"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.4", "index", "4"));
    row->addChild(wgtFunct.release());

    // Convert the xml lite document to a string
    io::U8StringStream oss;
    getRootElement(*doc).print(oss);
    auto xml = oss.stream().str();

    // Parsing should fail because there are duplicate Wgt elements
    TEST_EXCEPTION(six::sicd::Utilities::parseDataFromString(xml, nullptr /*pSchemaPaths*/));
}

TEST_CASE(testInvalid)
{
    // Construct an example ComplexData object representing a SICD and convert
    // it to an xml lite document
    auto data = createData<six::zfloat>(types::RowCol<size_t>(10, 10));

    six::sicd::ComplexXMLControl control;
    std::vector<std::string> schemaPaths;
    const std::unique_ptr<xml::lite::Document> doc(control.toXML(data.get(), schemaPaths));

    // Modify the document manually to add the child elements in a specific way
    const auto& root = doc->getRootElement();
    xml::lite::Element* grid = root->getElementsByTagName("Grid", true)[0];
    xml::lite::Element* row = grid->getElementsByTagName("Row", false)[0];

    auto wgtFunct = createWithAttr("WgtFunct", "", "size", "4");
    // Add individual Wgt elements out of order to test that SIX uses the index
    // attribute correctly
    wgtFunct->addChild(createWithAttr("Wgt", "1.1", "index", "1"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.3", "index", "3"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.4", "index", "4"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.2", "index", "2"));
    wgtFunct->addChild(createWithAttr("Wgt", "1.5", "index", "20"));
    row->addChild(wgtFunct.release());

    // Convert the xml lite document to a string
    io::U8StringStream oss;
    getRootElement(*doc).print(oss);
    auto xml = oss.stream().str();

    // Parsing should fail because there are Wgt elements with invalid index
    // attributes
    TEST_EXCEPTION(six::sicd::Utilities::parseDataFromString(xml, nullptr /*pSchemaPaths*/));
}

TEST_MAIN(
    TEST_CHECK(testGridWeights);
    TEST_CHECK(testMissing);
    TEST_CHECK(testDuplicate);
    TEST_CHECK(testInvalid);
    )

