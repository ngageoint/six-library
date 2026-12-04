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
#pragma once
#ifndef __SIX_SCPCOA_H__
#define __SIX_SCPCOA_H__

#include <std/optional>

#include <logging/Logger.h>
#include "six/Init.h"
#include "six/Types.h"
#include "six/Parameter.h"
#include "scene/SceneGeometry.h"

#include "six/sicd/Exports.h"

namespace six
{
namespace sicd
{
// Need the same structure for Tx and Rcv platforms
// SICD 1.5 Vol. 1 Design and Implementation Description pg. 49.
struct SIX_SICD_API BistaticPlatformType
{
    //! Tx/Rcv time t_COA_SCP
    double time;

    //! Tx/Rcv APC position at t_COA_SCP in ECEF
    Vector3 pos;

    //! Tx/Rcv APC velocity at t_COA_SCP in ECEF
    Vector3 vel;

    //! Tx/Rcv APC acceleration at t_COA_SCP in ECEF
    Vector3 acc;

    //! Side of Track for the Tx/Rcv platform
    SideOfTrackType sideOfTrack;

    //! Slant range from the Tx/Rcv APC to the SCP
    double slantRange;

    //! Ground range from the Tx/Rcv APC to the SCP
    double groundRange;

    //! Doppler Cone Angle to SCP
    double dopplerConeAngle;

    //! Grazing angle for the Tx/Rcv APC to the SCP LOS relative to the SCP ETP
    double grazeAngle;

    //! Incidence angle for Tx/Rcv APC to SCP LOS and SCP ETP
    double incidenceAngle;

    //! Angle from north for the line from SCP to Tx/Rcv APC projected onto
    //! the SCP ETP. Measured clockwise in the ETP.
    double azimAng;

    bool operator==(const BistaticPlatformType& rhs) const {
            return (time == rhs.time &&
                    pos == rhs.pos &&
                    vel == rhs.vel &&
                    acc == rhs.acc &&
                    sideOfTrack == rhs.sideOfTrack &&
                    slantRange == rhs.slantRange &&
                    groundRange == rhs.groundRange &&
                    dopplerConeAngle == rhs.dopplerConeAngle &&
                    grazeAngle == rhs.grazeAngle &&
                    incidenceAngle == rhs.incidenceAngle &&
                    azimAng == rhs.azimAng);
        }
};

struct SIX_SICD_API BistaticSCPCOA
{
    //! Bistatic angle computed from SCP COA geometry
    double bistaticAng;

    //! Instantaneous rate of change of bistatic angle
    double bistaticAngRate;

    //! Parameters the describe the Transmit platform geometry relative to SCP
    //! at time t_COA_SCP
    BistaticPlatformType txPlatform;

    //! Parameters the describe the Receive platform geometry relative to SCP
    //! at time t_COA_SCP
    BistaticPlatformType rcvPlatform;

    bool operator==(const BistaticSCPCOA& rhs) const {
        return (bistaticAng == rhs.bistaticAng &&
                bistaticAngRate == rhs.bistaticAngRate &&
                txPlatform == rhs.txPlatform &&
                rcvPlatform == rhs.rcvPlatform);
    }
};

class GeoData;
struct Grid;
struct Position;
/*!
 *  \struct SCPCOA
 *  \brief SICD SCPCOA parameter
 *
 *  Required parameters describing the COA for the scene center point
 */
struct SIX_SICD_API SCPCOA
{

    /*!
     *  Constructor.  All fields are set as undefined, and all fields
     *  are required, and so, must be filled in.
     */
    SCPCOA();

    //! Center of aperture time for the SCP at t_COA_SCP(collectionStart)
    double scpTime;

    //! ARP position at t_COA_SCP in ECEF
    Vector3 arpPos;

    //! ARP velocity at t_COA_SCP in ECEF
    Vector3 arpVel;

    //! ARP acceleration at t_COA_SCP in ECEF
    Vector3 arpAcc;

    //!  Look direction
    SideOfTrackType sideOfTrack;

    //!  Magnitude of the range vector
    double slantRange;

    //! Magnitude of the range vector projected into the ground, with ARP
    //! at nadir
    double groundRange;

    //! The doppler cone angle to SCP at t_COA_SCP
    double dopplerConeAngle;

    //! Grazing angle between the line of sight and ETP
    double grazeAngle;

    //! Incidence angle between SCP LOS and ETP normal
    double incidenceAngle;

    //!  angle between cross range in ETP and cross range in slant plane
    double twistAngle;

    //!  Slope angle from ETP to slant plane at t_COA_SCP
    double slopeAngle;

    //! Angle from north to the line from the SCP to
    //  the ARP Nadir at COA. Measured clockwise
    //  in the ETP.
    //  Added in 1.0.0
    double azimAngle;

    //! Angle from north to the layover direction in
    //  the ETP at COA. Measured clockwise in the
    //  ETP.
    //  Added in 1.0.0
    double layoverAngle;

    std::optional<BistaticSCPCOA> bistatic;

    //! Equality operator
    bool operator==(const SCPCOA& rhs) const;
    bool operator!=(const SCPCOA& rhs) const
    {
        return !(*this == rhs);
    }

    void fillDerivedFields(const GeoData& geoData,
            const Grid& grid,
            const Position& position);

    bool validate(const GeoData& geoData,
            const Grid& grid,
            const Position& position,
            logging::Logger& log);

    Vector3 uLOS(const Vector3& scp) const;
    int look(const Vector3& scp) const;
    Vector3 left() const;
    Vector3 slantPlaneNormal(const Vector3& scp) const;

private:
    double derivedSCPTime(const Grid& grid) const;
    std::vector<Vector3> derivedArpVectors(const Position& position) const;
    double derivedSlantRange(const Vector3& scp) const;
    double derivedGroundRange(const Vector3& scp) const;
    double derivedTwistAngle(const scene::SceneGeometry& geometry) const;
    bool compareFields(double given, double expected,
            const std::string& name, logging::Logger& log) const;
    bool compareFields(Vector3 given, Vector3 expected,
            const std::string& name, logging::Logger& log) const;


    static const char SCPCOA_INCONSISTENT_STR[];
    static const double SCPCOA_TOL;
};

}
}
#endif

