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

#pragma once
#ifndef __SIX_GEO_INFO_H__
#define __SIX_GEO_INFO_H__

#include <string>
#include <vector>

#include <six/Types.h>
#include <six/ParameterCollection.h>
#include <six/Exports.h>
#include <mem/ScopedCopyablePtr.h>

namespace six
{
/*!
 *  \struct GeoInfo
 *  \brief (Optional) SICD/SIDD GeoInfo parameters
 *
 *  Parameters describing geographic features.
 *  Note: the GeoInfo block may be used as a block within itself
 *
 *  Compiler-generated copy constructor and assignment operator are sufficient
 */
struct SIX_SIX_API GeoInfo
{
    GeoInfo() = default;

    /*!  Destructor (this may be required by some old compilers that otherwise
     *   can't handle a ScopedCopyablePtr of the same object being a member
     *   variable)
     */
    ~GeoInfo() = default;

    //!  Name of a geographic feature
    std::string name;

    //! (Optional) sub-nodes
    std::vector<mem::ScopedCopyablePtr<GeoInfo> > geoInfos;

    //! (Optional) description of geographic feature
    ParameterCollection desc;

    //!  Used to specific a single point in Lat and Lon
    std::vector<LatLon> point;

    //!  Used to specify a “linear” feature with connected line segments
    std::vector<std::vector<LatLon>> line;

    //!  Used to specify an area with a polygon
    std::vector<std::vector<LatLon>> polygon;

    bool operator==(const GeoInfo& rhs) const
    {
        return (name == rhs.name && geoInfos == rhs.geoInfos &&
            desc == rhs.desc && point == rhs.point &&
            line == rhs.line && polygon == rhs.polygon);
    }
    bool operator!=(const GeoInfo& rhs) const
    {
        return !(*this == rhs);
    }
};

//! Ostream operator
SIX_SIX_API std::ostream& operator<< (std::ostream& os, const GeoInfo& g);
}

#endif
