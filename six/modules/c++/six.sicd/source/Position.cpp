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
#include "six/sicd/Position.h"
#include "six/sicd/SCPCOA.h"
#include <math/Utilities.h>

namespace six
{
namespace sicd
{
PolyXYZ RcvAPC::getCentroidPoly() const
{
    // Per SICD Volume 1, Section 4.6.3, centroid poly "is the average of the
    // APC positions of the receive apertures used to collect the PHD that was
    // used to form the image."

    size_t order = 0;
    for (auto poly : rcvAPCPolys)
    {
        order = std::max(order, poly.order());
    }

    PolyXYZ centroid(order);
    for (auto poly : rcvAPCPolys)
    {
        for (size_t power = 0; power < poly.size(); power++)
        {
            centroid[power] += poly[power] / rcvAPCPolys.size();
        }
    }

    return centroid;
}

Position::Position() :
    arpPoly(Init::undefined<PolyXYZ>()),
    grpPoly(Init::undefined<PolyXYZ>()), // SICD 1.5 Vol 1. pg 33
    txAPCPoly(Init::undefined<PolyXYZ>()),
    rcvAPC(nullptr)
{
}

void Position::fillDerivedFields(const SCPCOA& scpcoa)
{
    if (!Init::isUndefined(scpcoa.arpPos) &&
        !Init::isUndefined(scpcoa.arpVel) &&
        !Init::isUndefined(scpcoa.scpTime) &&
        (Init::isUndefined(arpPoly)))
    {
        const Vector3 tempArpAcc = Init::isUndefined(scpcoa.arpAcc) ?
            Vector3(0.0) : scpcoa.arpAcc;

        std::vector<Vector3> coefs;
        coefs.resize(3);

        //constant
        coefs[0] = scpcoa.arpPos -
            scpcoa.arpVel * scpcoa.scpTime +
            (tempArpAcc / 2) * math::square(scpcoa.scpTime);

        //linear
        coefs[1] = scpcoa.arpVel -
            tempArpAcc * scpcoa.scpTime;

        //quadratic
        coefs[2] = tempArpAcc / 2;

        arpPoly = PolyXYZ(coefs);
    }
}

bool Position::validate(logging::Logger& log) const
{
    // 2.6
    if (arpPoly.order() < 2)
    {
        log.error("Position.arpPoly should have at least position"
                " and velocity terms.");
        return false;
    }

    // Add checks for bistatic fields if they are utilized
    if (!Init::isUndefined(txAPCPoly) && txAPCPoly.order() < 2)
    {
        log.error("Position.txAPCPoly should have at least position and velocity terms.");
        return false;
    }

    // Safely check through the pointer wrapper and inner vector name
    if (rcvAPC && !rcvAPC->rcvAPCPolys.empty() && rcvAPC->rcvAPCPolys[0].order() < 2)
    {
        log.error("Position.rcvAPC->rcvAPCPolys[0] should have at least position and velocity terms.");
        return false;
    }

    return true;
}
}
}
