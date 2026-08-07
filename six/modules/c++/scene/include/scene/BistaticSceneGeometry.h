/* =========================================================================
 * This file is part of scene-c++
 * =========================================================================
 *
 * (C) Copyright 2026 The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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
#pragma once
#ifndef __SCENE_BISTATIC_SCENE_GEOMETRY_H__
#define __SCENE_BISTATIC_SCENE_GEOMETRY_H__

#include <scene/sys_Conf.h>
#include <scene/Types.h>
#include <math/poly/OneD.h>

namespace scene
{
class SIX_SCENE_API BistaticSceneGeometry
{
typedef math::poly::OneD<Vector3> PolyXYZ;

public:
    /*!
     *  Establishes the bistatic scene parameters from the transmit and receive
     *  APC polynomials and center-of-aperture reference time.
     */
    BistaticSceneGeometry(const PolyXYZ& txApc,
                          const PolyXYZ& rxApc,
                          const Vector3& refPos,
                          double refTime);

    /*!
     *  Establishes the bistatic scene parameters from the transmit and receive
     *  APC positions and velocities for the center of aperture.  Some
     *  calculated parameters are not available when constructed this way.
     */
    BistaticSceneGeometry(const Vector3& txPosCOA,
                          const Vector3& txVelCOA,
                          const Vector3& rxPosCOA,
                          const Vector3& rxVelCOA,
                          const Vector3& refPos);

    BistaticSceneGeometry(const BistaticSceneGeometry&) = default;
    BistaticSceneGeometry& operator=(const BistaticSceneGeometry&) = delete;
    BistaticSceneGeometry& operator=(BistaticSceneGeometry&&) = delete;

    enum Platform
    {
        TRANSMIT, RECEIVE
    };

    /*!
     * Return the transmit or receive time for the center of aperture.
     */
    double getTime(Platform platform) const
    {
        if (!mInitFromPolynomials)
        {
            throw except::Exception("Only available if initialized from polynomials");
        }
        switch (platform)
        {
            case TRANSMIT: return mTxTCOA;
            case RECEIVE:  return mRxTCOA;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    /*!
     * Return the aperture phase center position in ECEF for the transmit or
     * receive platform at the transmit or receive time for the center of
     * aperture.
     */
    Vector3 getPosition(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxPosCOA;
            case RECEIVE:  return mRxPosCOA;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    /*!
     * Return the aperture phase center velocity for the transmit or receive
     * platform at the transmit or receive time for the center of aperture.
     */
    Vector3 getVelocity(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxVelCOA;
            case RECEIVE:  return mRxVelCOA;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    /*!
     * Return the aperture phase center acceleration for the transmit or receive
     * platform at the transmit or receive time for the center of aperture.
     */
    Vector3 getAcceleration(Platform platform) const
    {
        if (!mInitFromPolynomials)
        {
            throw except::Exception("Only available if initialized from polynomials");
        }
        switch (platform)
        {
            case TRANSMIT: return mTxAccCOA;
            case RECEIVE:  return mRxAccCOA;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    SideOfTrack getSideOfTrack(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxSideOfTrack;
            case RECEIVE:  return mRxSideOfTrack;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getSlantRange(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxSlantRange;
            case RECEIVE:  return mRxSlantRange;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getGroundRange(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxGroundRange;
            case RECEIVE:  return mRxGroundRange;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getDopplerConeAngle(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxDCA * math::Constants::RADIANS_TO_DEGREES;
            case RECEIVE:  return mRxDCA * math::Constants::RADIANS_TO_DEGREES;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getGrazeAngle(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return mTxGrazeAng * math::Constants::RADIANS_TO_DEGREES;
            case RECEIVE:  return mRxGrazeAng * math::Constants::RADIANS_TO_DEGREES;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getIncidenceAngle(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT: return 90. - mTxGrazeAng * math::Constants::RADIANS_TO_DEGREES;
            case RECEIVE:  return 90. - mRxGrazeAng * math::Constants::RADIANS_TO_DEGREES;
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getAzimuthAngle(Platform platform) const
    {
        switch (platform)
        {
            case TRANSMIT:
                return Utilities::remapZeroTo360(mTxAzimAng * math::Constants::RADIANS_TO_DEGREES);
            case RECEIVE:
                return Utilities::remapZeroTo360(mRxAzimAng * math::Constants::RADIANS_TO_DEGREES);
        }
        throw except::InvalidArgumentException("Invalid platform type");
    }

    double getBistaticAngle() const
    {
        return mBAngCOA * math::Constants::RADIANS_TO_DEGREES;
    }

    double getBistaticAngleRate() const
    {
        return mBAngDotCOA * math::Constants::RADIANS_TO_DEGREES;
    }

private:
    void initialize();

protected:

    //! Constructed from positions or from polynomials
    const bool mInitFromPolynomials;

    //! Approximate transmit time
    double mTxTCOA;

    //! Transmit APC position at COA time
    Vector3 mTxPosCOA;

    //! Transmit APC velocity at COA time
    Vector3 mTxVelCOA;

    //! Transmit APC acceleration at COA time
    Vector3 mTxAccCOA;

    //! Side of track used by the transmit platform
    SideOfTrack mTxSideOfTrack;

    //! Slant range from the transmit APC to the SCP
    double mTxSlantRange;

    //! Ground range from the transmit APC to the SCP
    double mTxGroundRange;

    //! Doppler Cone Angle to the SCP
    double mTxDCA;

    //! Grazing angle from the transmit APC to the SCP LOS relative to the SCP ETP
    double mTxGrazeAng;

    /*!
     * Angle from north for the line from SCP to the transmit APC projected onto
     * the SCP ETP
     */
    double mTxAzimAng;

    //! Approximate receive time
    double mRxTCOA;

    //! Receive APC position at COA time
    Vector3 mRxPosCOA;

    //! Receive APC velocity at COA time
    Vector3 mRxVelCOA;

    //! Receive APC acceleration at COA time
    Vector3 mRxAccCOA;

    //! Side of track used by the receive platform
    SideOfTrack mRxSideOfTrack;

    //! Slant range from the receive APC to the SCP
    double mRxSlantRange;

    //! Ground range from the receive APC to the SCP
    double mRxGroundRange;

    //! Doppler Cone Angle to the SCP
    double mRxDCA;

    //! Grazing angle from the receive APC to the SCP LOS relative to the SCP ETP
    double mRxGrazeAng;

    /*!
     * Angle from north for the line from SCP to the receive APC projected onto
     * the SCP ETP
     */
    double mRxAzimAng;

    //! Bistatic angle (deg)
    double mBAngCOA;

    //! Bistatic angle rate (deg/sec)
    double mBAngDotCOA;

    //! ORP Position vector
    const Vector3 mPo;
};
}

#endif
