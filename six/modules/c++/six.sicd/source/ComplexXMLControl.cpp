/* =========================================================================
 * This file is part of six.sicd-c++
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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

#include <assert.h>

#include <six/sicd/ComplexXMLControl.h>
#include <six/sicd/ComplexData.h>
#include <six/sicd/ComplexXMLParser040.h>
#include <six/sicd/ComplexXMLParser041.h>
#include <six/sicd/ComplexXMLParser050.h>
#include <six/sicd/ComplexXMLParser100.h>
#include <six/sicd/ComplexXMLParser101.h>

namespace six
{
namespace sicd
{
    const six::DataType ComplexXMLControl::dataType = six::DataType::COMPLEX;

ComplexXMLControl::ComplexXMLControl(logging::Logger* log, bool ownLog) :
    XMLControl(log, ownLog)
{
}

Data* ComplexXMLControl::fromXMLImpl(const xml::lite::Document* doc)
{
    assert(doc != nullptr);
    return fromXMLImpl(*doc).release();
}
std::unique_ptr<Data> ComplexXMLControl::fromXMLImpl(const xml::lite::Document& doc) const
{
    return getParser(getVersionFromURI(&doc))->fromXML(doc);
}

xml::lite::Document* ComplexXMLControl::toXMLImpl(const Data* data)
{
    assert(data != nullptr);
    return toXMLImpl(*data).release();
}
std::unique_ptr<xml::lite::Document> ComplexXMLControl::toXMLImpl(const Data& data) const
{
    if (data.getDataType() != DataType::COMPLEX)
    {
        throw except::Exception(Ctxt("Data must be SICD"));
    }

    auto parser = getParser(data.getVersion());
    return parser->toXML(dynamic_cast<const ComplexData&>(data));
}

std::unique_ptr<ComplexXMLParser>
ComplexXMLControl::getParser(const std::string& strVersion) const
{
    std::unique_ptr<ComplexXMLParser> parser;

    std::vector<std::string> versionParts;
    splitVersion(strVersion, versionParts);

    const std::string& majorVersion(versionParts.at(0));
    const std::string& minorVersion(versionParts.at(1));
    std::string patchVersion;

    if (majorVersion == "1" && minorVersion == "5")
    {
        // Starting with version 1.5, all versions have only two components
        if (versionParts.size() > 2)
        {
            throw except::Exception(
                Ctxt("Unsupported SICD Version: " + strVersion));
        }
        // Leave patchVersion as an empty string
    }
    else
    {
        if (versionParts.size() != 3)
        {
            // All older versions require a third component
            throw except::Exception(
                Ctxt("Unsupported SICD Version: " + strVersion));
        }
        patchVersion = versionParts.at(2);
    }


    // six.sicd only currently supports --
    //   SICD 0.4.0
    //   SICD 0.4.1
    //   SICD 0.5.0
    //   SICD 1.0.0
    //   SICD 1.0.1
    //   SICD 1.1.0
    //   SICD 1.2.0
    //   SICD 1.2.1
    //   SICD 1.3.0
    //   SICD 1.4.0
    //   SICD 1.5
    if (majorVersion == "0")
    {
        if (minorVersion == "4")
        {
            if (patchVersion == "0")
            {
                parser.reset(new ComplexXMLParser040(strVersion, mLog));
            }
            else if (patchVersion == "1")
            {
                parser.reset(new ComplexXMLParser041(strVersion, mLog));
            }
        }
        else if (minorVersion == "5" && patchVersion == "0")
        {
            parser.reset(new ComplexXMLParser050(strVersion, mLog));
        }
    }
    else if (majorVersion == "1")
    {
        if (minorVersion == "0")
        {
            if (patchVersion == "0")
            {
                parser.reset(new ComplexXMLParser100(strVersion, mLog));
            }
            else if (patchVersion == "1")
            {
                parser.reset(new ComplexXMLParser101(strVersion, mLog));
            }
        }
        else if (minorVersion == "1" && patchVersion == "0")
        {
            // The only difference between SICD 1.0.1 and 1.1.0 is that in
            // 1.1 there was a schema change that allows MatchCollection to
            // be optional.  We rely on the schema to do this check - the
            // parser itself doesn't - so we can simply reuse the 1.0.1 parser.
            parser.reset(new ComplexXMLParser101(strVersion, mLog));
        }
        else if (minorVersion == "2" && patchVersion == "0")
        {
            // From a SIX standpoint, 1.2.0 is identical to 1.1.0. The only
            // difference between 1.2 and 1.1 is some rules with how FTITLE
            // can be populated, so we can again reuse the 1.0.1 parser.
            parser.reset(new ComplexXMLParser101(strVersion, mLog));
        }
        else if (minorVersion == "2" && patchVersion == "1")
        {
            // The only change is in the DualPolarization enum, which is handled in the schema
            parser.reset(new ComplexXMLParser101(strVersion, mLog));
        }
        else if (minorVersion == "3" && patchVersion == "0")
        {
            // polarization and UnmodeledError
            parser.reset(new ComplexXMLParser101(strVersion, mLog));
        }
        else if (minorVersion == "4" && patchVersion == "0")
        {
            // ISM sentinel, bistatic support (SCPCOA, ErrorStatistics, etc.)
            parser.reset(new ComplexXMLParser101(strVersion, mLog));
        }
        else if (minorVersion == "5")
        {
            // reduced GeoInfo restrictions, polygons in Area.Plane
            parser.reset(new ComplexXMLParser101(strVersion, mLog));
        }
    }

    // Validation check that we found a suitable Parser
    if (parser.get() == nullptr)
    {
        throw except::Exception(
            Ctxt("Unsupported SICD Version: " + strVersion));
    }

    return parser;
}
}
}
