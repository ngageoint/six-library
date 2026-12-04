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

#include <math.h>

#include <math/Utilities.h>
#include <math/Constants.h>
#include <scene/Utilities.h>
#include <scene/ECEFToLLATransform.h>
#include <scene/BistaticSceneGeometry.h>

namespace
{

inline
scene::Vector3 normalizedCross(const scene::Vector3& lhs,
                               const scene::Vector3& rhs)
{
    scene::Vector3 crossVec(math::linear::cross(lhs, rhs));
    crossVec.normalize();
    return crossVec;
}
}

namespace scene
{
BistaticSceneGeometry::BistaticSceneGeometry(const PolyXYZ& txApc,
                                             const PolyXYZ& rxApc,
                                             const Vector3& refPos,
                                             double refTime) :
    mInitFromPolynomials(true),
    mPo(refPos)
{
    const double c = math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC;

    mTxTCOA = refTime - (1 / c) * (txApc(refTime) - mPo).norm();
    mRxTCOA = refTime + (1 / c) * (rxApc(refTime) - mPo).norm();

    mTxPosCOA = txApc(mTxTCOA);
    mRxPosCOA = rxApc(mRxTCOA);

    mTxVelCOA = txApc.derivative()(mTxTCOA);
    mRxVelCOA = rxApc.derivative()(mRxTCOA);

    mTxAccCOA = txApc.derivative().derivative()(mTxTCOA);
    mRxAccCOA = rxApc.derivative().derivative()(mRxTCOA);

    initialize();
}

BistaticSceneGeometry::BistaticSceneGeometry(const Vector3& txPosCOA,
                                             const Vector3& txVelCOA,
                                             const Vector3& rxPosCOA,
                                             const Vector3& rxVelCOA,
                                             const Vector3& refPos) :
    mInitFromPolynomials(false),
    mTxTCOA(0.),
    mTxPosCOA(txPosCOA),
    mTxVelCOA(txVelCOA),
    mTxAccCOA(0.),
    mRxTCOA(0.),
    mRxPosCOA(rxPosCOA),
    mRxVelCOA(rxVelCOA),
    mRxAccCOA(0.),
    mPo(refPos)
{
    initialize();
}

void BistaticSceneGeometry::initialize()
{
    // SICD 1.5, Volume 1, Section 4.9.2

    // Bistatic calculations
    const Vector3 txCOA = mTxPosCOA - mPo;
    Vector3 uTxCOA = txCOA;
    uTxCOA.normalize();

    const Vector3 rxCOA = mRxPosCOA - mPo;
    Vector3 uRxCOA = rxCOA;
    uRxCOA.normalize();

    double RdotTxSCP = uTxCOA.dot(mTxVelCOA);
    Vector3 uTxDotCOA = (mTxVelCOA - RdotTxSCP * uTxCOA) / txCOA.norm();

    double RdotRxSCP = uRxCOA.dot(mRxVelCOA);
    Vector3 uRxDotCOA = (mRxVelCOA - RdotRxSCP * uRxCOA) / rxCOA.norm();

    Vector3 bPCOA = (uTxCOA + uRxCOA) / 2.;
    Vector3 bPdotCOA = (uTxDotCOA + uRxDotCOA) / 2.;

    mBAngCOA = 2 * acos(bPCOA.norm());

    mBAngDotCOA = 0.;
    if (0. < bPCOA.norm() && bPCOA.norm() < 1.)
        mBAngDotCOA = -(4. / sin(mBAngCOA)) * (bPCOA.dot(bPdotCOA));

    // Transform mRefPosition to LLA; compute 'up'
    const LatLonAlt lla = Utilities::ecefToLatLon(mPo);

    double sinLat, cosLat;
    math::SinCos(lla.getLatRadians(), sinLat, cosLat);
    double sinLon, cosLon;
    math::SinCos(lla.getLonRadians(), sinLon, cosLon);

    // mZg is also up
    Vector3 Zg;
    Zg[0] = cosLat * cosLon;
    Zg[1] = cosLat * sinLon;
    Zg[2] = sinLat;

    Vector3 North;
    North[0] = -sinLat * cosLon;
    North[1] = -sinLat * sinLon;
    North[2] = cosLat;

    Vector3 East = math::linear::cross(North, Zg);

    // Transmit calculations
    Vector3 txXg = (txCOA - txCOA.dot(Zg) * Zg) - mPo;
    txXg.normalize();

    double temp = math::linear::cross(mTxPosCOA, mTxVelCOA).dot(mTxPosCOA);
    mTxSideOfTrack = (temp < 0) ? SideOfTrack::TRACK_LEFT : SideOfTrack::TRACK_RIGHT;
    mTxSlantRange = txCOA.norm();
    mTxGroundRange = mPo.norm() * acos(mTxPosCOA.normDot(mPo));
    mTxDCA = acos(-1. / mTxVelCOA.norm() * RdotTxSCP);

    double txGpzCOA = txCOA.dot(Zg);
    mTxGrazeAng = asin(1 / txCOA.norm() * txGpzCOA);
    mTxAzimAng = atan2(East.dot(txXg), North.dot(txXg));

    // Receive calculations
    Vector3 rxXg = (rxCOA - rxCOA.dot(Zg) * Zg) - mPo;
    rxXg.normalize();

    temp = math::linear::cross(mRxPosCOA, mRxVelCOA).dot(mRxPosCOA);
    mRxSideOfTrack = (temp < 0) ? SideOfTrack::TRACK_LEFT : SideOfTrack::TRACK_RIGHT;
    mRxSlantRange = rxCOA.norm();
    mRxGroundRange = mPo.norm() * acos(mRxPosCOA.normDot(mPo));
    mRxDCA = acos(-1. / mRxVelCOA.norm() * RdotRxSCP);

    double rxGpzCOA = rxCOA.dot(Zg);
    mRxGrazeAng = asin(1 / rxCOA.norm() * rxGpzCOA);
    mRxAzimAng = atan2(East.dot(rxXg), North.dot(rxXg));
}
}

