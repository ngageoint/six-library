/* =========================================================================
 * This file is part of six-c++
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
 *
 * six-c++ is free software; you can redistribute it and/or modify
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
#include <six/XMLParser.h>

#include <assert.h>

#include <string>

#include <nitf/coda-oss.hpp>
#include <except/Exception.h>
#include <str/Convert.h>
#include <logging/NullLogger.h>
#include <six/Utilities.h>
#include <six/Init.h>
#include <six/XmlLite.h>

namespace
{
typedef xml::lite::Element* XMLElem;
}

namespace six
{
    XMLParser::XMLParser(const std::string& defaultURI, bool addClassAttributes,
        logging::Logger* log, bool ownLog) : mXmlLite(xml::lite::Uri(defaultURI), addClassAttributes, log, ownLog)
    {
    }
    XMLParser::XMLParser(const std::string& defaultURI, bool addClassAttributes, std::unique_ptr<logging::Logger>&& log) :
        mXmlLite(xml::lite::Uri(defaultURI), addClassAttributes, std::move(log)) { }
    XMLParser::XMLParser(const std::string& defaultURI, bool addClassAttributes, logging::Logger& log) :
        mXmlLite(xml::lite::Uri(defaultURI), addClassAttributes, log) { }

XMLElem XMLParser::newElement(const std::string& name, XMLElem parent) const
{
    return mXmlLite.newElement(name, parent);
}
xml::lite::Element& XMLParser::newElement(const std::string& name, xml::lite::Element& parent) const
{
    return mXmlLite.newElement(name, parent);
}

XMLElem XMLParser::newElement(const std::string& name,
        const std::string& uri, XMLElem parent)
{
    return XmlLite::newElement(xml::lite::QName(xml::lite::Uri(uri), name), parent);
}
xml::lite::Element& XMLParser::newElement(const std::string& name, const std::string& uri, xml::lite::Element& parent)
{
    return  XmlLite::newElement(xml::lite::QName(xml::lite::Uri(uri), name), parent);
}

XMLElem XMLParser::newElement(const std::string& name,
        const std::string& uri, const std::string& characterData,
        XMLElem parent)
{
    return XmlLite::newElement(xml::lite::QName(xml::lite::Uri(uri), name), characterData, parent);
}
XMLElem XMLParser::newElement(const std::string& name,
    const std::string& uri, const std::u8string& characterData,
    XMLElem parent)
{
    return XmlLite::newElement(xml::lite::QName(xml::lite::Uri(uri), name), characterData, parent);
}

XMLElem XMLParser::createString(const std::string& name,
        const std::string& uri, const std::string& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createString(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}

XMLElem XMLParser::createString(const std::string& name,
    const std::string& uri, const std::u8string& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createString(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}

XMLElem XMLParser::createDouble(const std::string& name, const std::string& uri, double p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createDouble(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}
XMLElem XMLParser::createDouble(const std::string& name, const std::string& uri, const std::optional<double>& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createDouble(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}
xml::lite::Element& XMLParser::createDouble(const std::string& name, double p, xml::lite::Element& parent) const
{
    return mXmlLite.createDouble(name, p, parent);
}
XMLElem XMLParser::createDouble(const std::string& name, double p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &createDouble(name, p, *parent);
}
XMLElem XMLParser::createDouble(const std::string& name, const std::optional<double>& p,
    XMLElem parent) const
{
    return createDouble(name, p.value(), parent);
}

XMLElem XMLParser::createOptionalDouble(const std::string& name, const std::string& uri, double p, XMLElem parent) const
{
    assert(parent != nullptr);
    return mXmlLite.createOptionalDouble(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}
XMLElem XMLParser::createOptionalDouble(const std::string& name, const std::string& uri, const std::optional<double>& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return mXmlLite.createOptionalDouble(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}
XMLElem XMLParser::createOptionalDouble(const std::string& name, double p, XMLElem parent) const
{
    assert(parent != nullptr);
    return mXmlLite.createOptionalDouble(name, p, *parent);
}
XMLElem XMLParser::createOptionalDouble(const std::string& name, const std::optional<double>& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return mXmlLite.createOptionalDouble(name, p, *parent);
}

XMLElem XMLParser::createBooleanType(const std::string& name,
        const std::string& uri, BooleanType p, XMLElem parent) const
{
    assert(parent != nullptr);
    return mXmlLite.createBooleanType(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}
XMLElem XMLParser::createBooleanType(const std::string& name, BooleanType p,
        XMLElem parent) const
{
    assert(parent != nullptr);
    return mXmlLite.createBooleanType(name, p, *parent);
}

XMLElem XMLParser::createDateTime(const std::string& name,
        const std::string& uri, const DateTime& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createDateTime(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}

XMLElem XMLParser::createDateTime(const std::string& name, const DateTime& p,
        XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createDateTime(name, p, *parent);
}

XMLElem XMLParser::createDate(const std::string& name,
        const std::string& uri, const DateTime& p, XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createDate(xml::lite::QName(xml::lite::Uri(uri), name), p, *parent);
}
XMLElem XMLParser::createDate(const std::string& name, const DateTime& p,
        XMLElem parent) const
{
    assert(parent != nullptr);
    return &mXmlLite.createDate(name, p, *parent);
}

xml::lite::Element& XMLParser::getFirstAndOnly(const xml::lite::Element& parent, const std::string& tag)
{
    return XmlLite::getFirstAndOnly(parent, tag);
}
XMLElem XMLParser::getFirstAndOnly(const xml::lite::Element* parent, const std::string& tag)
{
    assert(parent != nullptr);
    return & getFirstAndOnly(*parent, tag);
}

void XMLParser::getFirstAndOnly(const xml::lite::Element& parent, const std::string& tag, double& value) const
{
    parseDouble(getFirstAndOnly(parent, tag), value);
}


xml::lite::Element* XMLParser::getOptional(const xml::lite::Element& parent, const std::string& tag)
{
    return XmlLite::getOptional(parent, tag);
}
XMLElem XMLParser::getOptional(const xml::lite::Element* parent, const std::string& tag)
{
    assert(parent != nullptr);
    return getOptional(*parent, tag);
}

XMLElem XMLParser::require(XMLElem element, const std::string& name)
{
    return & XmlLite::require(element, name);
}

bool XMLParser::parseDouble(const xml::lite::Element& element, double& value) const
{
    return mXmlLite.parseDouble(element, value);
}
bool XMLParser::parseDouble(const xml::lite::Element* element, double& value) const
{
    assert(element != nullptr);
    return mXmlLite.parseDouble(*element, value);
}
void XMLParser::parseDouble(const xml::lite::Element* element, std::optional<double>& value) const
{
    assert(element != nullptr);
    mXmlLite.parseDouble(*element, value);
}

bool XMLParser::parseOptionalDouble(const xml::lite::Element* parent, const std::string& tag, double& value) const
{
    assert(parent != nullptr);
    return mXmlLite.parseOptionalDouble(*parent, tag, value);
}
bool XMLParser::parseOptionalDouble(const xml::lite::Element* parent, const std::string& tag, std::optional<double>& value) const
{
    assert(parent != nullptr);
    return mXmlLite.parseOptionalDouble(*parent, tag, value);
}

void XMLParser::parseComplex(const xml::lite::Element* element, six::zdouble& value) const
{
    assert(element != nullptr);
    mXmlLite.parseComplex(*element, value);
}

void XMLParser::parseString(const xml::lite::Element& element, std::string& value) const
{
    value = element.getCharacterData();
}
void XMLParser::parseString(const xml::lite::Element* element, std::string& value) const
{
    assert(element != nullptr);
    parseString(*element, value);
}
bool XMLParser::parseString(const xml::lite::Element* element,
                            std::u8string& value) const
{
    assert(element != nullptr);
    parseString(*element, value);
    return !value.empty();
}
bool XMLParser::parseString(const xml::lite::Element& element, std::u8string& value) const
{
    element.getCharacterData(value);
    return !value.empty();
}

bool XMLParser::parseOptionalString(const xml::lite::Element& parent, const std::string& tag, std::string& value) const
{
    return mXmlLite.parseOptionalString(parent, tag, value);
}

// Retrieve a list of elements with a given tag.  Requires the "size" attribute
// on the parent element and each child to have an "index" attribute.  Indices
// are 1-based.  Throws an exception if an index is missing or duplicated.
void XMLParser::getSortedElementList(const xml::lite::Element& elem, const std::string& tag, std::vector<XMLElem>& list, size_t expected)
{
    size_t size = expected ? expected : str::toType<size_t>(elem.getAttributes().getValue("size"));

    std::vector<XMLElem> unsorted;
    elem.getElementsByTagName(tag, unsorted);

    std::set<size_t> seen;
    list.resize(size);
    for (const auto& it : unsorted)
    {
        size_t index = str::toType<size_t>(it->getAttributes().getValue("index"));
        if (seen.count(index))
        {
            throw except::Exception(Ctxt(FmtX("Duplicate \"index\" attribute for element \"%s\": index=%d", tag, index)));
        }
        if (index == 0 || index > list.size())
        {
            throw except::Exception(Ctxt(FmtX("Invalid \"index\" attribute for element \"%s\": size=%d, index=%d", tag, size, index)));
        }
        list.at(index - 1) = it;
        seen.insert(index);
    }
    if (seen.size() != size)
    {
        throw except::Exception(Ctxt(FmtX("Missing one or more elements from counted list of elements \"%s\"", tag)));
    }
}

}
