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

#include <six/sicd/ComplexXMLParser100.h>


namespace
{
typedef xml::lite::Element* XMLElem;
}

using namespace six::sicd;

ComplexXMLParser100::ComplexXMLParser100(const std::string& strVersion,
                                         logging::Logger* log,
                                         bool ownLog) :
    ComplexXMLParser10x(strVersion, log, ownLog)
{
}

XMLElem ComplexXMLParser100::convertGeoInfoToXML(
    const six::GeoInfo *geoInfo,
    XMLElem parent) const
{
    //! 1.0.0 has ordering (1. Desc, 2. GeoInfo, 3. choice)
    XMLElem geoInfoXML = newElement("GeoInfo", parent);
    if (!geoInfo->name.empty())
        setAttribute(geoInfoXML, "name", geoInfo->name);

    common().addParameters("Desc", geoInfo->desc, geoInfoXML);

    for (size_t ii = 0; ii < geoInfo->geoInfos.size(); ++ii)
    {
        convertGeoInfoToXML(geoInfo->geoInfos[ii].get(), geoInfoXML);
    }

    for (const auto& point : geoInfo->point)
    {
        common().createLatLon("Point", point, geoInfoXML);
    }

    for (const auto& line : geoInfo->line)
    {
        XMLElem lineXML = newElement("Line", geoInfoXML);

        setAttribute(lineXML, "size", line.size());

        for (size_t jj = 0; jj < line.size(); ++jj)
        {
            XMLElem v = common().createLatLon("Endpoint", line[jj], lineXML);
            setAttribute(v, "index", jj + 1);
        }
    }

    for (const auto& polygon : geoInfo->polygon)
    {
        XMLElem polygonXML = newElement("Polygon", geoInfoXML);

        setAttribute(polygonXML, "size", polygon.size());

        for (size_t jj = 0; jj < polygon.size(); ++jj)
        {
            XMLElem v = common().createLatLon("Vertex", polygon[jj], polygonXML);
            setAttribute(v, "index", jj + 1);
        }
    }

    return geoInfoXML;
}



