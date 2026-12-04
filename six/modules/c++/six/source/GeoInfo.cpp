/* =========================================================================
 * This file is part of six-c++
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

#include <six/GeoInfo.h>

namespace six
{
std::ostream& operator<< (std::ostream& os, const GeoInfo& g)
{
    os << "GeoInfo:: \n"
        << "  Name             : " << g.name << "\n";
    for (const auto& desc : g.desc)
    {
        os << "  Description      : " << desc.getName() << ": " << desc << "\n";
    }

    for (const auto& point : g.point)
    {
        os << "  Point            : " << point.getLat() << ", " << point.getLon() << "\n";
    }

    for (const auto& line : g.line)
    {
        os << "  Line             : " << "\n";
        for (const auto& endpoint : line)
        {
            os << "  Endpoint         : " << endpoint.getLat() << ", " << endpoint.getLon() << "\n";
        }
    }

    for (const auto& polygon : g.polygon)
    {
        os << "  Polygon          : " << "\n";
        for (const auto& vertex : polygon)
        {
            os << "  Vertex           : " << vertex.getLat() << ", " << vertex.getLon() << "\n";
        }
    }

    for (size_t ii = 0; ii < g.geoInfos.size(); ++ii)
    {
        os << *g.geoInfos[ii] << "\n";
    }
    return os;
}
}
