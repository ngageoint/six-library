/* =========================================================================
 * This file is part of scene-c++
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
 *
 * scene-c++ is free software; you can redistribute it and/or modify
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
#include <scene/Utilities.h>

#include <string>

#include <scene/sys_Conf.h>
#include <except/Exception.h>
#include <str/Convert.h>
#include <math/Utilities.h>

#include <scene/LLAToECEFTransform.h>
#include <scene/ECEFToLLATransform.h>
#include <scene/GridECEFTransform.h>

namespace scene
{
Vector3 Utilities::latLonToECEF(LatLonAlt latLon)
{
    scene::LLAToECEFTransform toECEF;
    return toECEF.transform(latLon);
}

Vector3 Utilities::latLonToECEF(LatLon latLon)
{
    const scene::LatLonAlt lla(latLon.getLat(), latLon.getLon());
    return latLonToECEF(lla);
}

LatLonAlt Utilities::ecefToLatLon(Vector3 vec)
{
    scene::ECEFToLLATransform toLLA;
    return toLLA.transform(vec);
}

LatLonAlt Utilities::ecefToLatLon(const GeographicGridECEFTransform& gridTransform, size_t row, size_t col)
{
    return ecefToLatLon(
        gridTransform.rowColToECEF(static_cast<double>(row), static_cast<double>(col)));
}

Vector3 Utilities::computeETPNormal(const LatLon& latLon)
{
    const double latRad = latLon.getLatRadians();
    const double lonRad = latLon.getLonRadians();

    double sinLat, cosLat;
    math::SinCos(latRad, sinLat, cosLat);
    double sinLon, cosLon;
    math::SinCos(lonRad, sinLon, cosLon);

    return Vector3{{
        cosLat * cosLon,
        cosLat * sinLon,
        sinLat
    }};
}

Vector3 Utilities::computeETPNormal(const Vector3& vec)
{
    const LatLonAlt lla = Utilities::ecefToLatLon(vec);
    const double latRad = lla.getLatRadians();
    const double lonRad = lla.getLonRadians();

    double sinLat, cosLat;
    math::SinCos(latRad, sinLat, cosLat);
    double sinLon, cosLon;
    math::SinCos(lonRad, sinLon, cosLon);

    return Vector3{{
        cosLat * cosLon,
        cosLat * sinLon,
        sinLat
    }};
}

double Utilities::remapZeroTo360(double degree)
{
    double delta = degree;
    while (delta < 0.)
    {
        delta += 360.;
        if (degree == delta)
        {
            throw except::Exception(Ctxt(
                "Value [" + std::to_string(degree) +
                "] is too small to remap into the [0:360] range"));
        }
    }
    while (delta > 360.)
    {
        delta -= 360.;
        if (degree == delta)
        {
            throw except::Exception(Ctxt(
                "Value [" + std::to_string(degree) +
                "] is too large to remap into the [0:360] range"));
        }
    }
    return delta;
}
}
