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
#include "scene/ProjectionModel.h"

#include <assert.h>
#include <limits>
#include <string>

#include <math/Utilities.h>
#include "scene/ECEFToLLATransform.h"
#include "scene/Utilities.h"
#include <iomanip>

#undef min
#undef max

namespace
{
constexpr double DELTA_GP_MAX = 0.0000001;

// TODO: Should this be a static method instead?
scene::Vector3 computeUnitVector(const scene::LatLonAlt& latLon)
{
    const double latRad = latLon.getLatRadians();
    const double lonRad = latLon.getLonRadians();

    double sinLat, cosLat;
    math::SinCos(latRad, sinLat, cosLat);
    double sinLon, cosLon;
    math::SinCos(lonRad, sinLon, cosLon);

    scene::Vector3 unitVector;
    unitVector[0] = cosLat * cosLon;
    unitVector[1] = cosLat * sinLon;
    unitVector[2] = sinLat;

    return unitVector;
}

template<typename PolyType>
PolyType verboseDerivative(const PolyType& polynomial, const std::string& name)
{
    if (polynomial.empty())
    {
        throw except::Exception(Ctxt("Unable to take derivative of " + name +
                ". Polynomial is empty."));
    }
    return polynomial.derivative();
}
}

namespace scene
{
ProjectionModel::~ProjectionModel() = default;

namespace monostatic
{
ProjectionModel::
ProjectionModel(const Vector3& slantPlaneNormal,
                const Vector3& scp,
                const math::poly::OneD<Vector3>& arpPoly,
                const math::poly::TwoD<double>& timeCOAPoly,
                int lookDir,
                const Errors& errors) :
    mSlantPlaneNormal(slantPlaneNormal),
    mSCP(scp),
    mARPPoly(arpPoly),
    mARPVelPoly(verboseDerivative(arpPoly, "arpPoly")),
    mTimeCOAPoly(timeCOAPoly),
    mLookDir(lookDir),
    mAdjustableParams(AdjustableParams::MONOSTATIC),
    mErrors(errors)
{
    mSlantPlaneNormal.normalize();
}

ProjectionModel::~ProjectionModel() = default;

/*!
 *  Calculations for section 5.2 in SICD Image Projections:
 *  R/Rdot Contour Ground Plane Intersection
 *
 */
Vector3
ProjectionModel::contourToGroundPlane(double rCOA, double rDotCOA,
                                      const Vector3& arpCOA,
                                      const Vector3& velCOA,
                                      const Vector3& groundPlaneNormal,
                                      const Vector3& groundRefPoint) const
{
    // Compute the ARP distance from the plane (ARP Z)
    const Vector3 tmp(arpCOA - groundRefPoint);
    const double arpZ = tmp.dot(groundPlaneNormal);

    // Compute the ARP ground plane nadir
    const Vector3 arpGround(arpCOA - groundPlaneNormal * arpZ);

    // Compute the ground plane distance from the ARP nadir to
    // the circle of constant range.
    if (std::abs(arpZ) > std::abs(rCOA))
    {
        throw except::Exception(Ctxt(
                  "No solution: arpZ = " + std::to_string(arpZ) + ", rCOA = " +
                  std::to_string(rCOA)));
    }
    const double groundRange = sqrt(rCOA * rCOA - arpZ * arpZ);

    // Compute cos and sin of the grazing angle
    const double cosGraz( groundRange / rCOA );
    const double sinGraz( arpZ / rCOA );

    // Compute the velocity components normal to the ground
    // plane and parallel to the ground plane
    const double vz = velCOA.dot(groundPlaneNormal);

    const double vmag = velCOA.norm();

    if (std::abs(vz) >= std::abs(vmag))
    {
        throw except::Exception(Ctxt(
                  "No solution: vz = " + std::to_string(vz) + ", vmag = " +
                  std::to_string(vmag)));
    }
    const double vx = sqrt(vmag * vmag - vz * vz);

    // Orient the x direction in the ground plane such that
    // vx > 0.  Compute unit vectors unitX and unitY
    const Vector3 unitX = (velCOA - groundPlaneNormal * vz) / vx;
    const Vector3 unitY = cross(groundPlaneNormal, unitX);

    // Compute the cosine of the azimuth angle to the ground
    // plane point
    const double cosAzimuth =
        (-rDotCOA + vz * sinGraz) / (vx * cosGraz);
    if (cosAzimuth < -1.0 || cosAzimuth > 1.0)
    {
        throw except::Exception(Ctxt(
                  "No solution: cosAzimuth = " + std::to_string(cosAzimuth)));
    }

    const double sinAzimuth =
        mLookDir * sqrt(1.0 - cosAzimuth * cosAzimuth);

    return Vector3(arpGround + unitX * groundRange * cosAzimuth +
                          unitY * groundRange * sinAzimuth);
}


types::RowCol<double>
ProjectionModel::sceneToImage(const Vector3& scenePoint,
                              const AdjustableParams& delta,
                              double* oTimeCOA) const
{
    // For scenePoint, we will compute the spherical earth
    // unit ground plane normal (uGPN)
    const Vector3 groundRefPoint(scenePoint);
    Vector3 groundPlaneNormal(groundRefPoint);
    groundPlaneNormal.normalize();

    // Set initial ground plane position to the scenePoint
    Vector3 groundPlanePoint(scenePoint);

    for (size_t i = 0; i < MAX_ITER; ++i)
    {

        // We are projecting the ground plane point to the image
        // plane point.
        Vector3 diff(mSCP - groundPlanePoint);

        // Dist contains the projection difference
        double dist = diff.dot(mImagePlaneNormal) * mScaleFactor;

        const Vector3 imagePlanePoint =
            groundPlanePoint + mSlantPlaneNormal * dist;

        // Compute the imageCoordinates for the plane point
        types::RowCol<double> imageGridPoint =
            computeImageCoordinates(imagePlanePoint);

        // Find out if scene point is the same as the guessed output
        // of imageToScene
        diff = scenePoint - imageToScene(imageGridPoint,
                                         groundRefPoint,
                                         groundPlaneNormal,
                                         delta,
                                         oTimeCOA);

        dist = diff.norm();

        if (dist < DELTA_GP_MAX)
            return imageGridPoint;

        // Otherwise we are not so lucky, add to our point
        // the difference
        groundPlanePoint += diff;

    }

    throw except::Exception(Ctxt("Point failed to converge"));
}

Vector3
ProjectionModel::imageToScene(const types::RowCol<double>& imageGridPoint,
                              const Vector3& groundRefPoint,
                              const Vector3& groundPlaneNormal,
                              const AdjustableParams& delta,
                              double *oTimeCOA) const
{

    // Compute the timeCOA
    const double timeCOA = mTimeCOAPoly(imageGridPoint.row,
                                        imageGridPoint.col);

    if (oTimeCOA != nullptr)
    {
        *oTimeCOA = timeCOA;
    }

    // Compute ARP position
    Vector3 arpCOA = mARPPoly(timeCOA);

    // Compute ARP velocity
    Vector3 velCOA = mARPVelPoly(timeCOA);

    double r;
    double rDot;

    computeContour(arpCOA, velCOA, timeCOA,
                   imageGridPoint,
                   &r,
                   &rDot);

    // Adjustable parameters are applied after computing R/Rdot contours
    // Adjustable parameters do not affect Rdot
    imageToSceneAdjustment(delta, timeCOA, r, arpCOA, velCOA);

    return contourToGroundPlane(r, rDot,
                                arpCOA, velCOA,
                                groundPlaneNormal,
                                groundRefPoint);
}

Vector3 ProjectionModel::imageToScene(
        const types::RowCol<double>& imageGridPoint,
        double height,
        const AdjustableParams& delta,
        double heightThreshold,
        size_t maxNumIters) const
{
    // Sanity checks
    if (heightThreshold <= 0)
    {
        throw except::Exception(Ctxt("Height threshold must be positive"));
    }

    if (maxNumIters < 1)
    {
        throw except::Exception(Ctxt(
                "Max number of iterations must be positive"));
    }

    // 1. Compute the geodetic ground plane normal at the SCP
    //    Note that this is different than the value passed in to the other
    //    imageToScene() overloading which is the spherical earth GPN (see
    //    section 5.1 for details)
    const ECEFToLLATransform ecefToLatLon;
    const LatLonAlt scpLatLon = ecefToLatLon.transform(mSCP);
    Vector3 groundPlaneNormal = computeUnitVector(scpLatLon);

    Vector3 groundRefPoint =
            mSCP + (height - scpLatLon.getAlt()) * groundPlaneNormal;

    // Compute contour just once
    const double timeCOA = mTimeCOAPoly(imageGridPoint.row,
                                        imageGridPoint.col);
    Vector3 arpCOA = mARPPoly(timeCOA);
    Vector3 velCOA = mARPVelPoly(timeCOA);
    double r{}, rDot{};
    computeContour(arpCOA, velCOA, timeCOA, imageGridPoint, &r, &rDot);

    // Adjustable parameters are applied after computing R/Rdot contours
    // Adjustable parameters do not affect Rdot
    imageToSceneAdjustment(delta, timeCOA, r, arpCOA, velCOA);

    Vector3 gppECEF{};
    Vector3 uUP{};
    double deltaHeight(std::numeric_limits<double>::max());
    for (size_t iter = 0; iter < maxNumIters; ++iter)
    {
        // 2. Compute precise projection along the R/Rdot contour to ground
        //    plane
        gppECEF = contourToGroundPlane(r, rDot,
                                       arpCOA, velCOA,
                                       groundPlaneNormal,
                                       groundRefPoint);

        const LatLonAlt gppLatLon = ecefToLatLon.transform(gppECEF);

        // 3. Compute unit vector in increasing height direction at ground
        //    plane point position
        uUP = computeUnitVector(gppLatLon);

        deltaHeight = gppLatLon.getAlt() - height;

        // 4. Test to see if GPP is sufficiently close to the HAE surface
        //    If not, adjust the ground plane normal and ground ref point and
        //    try again
        // NOTE: The only way deltaHeight would be negative would be if we had
        //       a concave surface, but we know that we'll always have a
        //       convex surface (we're using the WGS-84 ellipsoid).  On the
        //       off-chance that we're slightly negative due to a numerical
        //       precision issue though, we should still quit... The
        //       alternative would be to take std::abs(deltaHeight), but if
        //       this is actually above the threshold, then we've got some
        //       major precision issue and iterating again may just make
        //       things worse.
        if (deltaHeight <= heightThreshold)
        {
            break;
        }

        groundPlaneNormal = uUP;
        groundRefPoint = gppECEF - deltaHeight * uUP;
    }

    // 5. Compute the unit slant plane normal vector that's tangent to the
    //    R/Rdot contour at the GPP.  This points away from the center of the
    //    earth and in a direction of increasing HAE at the GPP.
    Vector3 uSPN = math::linear::cross(velCOA * mLookDir, gppECEF - arpCOA);
    uSPN.normalize();

    // 6. Compute the straight line projection from the GPP along the slant
    //    plane normal to point SLP.  SLP is located very close to the precise
    //    R/Rdot contour intersection with the constant height surface.
    const Vector3 SF = uUP.dot(uSPN);
    Vector3 subTerm{};
    for (size_t ii = 0; ii < 3; ++ii)
    {
        subTerm[ii] = deltaHeight / SF[ii] * uSPN[ii];
    }

    const LatLonAlt SLP = ecefToLatLon.transform(gppECEF - subTerm);

    // 7. Assign surface point SPP position by adjusting its height to be on
    //    the HAE surface
    const LatLonAlt SPP(SLP.getLat(), SLP.getLon(), height);
    return scene::Utilities::latLonToECEF(SPP);
}

void ProjectionModel::imageToSceneAdjustment(const AdjustableParams& delta,
                                             double timeCOA,
                                             double& r,
                                             Vector3& arpCOA,
                                             Vector3& velCOA) const
{
    // Now Add adjustable parameters to ARP and ARP-Velocity
    // Adjustable parameters are in RIC, but ARP and ARP-Velocity are in ECEF
    // Therefore, we need to convert RIC to ECEF before proceeding
    const math::linear::MatrixMxN<3, 3> ricEcfToEcef =
            getRICtoECEFTransformMatrix(0.0, timeCOA);
    const Vector3 adjustedARP = mAdjustableParams.getARPVector(scene::AdjustableParams::MONO);
    const Vector3 deltaARP = delta.getARPVector(scene::AdjustableParams::MONO);
    const Vector3 adjustedVel = mAdjustableParams.getARPVelocityVector(scene::AdjustableParams::MONO);
    const Vector3 deltaVel = delta.getARPVelocityVector(scene::AdjustableParams::MONO);

    //Adjustable Parameters are assumed to be in RIC_ECF
    Vector3 arpAddition{};
    Vector3 velAddition{};
    switch (mErrors.mFrameType.mValue)
    {
    case FrameType::RIC_ECF:
        arpAddition =
                ricEcfToEcef * (deltaARP.matrix() + adjustedARP.matrix());
        velAddition =
                ricEcfToEcef * (deltaVel.matrix() + adjustedVel.matrix());
        break;
    case FrameType::RIC_ECI:
    {
        const math::linear::MatrixMxN<3, 3> ricEciToEcef =
                getRICtoECEFTransformMatrix(EARTH_ROTATION_RATE, timeCOA);
        arpAddition = ricEciToEcef * deltaARP.matrix() +
                ricEcfToEcef * adjustedARP.matrix();
        velAddition = ricEciToEcef * deltaVel.matrix() +
                ricEcfToEcef * adjustedVel.matrix();
    }
        break;
    case FrameType::ECF:
        arpAddition = deltaARP.matrix() + ricEcfToEcef * adjustedARP.matrix();
        velAddition = deltaVel.matrix() + ricEcfToEcef * adjustedVel.matrix();
        break;
    case FrameType::NOT_SET:
    default:
        throw except::Exception(Ctxt(
                "Reference Frame for error parameters undefined"));
    }

    arpCOA = arpCOA + arpAddition;
    velCOA = velCOA + velAddition;
    r = r + mAdjustableParams[AdjustableParams::MONO_RANGE_BIAS] +
            delta[AdjustableParams::MONO_RANGE_BIAS];
}

math::linear::MatrixMxN<3, 3> ProjectionModel::getRICtoECEFTransformMatrix(
        double earthInitialSpin,
        double timeCOA) const
{
    const Vector3 rARP = mARPPoly(timeCOA);
    const Vector3 vARP = mARPVelPoly(timeCOA);
    Vector3 omega = 0.0;
    omega[2] = earthInitialSpin;

    const Vector3 V = vARP + math::linear::cross(omega, rARP);
    Vector3 radial = rARP;
    radial.normalize();

    Vector3 crossTrack = math::linear::cross(rARP, V);
    crossTrack.normalize();

    const Vector3 inTrack = math::linear::cross(crossTrack, radial);

    math::linear::MatrixMxN<3, 3> ecefToRIC;
    ecefToRIC.col(0, radial.matrix());
    ecefToRIC.col(1, inTrack.matrix());
    ecefToRIC.col(2, crossTrack.matrix());

    return ecefToRIC;
}

math::linear::MatrixMxN<3, 3> ProjectionModel::getRICtoECEFTransformMatrix(
        double earthInitialSpin,
        const types::RowCol<double>& imageGridPoint) const
{
    return getRICtoECEFTransformMatrix(earthInitialSpin,
                                       mTimeCOAPoly(imageGridPoint.row,
                                                    imageGridPoint.col));
}

math::linear::MatrixMxN<2, 2> ProjectionModel::slantToImagePartials(
        const types::RowCol<double>& imageGridPoint,
        double delta) const
{
    // First, compute slant plane vectors
    const double timeCOA =
            mTimeCOAPoly(imageGridPoint.row, imageGridPoint.col);
    const Vector3 rARP = mARPPoly(timeCOA);
    const Vector3 vARP = mARPVelPoly(timeCOA);
    Vector3 slantRange = mSCP - rARP;
    slantRange.normalize();
    Vector3 slantNormal = math::linear::cross(vARP, slantRange) * mLookDir;
    slantNormal.normalize();
    Vector3 slantAzimuth = math::linear::cross(slantNormal, slantRange);
    slantAzimuth.normalize();

    // Second, map image grid point to the slant plane and compute finite differences
    const Vector3 refPoint = imageToScene(imageGridPoint, mSCP, slantNormal);
    const types::RowCol<double> rangePerturb =
            sceneToImage(refPoint + delta * slantRange);
    const types::RowCol<double> azimuthPerturb =
            sceneToImage(refPoint + delta * slantAzimuth);
    math::linear::MatrixMxN<2, 2> partials(0.0);
    partials[0][0] = (rangePerturb.row - imageGridPoint.row) / delta;
    partials[0][1] = (azimuthPerturb.row - imageGridPoint.row) / delta;
    partials[1][0] = (rangePerturb.col - imageGridPoint.col) / delta;
    partials[1][1] = (azimuthPerturb.col - imageGridPoint.col) / delta;
    return partials;
}

math::linear::MatrixMxN<3, 7> ProjectionModel::imageToSceneSensorPartials(
        const types::RowCol<double>& imageGridPoint,
        double height,
        const Vector3& scenePoint,
        double delta) const
{
    AdjustableParams deltaParams(getBlankParameters()); // Initialized to all 0's
    math::linear::MatrixMxN<3, 7> jacobian(0.0);

    for (size_t idx = 0; idx < 7; ++idx)
    {
        deltaParams.mParams[idx] = delta;
        Vector3 scenePointDelta =
                imageToScene(imageGridPoint, height, deltaParams);
        scenePointDelta = (scenePointDelta - scenePoint) * (1/delta);
        jacobian.col(idx, scenePointDelta.matrix());
        deltaParams.mParams[idx] = 0.0;
    }

    return jacobian;
}

math::linear::MatrixMxN<3, 7> ProjectionModel::imageToSceneSensorPartials(
        const types::RowCol<double>& imageGridPoint,
        double height,
        double delta) const
{
    const Vector3 scenePt = imageToScene(imageGridPoint, height);
    return imageToSceneSensorPartials(imageGridPoint, height, scenePt, delta);
}

math::linear::MatrixMxN<3, 2> ProjectionModel::imageToScenePartials(
        const types::RowCol<double>& imageGridPoint,
        double height,
        const Vector3& scenePoint,
        double delta) const
{
    types::RowCol<double> imageGridPointDelta(imageGridPoint.row + delta,
                                              imageGridPoint.col);
    Vector3 scenePointDelta = imageToScene(imageGridPointDelta, height);
    scenePointDelta = (scenePointDelta - scenePoint) * (1 / delta);
    math::linear::MatrixMxN<3, 2> jacobian(0.0);
    jacobian.col(0, scenePointDelta.matrix());

    imageGridPointDelta.row = imageGridPoint.row;
    imageGridPointDelta.col = imageGridPoint.col + delta;
    scenePointDelta = imageToScene(imageGridPointDelta, height);
    scenePointDelta = (scenePointDelta - scenePoint) * (1 / delta);
    jacobian.col(1, scenePointDelta.matrix());

    return jacobian;
}

math::linear::MatrixMxN<3, 2> ProjectionModel::imageToScenePartials(
        const types::RowCol<double>& imageGridPoint,
        double height,
        double delta) const
{
    const Vector3 scenePt = imageToScene(imageGridPoint, height);
    return imageToScenePartials(imageGridPoint, height, scenePt, delta);
}

math::linear::MatrixMxN<3, 1> ProjectionModel::imageToSceneHeightPartial(
        const types::RowCol<double>& imageGridPoint,
        double height,
        const Vector3& scenePoint,
        double delta) const
{
    const double deltaHeight = height + delta;
    const Vector3 scenePointDelta = imageToScene(imageGridPoint, deltaHeight);

    const math::linear::MatrixMxN<3, 1> jacobian =
            ((scenePointDelta - scenePoint) * (1.0 / delta)).matrix();
    return jacobian;
}

math::linear::MatrixMxN<3, 1> ProjectionModel::imageToSceneHeightPartial(
        const types::RowCol<double>& imageGridPoint,
        double height,
        double delta) const
{
    const Vector3 scenePt = imageToScene(imageGridPoint, height);
    return imageToSceneHeightPartial(imageGridPoint, height, scenePt, delta);
}

math::linear::MatrixMxN<2, 7> ProjectionModel::sceneToImageSensorPartials(
        const Vector3& scenePoint,
        const types::RowCol<double>& imageGridPoint,
        double delta) const
{
    AdjustableParams deltaParams(getBlankParameters()); // Initialized to all 0's
    math::linear::MatrixMxN<2, 7> jacobian(0.0);

    for (size_t idx = 0; idx < 7; ++idx)
    {
        deltaParams.mParams[idx] = delta;
        const types::RowCol<double> imageGridPointDelta =
                sceneToImage(scenePoint, deltaParams);
        jacobian(0, idx) =
                (imageGridPointDelta.row - imageGridPoint.row) * (1 / delta);
        jacobian(1, idx) =
                (imageGridPointDelta.col - imageGridPoint.col) * (1 / delta);
        deltaParams.mParams[idx] = 0.0;
    }

    return jacobian;
}

math::linear::MatrixMxN<2, 7> ProjectionModel::sceneToImageSensorPartials(
        const Vector3& scenePoint,
        double delta) const
{
    const types::RowCol<double> imagePt = sceneToImage(scenePoint);
    return sceneToImageSensorPartials(scenePoint, imagePt, delta);
}

math::linear::MatrixMxN<2, 3> ProjectionModel::sceneToImagePartials(
        const Vector3& scenePoint,
        const types::RowCol<double>& imageGridPoint,
        double delta) const
{
    math::linear::MatrixMxN<2,3,double> jacobian(0.0);

    for (size_t idx = 0; idx < 3; ++idx)
    {
        Vector3 scenePointDelta = scenePoint;
        scenePointDelta[idx] = scenePointDelta[idx] + delta;
        types::RowCol<double> imageGridPointDelta =
                sceneToImage(scenePointDelta);
        jacobian(0, idx) =
                (imageGridPointDelta.row - imageGridPoint.row) * (1 / delta);
        jacobian(1, idx) =
                (imageGridPointDelta.col - imageGridPoint.col) * (1 / delta);
    }

    return jacobian;
}

math::linear::MatrixMxN<2, 3> ProjectionModel::sceneToImagePartials(
        const Vector3& scenePoint,
        double delta) const
{
    const types::RowCol<double> imagePt = sceneToImage(scenePoint);
    return sceneToImagePartials(scenePoint, imagePt, delta);
}

math::linear::MatrixMxN<7, 7> ProjectionModel::getErrorCovariance(
        const Vector3& scenePoint,
        double timeCOA) const
{
    const Vector3 rARP = mARPPoly(timeCOA);
    const Vector3 vARP = mARPVelPoly(timeCOA);
    Vector3 range = rARP - scenePoint;
    range.normalize();
    Vector3 normal = math::linear::cross(range,vARP);
    normal.normalize();

    // Normal to ellipsoid is gradient at position
    // X-Axis Ellipsoid radius also semi-major axis
    const double a = WGS84EllipsoidModel::EQUATORIAL_RADIUS_METERS;
    // Y-Axis Ellipsoid radius
    const double b = WGS84EllipsoidModel::EQUATORIAL_RADIUS_METERS;
    // Z-Axis Ellipsoid radius
    const double c = WGS84EllipsoidModel::POLAR_RADIUS_METERS;
    Vector3 up;
    up[0] = 2 * scenePoint[0] / math::square(a);
    up[1] = 2 * scenePoint[1] / math::square(b);
    up[2] = 2 * scenePoint[2] / math::square(c);
    up.normalize();

    normal = normal * mLookDir;
    const Vector3 azimuth = math::linear::cross(normal,range);

    const double rv = up.dot(range);
    const double av = up.dot(azimuth);

    // Tropo Error
    // a should be semi-major axis of reference ellipsoid
    constexpr double TROPOSPHERE_SCALE_HEIGHT_METERS = 7000.0;
    const double Htrop = 1 + TROPOSPHERE_SCALE_HEIGHT_METERS / a;
    const double htrop = sqrt((math::square(Htrop) - 1 + math::square(rv)));
    const double ftrop = Htrop / htrop;
    Vector3 R = scenePoint;
    R.normalize();
    const double graze = asin(range.dot(R));
    math::linear::MatrixMxN<2, 1> bTrop;
    bTrop(0, 0) = -1.0 * ftrop;
    bTrop(1, 0) = av * math::square(cos(graze)) / math::square(htrop);
    const math::linear::MatrixMxN<2, 2> tropMat =
            bTrop * mErrors.mTropoErrorCovar * bTrop.transpose();
    math::linear::MatrixMxN<3, 3> tropMat3D(0.0);
    tropMat3D.addInPlace(tropMat, 0, 0);

    // Iono Error
    constexpr double IONOSPHERE_SCALE_HEIGHT_METERS = 350000.0;
    const double Va = azimuth.dot(vARP);
    const Vector3 denominator = scenePoint - rARP;
    const double omegaA = Va / denominator.norm();
    const double Hion = 1 + IONOSPHERE_SCALE_HEIGHT_METERS / a;
    const double hion = sqrt(math::square(Hion) - 1 + math::square(rv));
    const double fion = Hion / hion;
    math::linear::MatrixMxN<2 ,2> bIon(0.0);
    bIon(0, 0) = -1.0 * fion;
    bIon(1, 1) = fion / omegaA;
    bIon(1, 0) = av * math::square(cos(graze)) / math::square(hion);
    const math::linear::MatrixMxN<2, 2> ionMat =
            bIon * mErrors.mIonoErrorCovar * bIon.transpose();
    math::linear::MatrixMxN<3, 3> ionMat3D(0.0);
    ionMat3D.addInPlace(ionMat, 0, 0);

    // Clock Error
    const types::RowCol<double> estRC = sceneToImage(scenePoint);
    double estRCOA;
    double estRdotCOA;
    computeContour(rARP, vARP, timeCOA, estRC, &estRCOA, &estRdotCOA);
    double cRGSF = -estRCOA;
    double cAZSF = 0;
    if (estRdotCOA != 0)
    {
        double cosDca0 = -estRdotCOA / vARP.norm();
        double sinDca0 = sqrt(1 - cosDca0 * cosDca0);
        double cotDca0 = cosDca0 / sinDca0;
        cAZSF = mLookDir * estRCOA * cotDca0;
    }
    math::linear::MatrixMxN<3, 3> clkMat3D(0.0);
    clkMat3D(0, 0) = cRGSF * cRGSF * mErrors.mClkSF;
    clkMat3D(0, 1) = cRGSF * cAZSF * mErrors.mClkSF;
    clkMat3D(1, 0) = cRGSF * cAZSF * mErrors.mClkSF;
    clkMat3D(1, 1) = cAZSF * cAZSF * mErrors.mClkSF;

    // Converting Tropo, Iono, and Clock Errors from
    // Range & Azimuth Errors to RIC Errors
    math::linear::MatrixMxN<3, 3> raToEcef;
    raToEcef.col(0, range.matrix());
    raToEcef.col(1, azimuth.matrix());
    raToEcef.col(2, normal.matrix());
    const math::linear::MatrixMxN<3, 3> ricToEcef =
            getRICtoECEFTransformMatrix(0.0, timeCOA);
    const math::linear::MatrixMxN<3, 3> raToRic =
            ricToEcef.transpose() * raToEcef;

    const math::linear::MatrixMxN<3, 3> totalMat =
            raToRic * tropMat3D * raToRic.transpose() +
            raToRic * ionMat3D * raToRic.transpose() +
            raToRic * clkMat3D * raToRic.transpose();

    math::linear::MatrixMxN<7, 7> errorCovar(mErrors.mSensorErrorCovar);
    errorCovar.addInPlace(totalMat, 0, 0);

    return errorCovar;
}

math::linear::MatrixMxN<7, 7> ProjectionModel::getErrorCovariance(
        const Vector3& scenePoint,
        const types::RowCol<double>& imageGridPoint) const
{
    return getErrorCovariance(scenePoint,
                              mTimeCOAPoly(imageGridPoint.row,
                                           imageGridPoint.col));
}

math::linear::MatrixMxN<7, 7> ProjectionModel::getErrorCovariance(
        const Vector3& scenePoint) const
{
    return getErrorCovariance(scenePoint, sceneToImage(scenePoint));
}

math::linear::MatrixMxN<7, 7> ProjectionModel::getErrorCovariance() const
{
    return getErrorCovariance(mSCP);
}

math::linear::MatrixMxN<2, 2> ProjectionModel::getUnmodeledErrorCovariance(
        const types::RowCol<double>& imageGridPoint) const
{
    // unmodeled error in expected to be defined in the slant plane. Therefore
    // it is necessary to propagate the slant plane error to the image plane
    const math::linear::MatrixMxN<2, 2>
            unmodeledCovar(mErrors.mUnmodeledErrorCovar);
    const math::linear::MatrixMxN<2,2> slantToImageJacobian =
            slantToImagePartials(imageGridPoint);

    // Propagate unmodeled error from slant plane to image plane
    const math::linear::MatrixMxN<2, 2> returnMatrix =
            slantToImageJacobian * unmodeledCovar *
            slantToImageJacobian.transpose();
    return returnMatrix;
}

ProjectionModelWithImageVectors::ProjectionModelWithImageVectors(
    const Vector3& slantPlaneNormal,
    const Vector3& imagePlaneRowVector,
    const Vector3& imagePlaneColVector,
    const Vector3& scp,
    const math::poly::OneD<Vector3>& arpPoly,
    const math::poly::TwoD<double>& timeCOAPoly,
    int lookDir,
    const Errors& errors) :
    ProjectionModel(slantPlaneNormal,
                    scp,
                    arpPoly,
                    timeCOAPoly,
                    lookDir,
                    errors),
    mImagePlaneRowVector(imagePlaneRowVector),
    mImagePlaneColVector(imagePlaneColVector)
{
    mImagePlaneNormal = math::linear::cross(imagePlaneRowVector,
                                            imagePlaneColVector);
    mImagePlaneNormal.normalize();

    mScaleFactor = mSlantPlaneNormal.dot(mImagePlaneNormal);
}

types::RowCol<double>
ProjectionModelWithImageVectors::computeImageCoordinates(
        const Vector3& imagePlanePoint) const
{
    // Delta IPP = xrow * uRow + ycol * uCol
    const Vector3 delta(imagePlanePoint - mSCP);

    // What is the x contribution?
    return types::RowCol<double>(delta.dot(mImagePlaneRowVector),
                                 delta.dot(mImagePlaneColVector));
}

Vector3
ProjectionModelWithImageVectors::imageGridToECEF(
        const types::RowCol<double> gridPt) const
{
    return (mSCP +
            gridPt.row * mImagePlaneRowVector +
            gridPt.col * mImagePlaneColVector);
}

RangeAzimProjectionModel::
RangeAzimProjectionModel(const math::poly::OneD<double>& polarAnglePoly,
                         const math::poly::OneD<double>& ksfPoly,
                         const Vector3& slantPlaneNormal,
                         const Vector3& imagePlaneRowVector,
                         const Vector3& imagePlaneColVector,
                         const Vector3& scp,
                         const math::poly::OneD<Vector3>& arpPoly,
                         const math::poly::TwoD<double>& timeCOAPoly,
                         int lookDir,
                         const Errors& errors) :
    ProjectionModelWithImageVectors(slantPlaneNormal,
                                    imagePlaneRowVector,
                                    imagePlaneColVector,
                                    scp,
                                    arpPoly,
                                    timeCOAPoly,
                                    lookDir,
                                    errors),
    mPolarAnglePoly(polarAnglePoly),
    mPolarAnglePolyPrime(verboseDerivative(mPolarAnglePoly, "mPolarAnglePoly")),
    mKSFPoly(ksfPoly),
    mKSFPolyPrime(verboseDerivative(mKSFPoly, "mKSFPoly"))
{
}

void RangeAzimProjectionModel::
computeContour(const Vector3& arpCOA,
               const Vector3& velCOA,
               double timeCOA,
               const types::RowCol<double>& imageGridPoint,
               double* r,
               double* rDot) const
{
    assert(r != nullptr);
    assert(rDot != nullptr);

    const double thetaCOA = mPolarAnglePoly(timeCOA);
    const double dThetaDt = mPolarAnglePolyPrime(timeCOA);

    const double ksf = mKSFPoly(thetaCOA);
    const double dKSFDTheta = mKSFPolyPrime(thetaCOA);

    double sinTheta, cosTheta;
    math::SinCos(thetaCOA, sinTheta, cosTheta);

    const double slopeRadial =
        imageGridPoint.row * cosTheta +
        imageGridPoint.col * sinTheta;

    const double slopeCrossRadial =
        -imageGridPoint.row * sinTheta +
        imageGridPoint.col * cosTheta;

    double dR = ksf * slopeRadial;

    const double dDrDTheta = dKSFDTheta * slopeRadial + ksf * slopeCrossRadial;
    double dRDot = dDrDTheta * dThetaDt;

    const Vector3 vec = arpCOA - mSCP;
    *r = vec.norm();

    *rDot = velCOA.dot(vec) / *r;

    *r += dR;
    *rDot += dRDot;

}


RangeZeroProjectionModel::
RangeZeroProjectionModel(const math::poly::OneD<double>& timeCAPoly,
                         const math::poly::TwoD<double>& dsrfPoly,
                         double rangeCA,
                         const Vector3& slantPlaneNormal,
                         const Vector3& imagePlaneRowVector,
                         const Vector3& imagePlaneColVector,
                         const Vector3& scp,
                         const math::poly::OneD<Vector3>& arpPoly,
                         const math::poly::TwoD<double>& timeCOAPoly,
                         int lookDir,
                         const Errors& errors) :
    ProjectionModelWithImageVectors(slantPlaneNormal,
                                    imagePlaneRowVector,
                                    imagePlaneColVector,
                                    scp,
                                    arpPoly,
                                    timeCOAPoly,
                                    lookDir,
                                    errors),
    mTimeCAPoly(timeCAPoly),
    mDSRFPoly(dsrfPoly),
    mRangeCA(rangeCA)
{
}

void RangeZeroProjectionModel::
computeContour(const Vector3& /*arpCOA*/,
               const Vector3& /*velCOA*/,
               double timeCOA,
               const types::RowCol<double>& imageGridPoint,
               double* r,
               double* rDot) const
{
    assert(r != nullptr);
    assert(rDot != nullptr);

    // Time of closest approach
    const double timeCA = mTimeCAPoly(imageGridPoint.col);

    // Time Difference
    const double deltaTimeCOA = timeCOA - timeCA;

    // Velocity at closest approach
    double velocityMagCA = mARPVelPoly(timeCA).norm();

    double t = deltaTimeCOA * velocityMagCA;

    double dsrf = mDSRFPoly(imageGridPoint.row, imageGridPoint.col);

    const double rangeCA = mRangeCA + imageGridPoint.row;

    *r = sqrt(rangeCA * rangeCA + dsrf * (t * t));
    *rDot = dsrf / (*r) * t * velocityMagCA;
}

PlaneProjectionModel::
PlaneProjectionModel(const Vector3& slantPlaneNormal,
                     const Vector3& imagePlaneRowVector,
                     const Vector3& imagePlaneColVector,
                     const Vector3& scp,
                     const math::poly::OneD<Vector3>& arpPoly,
                     const math::poly::TwoD<double>& timeCOAPoly,
                     int lookDir,
                     const Errors& errors) :
    ProjectionModelWithImageVectors(slantPlaneNormal,
                                    imagePlaneRowVector,
                                    imagePlaneColVector,
                                    scp,
                                    arpPoly,
                                    timeCOAPoly,
                                    lookDir,
                                    errors)
{
}

void PlaneProjectionModel::
computeContour(const Vector3& arpCOA,
               const Vector3& velCOA,
               double /*timeCOA*/,
               const types::RowCol<double>& imageGridPoint,
               double* r,
               double* rDot) const
{
    assert(r != nullptr);
    assert(rDot != nullptr);

    const Vector3 vec = arpCOA - imageGridToECEF(imageGridPoint);
    *r = vec.norm();

    *rDot = velCOA.dot(vec) / *r;
}

GeodeticProjectionModel::GeodeticProjectionModel(
        const Vector3& slantPlaneNormal,
        const Vector3& scp,
        const math::poly::OneD<Vector3>& arpPoly,
        const math::poly::TwoD<double>& timeCOAPoly,
        int lookDir,
        const Errors& errors) :
    ProjectionModel(slantPlaneNormal,
                    scp,
                    arpPoly,
                    timeCOAPoly,
                    lookDir,
                    errors)
{
    mImagePlaneNormal = scp;
    mImagePlaneNormal.normalize();

    mScaleFactor = mSlantPlaneNormal.dot(mImagePlaneNormal);
}

types::RowCol<double> GeodeticProjectionModel::
computeImageCoordinates(const Vector3& imagePlanePoint) const
{
    ECEFToLLATransform ecefTransform;
    const LatLonAlt refPt = ecefTransform.transform(mSCP);
    const LatLonAlt lla = ecefTransform.transform(imagePlanePoint);
    return types::RowCol<double>((refPt.getLat() - lla.getLat()) * 3600.0,
                                 (lla.getLon() - refPt.getLon()) * 3600.0);
}

void GeodeticProjectionModel::
computeContour(const Vector3& arpCOA,
               const Vector3& velCOA,
               double /*timeCOA*/,
               const types::RowCol<double>& imageGridPoint,
               double* r,
               double* rDot) const
{
    assert(r != nullptr);
    assert(rDot != nullptr);

    // TODO: This implementation is identical to PlaneProjectionModel but not
    //       sure how to avoid this
    const Vector3 vec = arpCOA - imageGridToECEF(imageGridPoint);
    *r = vec.norm();

    *rDot = velCOA.dot(vec) / *r;
}

Vector3 GeodeticProjectionModel::imageGridToECEF(
        const types::RowCol<double> gridPt) const
{
    const LatLonAlt refPt = Utilities::ecefToLatLon(mSCP);
    const LatLonAlt lla(refPt.getLat() - gridPt.row / 3600.0,
                        refPt.getLon() + gridPt.col / 3600.0,
                        refPt.getAlt());
    return scene::Utilities::latLonToECEF(lla);
}
}

namespace bistatic
{

ProjectionModel::
ProjectionModel(const Vector3& slantPlaneNormal,
                const Vector3& scp,
                const math::poly::OneD<Vector3>& txPoly,
                const math::poly::OneD<Vector3>& rxPoly,
                const math::poly::OneD<Vector3>& grpPoly,
                const math::poly::TwoD<double>& timeCOAPoly,
                int lookDir,
                const Errors& errors) :

    mSlantPlaneNormal(slantPlaneNormal),
    mSCP(scp),

    mGRPPoly(grpPoly),
    mTxPoly(txPoly),
    mRxPoly(rxPoly),

    mTxVelPoly(verboseDerivative(txPoly, "txPoly")),
    mRxVelPoly(verboseDerivative(rxPoly, "rxPoly")),
    mTimeCOAPoly(timeCOAPoly),
    //  The method for setting lookDir is specified in SICD Volume 1, Section 4.6.3 & Section 4.9.1.
    //  lookDir is provided in SCPCOA for bistatic as well, but may be incorrect.
    mLookDir(lookDir),
    mAdjustableParams(AdjustableParams::BISTATIC),
    mErrors(errors)
{
    mSlantPlaneNormal.normalize();
}


// (SICD 1.5 Vol 3. pg 68)
types::RowCol<double>
ProjectionModel::sceneToImage(const Vector3& scenePoint,
                                const AdjustableParams& delta,
                                double* oTimeCOA) const
{
    // (1) For scenePoint, we will compute the spherical earth
    // unit ground plane normal (uGPN)
    const Vector3 groundRefPoint(scenePoint);
    Vector3 groundPlaneNormal(groundRefPoint);
    groundPlaneNormal.normalize();

    // Set initial ground plane position to the scenePoint
    Vector3 groundPlanePoint(scenePoint);

    for (size_t i = 0; i < MAX_ITER; ++i)
    {

        // We are projecting the ground plane point to the image
        // plane point.
        Vector3 diff(mSCP - groundPlanePoint);

        // Dist contains the projection difference
        double dist = diff.dot(mImagePlaneNormal) * mScaleFactor;

        const Vector3 imagePlanePoint =
            groundPlanePoint + mSlantPlaneNormal * dist;

        // Compute the imageCoordinates for the plane point
        types::RowCol<double> imageGridPoint =
            computeImageCoordinates(imagePlanePoint);

        // Find out if scene point is the same as the guessed output
        // of imageToScene
        diff = scenePoint - imageToScene(imageGridPoint,
                                            groundRefPoint,
                                            groundPlaneNormal,
                                            delta,
                                            oTimeCOA);

        dist = diff.norm();

        if (dist < DELTA_GP_MAX)
            return imageGridPoint;

        // Otherwise we are not so lucky, add to our point
        // the difference
        groundPlanePoint += diff;

    }

    throw except::Exception(Ctxt("Point failed to converge"));
}

Vector3
ProjectionModel::imageToScene(const types::RowCol<double>& imageGridPoint,
                                const Vector3& groundRefPoint,
                                const Vector3& groundPlaneNormal,
                                const AdjustableParams& delta,
                                double *oTimeCOA) const
{
    // 2.5.3 Bistatic Image: COA APC Positions & Velocities (Vol 3. pg 30)
    Vector3 grpCOA;
    Vector3 txPosCOA, txVelCOA;
    Vector3 rxPosCOA, rxVelCOA;
    double tCOA, txCOA, rxCOA;

    // Get the APC positions/velocities for this image grid point
    computeAPCPosVel(imageGridPoint,
                        tCOA,
                        txCOA,
                        rxCOA,
                        grpCOA,
                        txPosCOA,
                        txVelCOA,
                        rxPosCOA,
                        rxVelCOA);
    if (oTimeCOA)
    {
        *oTimeCOA = tCOA;
    }

    double rAvg;
    double rDotAvg;

    computeContour(imageGridPoint,
                    &rAvg,
                    &rDotAvg);

    // We have computed the projection set, but we have not yet applied APOs

    // Adjustable parameters are applied after computing R/Rdot contours
    // 8.1.2 Collect Type = Bistatic (Vol 3. pg. 81)
    imageToSceneAdjustment(delta,
                            tCOA,
                            txCOA,
                            rxCOA,
                            rAvg,
                            rDotAvg,
                            txPosCOA,
                            txVelCOA,
                            rxPosCOA,
                            rxVelCOA);


    // We have computed the projection set and applied APOs

    Vector3 gpp = contourToGroundPlane(rAvg,
                                        rDotAvg,
                                        txPosCOA,
                                        txVelCOA,
                                        rxPosCOA,
                                        rxVelCOA,
                                        groundPlaneNormal,
                                        groundRefPoint);

    return gpp;
}

// 9 Precise R/Rdot to Constant HAE Surface Projection (Vol. 3 IPDD pg. 84)
Vector3 ProjectionModel::imageToScene(
     const types::RowCol<double>& imageGridPoint,
     double height,
     const AdjustableParams& delta,
     double heightThreshold,
     size_t maxNumIters) const
{
    // (1) Compute Earth Tangent Plane (ETP) normal at the SCP. Compute parameters
    // Ground Plane 1. The ref point position is gRef1 and the unit normal is uGPN_ETP.
    const LatLonAlt scpLla = Utilities::ecefToLatLon(mSCP);
    const double scpLat = scpLla.getLat();
    const double scpLon = scpLla.getLon();

    Vector3 uUPSCP{{
        std::cos(scpLat) * std::cos(scpLon),
        std::cos(scpLat) * std::sin(scpLon),
        std::sin(scpLat)
    }};
    Vector3 uGPN_ETP = uUPSCP; // uGPN(1) = uGPN_ETP

    // GREF(1) = SCP + (HAE0 - SCP.HAE) * uGPN_ETP
    // Note: (HAE0 - SCP.HAE) is your groundRefPoint altitude offset component relative to mSCP.
    double haeOffset = height - scpLla.getAlt();
    Vector3 gRef_n = mSCP + haeOffset * uGPN_ETP;
    Vector3 uGPN_n = uGPN_ETP;

    // 2.5.3 Bistatic Image: COA APC Positions & Velocities
    // We need to do this before beginning step (2) b/c of APOs
    Vector3 grpCOA;
    Vector3 txPosCOA, txVelCOA;
    Vector3 rxPosCOA, rxVelCOA;
    double tCOA, dummyTx, dummyRx;

    computeAPCPosVel(imageGridPoint,
                     tCOA,
                     dummyTx,
                     dummyRx,
                     grpCOA,
                     txPosCOA,
                     txVelCOA,
                     rxPosCOA,
                     rxVelCOA);

    double rAvg;
    double rDotAvg;
    computeContour(imageGridPoint, &rAvg, &rDotAvg);

    // Apply adjustable parameters to the contour / geometry set
    imageToSceneAdjustment(delta,
                           tCOA,
                           dummyTx,
                           dummyRx,
                           rAvg,
                           rDotAvg,
                           txPosCOA,
                           txVelCOA,
                           rxPosCOA,
                           rxVelCOA);

    size_t n = 1;
    Vector3 gppN;
    Vector3 uUpN;
    double deltaHae = 0.;

    // Iterate over steps 2 through 5 below (pg 87)
    while (n <= maxNumIters)
    {
        // (2) Compute precise projection along R/Rdot contour to Ground Plane n -> GPP(n)
        gppN = contourToGroundPlane(rAvg,
                                    rDotAvg,
                                    txPosCOA,
                                    txVelCOA,
                                    rxPosCOA,
                                    rxVelCOA,
                                    uGPN_n,
                                    gRef_n);

        // (3) For ground point position GPP(n), convert from ECEF coordinates to WGS 84 geodetic
        // coordinates.
        LatLonAlt gppLlh = Utilities::ecefToLatLon(gppN);
        double gppLat = gppLlh.getLat();
        double gppLon = gppLlh.getLon();
        double gppHae = gppLlh.getAlt();

        // (4) Compute the unit vector in the increasing height direction at GPP(n) (uUP(n))
        // and the height difference relative to HAE0 (deltaHae)
        uUpN[0] = std::cos(gppLat) * std::cos(gppLon);
        uUpN[1] = std::cos(gppLat) * std::sin(gppLon);
        uUpN[2] = std::sin(gppLat);

        deltaHae = gppHae - height; // height is your HAE0 target

        // (5) Test for the point GPP(n) sufficiently close to the HAE0 surface and for the
        // maximum number of iterations to be reached.
        if (std::abs(deltaHae) <= heightThreshold || n == maxNumIters)
        {
            // continue steps 6 - 10
            break;
        }
        else
        {
            // repeat steps 2-5
            // Not converged: compute GREF(n+1) on the HAE0 surface below GPP(n)
            gRef_n = gppN - deltaHae * uUpN;
            uGPN_n = uUpN; // Ground plane normal becomes the local up vector
            n++;
        }
    } // while

    // (6) Compute the unit slant plane normal vector, uSPN, that is tangent to the R/Rdot contour
    // at point GPP(N). The method for computing the slant plane normal is dependent upon the
    // Collect Type for the image. Unit vector uSPN points away from the center of the earth and in a
    // direction of increasing HAE at GPP(N).

    Vector3 bPP;
    Vector3 bPDotPT;
    Vector3 uSPN;
    double rAvgFinal;
    double rDotAvgFinal;

    computePTRRdotParamsFromDoc(
        gppN,
        txPosCOA,
        txVelCOA,
        rxPosCOA,
        rxVelCOA,
        bPP,          // v outputs v
        bPDotPT,
        uSPN,
        rAvgFinal,
        rDotAvgFinal
    );

    // (7) Compute the straight-line projection from point GPP(N) along the'
    // slant plane normal to point SLP.
    double sf = uUpN.dot(uSPN);
    Vector3 slp = gppN - (deltaHae / sf) * uSPN;

    // (8) Convert the position of point SLP from ECEF coordinates to geodetic coordinates
    LatLonAlt slpLla = Utilities::ecefToLatLon(slp);

    // (9) Assign surface point SPPTGT position by adjusting the HAE to be on the HAE0 surface
    double sppLatTgt = slpLla.getLat();
    double sppLonTgt = slpLla.getLon();
    double sppHaeTgt = height; // HAE0

    // (10) Convert position for point SPPTGT from geodetic coordinates to ECEF coordinates
    LatLonAlt sppLlhTgt(sppLatTgt, sppLonTgt, sppHaeTgt);
    Vector3 sppTgt = Utilities::latLonToECEF(sppLlhTgt);

    return sppTgt;
}

// SAM H Need to add delta params to mAdjustableParams
void ProjectionModel::imageToSceneAdjustment(const AdjustableParams& /*delta*/,
                                                double tCOA,
                                                double txCOA,
                                                double rxCOA,
                                                double& rAvg,
                                                double& rDotAvg,
                                                Vector3& txPosCOA,
                                                Vector3& txVelCOA,
                                                Vector3& rxPosCOA,
                                                Vector3& rxVelCOA) const
    {
        // 8.1.2 Collect Type = Bistatic (Vol 3. pg. 81)
        // For a bistatic image, the COA projection set is a set of 9 parameters.
        // For a given image grid location, the initial COA projection set contains the following parameters.
        const Vector3 deltaTxARP = mAdjustableParams.getARPVector(scene::AdjustableParams::BISTATIC_TX);
        const Vector3 deltaTxVel = mAdjustableParams.getARPVelocityVector(scene::AdjustableParams::BISTATIC_TX);
        const Vector3 deltaRxARP = mAdjustableParams.getARPVector(scene::AdjustableParams::BISTATIC_RX);
        const Vector3 deltaRxVel = mAdjustableParams.getARPVelocityVector(scene::AdjustableParams::BISTATIC_RX);

        double deltaTxSCPCOA = mAdjustableParams[scene::AdjustableParams::TX_TIME_SCP_COA];
        double f_Clk_X_SF = mAdjustableParams[scene::AdjustableParams::TX_CLOCK_FREQ_SF];
        double deltaRxSCPCOA = mAdjustableParams[scene::AdjustableParams::RX_TIME_SCP_COA];
        double f_Clk_R_SF = mAdjustableParams[scene::AdjustableParams::RX_CLOCK_FREQ_SF];

        // For the transmit sensor, the transmit time offset and the clock frequency
        // scale factor are used to compute a transmit time offset, deltaTxCOA,
        // that is a function of txCOA in the initial projection set.
        double t_Clk_X_SF = -f_Clk_X_SF / (1.0 + f_Clk_X_SF);
        double deltaTxTimeCOA = deltaTxSCPCOA + t_Clk_X_SF * (txCOA - tCOA);

        // For the receive sensor, the receive time offset and the clock
        // frequency scale factor are used in a similar way
        double t_Clk_R_SF = -f_Clk_R_SF / (1.0 + f_Clk_R_SF);
        double deltaRxTimeCOA = deltaRxSCPCOA + t_Clk_R_SF * (rxCOA - tCOA);

        // The input APOs are used to compute the following offsets to be
        // added to the initial COA projection set to form the adjusted
        // COA projection set. Refer to Figure 8-3. (Vol 3. pg. 82)
        Vector3 deltaTxPosCOA = txVelCOA * deltaTxTimeCOA + deltaTxARP.matrix() +
                                (deltaTxVel.matrix() * (txCOA + deltaTxTimeCOA - tCOA));
        Vector3 deltaRxPosCOA = rxVelCOA * deltaRxTimeCOA + deltaRxARP.matrix() +
                                (deltaRxVel.matrix() * (rxCOA + deltaRxTimeCOA - tCOA));

        txPosCOA = txPosCOA + deltaTxPosCOA;
        txVelCOA = txVelCOA + deltaTxVel.matrix();
        rxPosCOA = rxPosCOA + deltaRxPosCOA;
        rxVelCOA = rxVelCOA + deltaRxVel.matrix();

        // Update range and range-rate terms using speed of light scaling
        rAvg = rAvg + (math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.0) * (deltaRxTimeCOA - deltaTxTimeCOA);
        rDotAvg = rDotAvg + (math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.0) * (t_Clk_R_SF - t_Clk_X_SF);
    }

// 2.5.3 Bistatic Image: COA APC Positions & Velocities (Vol 3. pg 30)
void ProjectionModel::computeAPCPosVel(
    const types::RowCol<double>& imageGridPoint,
    double& tCOA,
    double& txCOA,
    double& rxCOA,
    Vector3& grpCOA,
    Vector3& txPosCOA,
    Vector3& txVelCOA,
    Vector3& rxPosCOA,
    Vector3& rxVelCOA) const
{
    // 1. Compute scalar time using a local variable
    double localTCOA = mTimeCOAPoly(imageGridPoint.row, imageGridPoint.col);
    tCOA = localTCOA;

    // (1) Compute GRP position at time localTCOA
    grpCOA = mGRPPoly(localTCOA);

    // (2) Compute the transmit time txCOA
    Vector3 x0 = mTxPoly(localTCOA);
    double rX0 = (x0 - grpCOA).norm();
    double localTxCOA = localTCOA - (rX0 / math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC);
    txCOA = localTxCOA;

    // (3) Compute transmit APC position and velocity at time localTxCOA
    txPosCOA = mTxPoly(localTxCOA);
    txVelCOA = mTxVelPoly(localTxCOA);

    // (4) Compute the receive time rxCOA
    Vector3 r0 = mRxPoly(localTCOA);
    double rR0 = (r0 - grpCOA).norm();
    double localRxCOA = localTCOA + (rR0 / math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC);
    rxCOA = localRxCOA;

    // (5) Compute receive APC position and velocity at time localTrCOA
    rxPosCOA = mRxPoly(localRxCOA);
    rxVelCOA = mRxVelPoly(localRxCOA);
}

// 5.3.1 Scene Point Range & Range Rate Parameters (Vol 3. pg 64)
// Works more closely to the documentation
void ProjectionModel::computePTRRdotParamsFromDoc(
    const Vector3& pt,
    const Vector3& txPosCOA,
    const Vector3& txVelCOA,
    const Vector3& rxPosCOA,
    const Vector3& rxVelCOA,
    Vector3& bPPT,
    Vector3& bPDotPT,
    Vector3& uSPNPT,
    double& rAvgCOA,
    double& rDotAvgCOA) const
{

    // (1) Compute range, range rate, unit vector, and unit vector derivative for transmit APC
    Vector3 rTxVec = txPosCOA - pt;
    double rTxPT = rTxVec.norm();
    Vector3 uTxPT = rTxVec / rTxPT;
    double rdotTxPT = txVelCOA.dot(uTxPT);
    Vector3 uTxDotPT = (txVelCOA - (rdotTxPT * uTxPT)) / rTxPT;

    // (2) Compute range, range rate, unit vector, and unit vector derivative for receive APC
    Vector3 rRxVec = rxPosCOA - pt;
    double rRxPT = rRxVec.norm();
    Vector3 uRxPT = rRxVec / rRxPT;
    double rdotRxPT = rxVelCOA.dot(uRxPT);
    Vector3 uRxDotPT = (rxVelCOA - (rdotRxPT * uRxPT)) / rRxPT;

    // (3) Compute average range and average range rate for the scene point
    rAvgCOA = 0.5 * (rTxPT + rRxPT);
    rDotAvgCOA = 0.5 * (rdotTxPT + rdotRxPT);

    // (4) (5)  bistatic pointing vector, derivative, and slant plane normal
    // can also be computed here using mLookDir if we need to use this later.
    Vector3 tempBPPT = 0.5 * (uTxPT + uRxPT);
    Vector3 tempBPDotPT = 0.5 * (uTxDotPT + uRxDotPT);
    Vector3 tempUSPNPT = static_cast<double>(mLookDir) * math::linear::cross(tempBPPT, tempBPDotPT);
    tempUSPNPT.normalize();

    bPPT = tempBPPT;
    bPDotPT = tempBPDotPT;
    uSPNPT = tempUSPNPT;
}

// 5.3.1 Scene Point Range & Range Rate Parameters (Vol 3. pg 64)
void ProjectionModel::computePTRRdotParams(
    const types::RowCol<double>& imageGridPoint,
    const Vector3& pt,
    double& rAvgCOA,
    double& rDotAvgCOA) const
{
    Vector3 grpCOA;
    Vector3 txPosCOA, txVelCOA;
    Vector3 rxPosCOA, rxVelCOA;
    double tCOA, txCOA, rxCOA;

    // Get the APC positions/velocities for this image grid point
    computeAPCPosVel(imageGridPoint,
                        tCOA,
                        txCOA,
                        rxCOA,
                        grpCOA,
                        txPosCOA,
                        txVelCOA,
                        rxPosCOA,
                        rxVelCOA);

    // (1) Compute range, range rate, unit vector, and unit vector derivative for transmit APC
    Vector3 rTxVec = txPosCOA - pt;
    double rTxPT = rTxVec.norm();
    Vector3 uTxPT = rTxVec / rTxPT;
    double rdotTxPT = txVelCOA.dot(uTxPT);
    Vector3 uTxDotPT = (txVelCOA - (rdotTxPT * uTxPT)) / rTxPT;

    // (2) Compute range, range rate, unit vector, and unit vector derivative for receive APC
    Vector3 rRxVec = rxPosCOA - pt;
    double rRxPT = rRxVec.norm();
    Vector3 uRxPT = rRxVec / rRxPT;
    double rdotRxPT = rxVelCOA.dot(uRxPT);
    Vector3 uRxDotPT = (rxVelCOA - (rdotRxPT * uRxPT)) / rRxPT;

    // (3) Compute average range and average range rate for the scene point
    rAvgCOA = 0.5 * (rTxPT + rRxPT);
    rDotAvgCOA = 0.5 * (rdotTxPT + rdotRxPT);

    // (4) (5) SAM H OPTION... bistatic pointing vector, derivative, and slant plane normal
    // can also be computed here using mLookDir if we need to use this later.
    // Vector3 bPPT = 0.5 * (uTxPT + uRxPT);
    // Vector3 bPDotPT = 0.5 * (uTxDotPT + uRxDotPT);
    // Vector3 spnPT = mLookDir * math::linear::cross(bPPT, bPDotPT);
    // Vector3 uSPNPT = spnPT.normalized();
}


// 5.3.2 Scene Point Ground Plane XY Parameters (Vol. 3 pg 66)
void ProjectionModel::computeGroundPlaneXYParams(
    const Vector3& pt,
    const Vector3& bpPt,
    const Vector3& bpDotPt,
    const Vector3& groundPlaneNormal,
    Vector3& uGX,
    Vector3& uGY,
    math::linear::MatrixMxN<2, 2>& GPXY_RRdot,
    math::linear::MatrixMxN<2, 2>& RRdot_GPXY) const
{
    // (1) Compute unit vector uGX by projecting bpPt into the ground plane
    // along ground plane normal
    Vector3 gx = bpPt - (bpPt.dot(groundPlaneNormal)) * groundPlaneNormal;
    double gxNorm = gx.norm();

    Vector3 computedUGX = (gxNorm > 1e-14) ? (gx / gxNorm) : Vector3{};
    uGX = computedUGX;

    // (2) Compute sign parameter SGN such that SGN * uGPN points "upward" away from earth center at pt
    double sgn = (groundPlaneNormal.dot(pt) > 0.0) ? 1.0 : -1.0;

    // (3) Compute unit vector uGY normal to uGX in the ground plane
    Vector3 gy = sgn * math::linear::cross(groundPlaneNormal, computedUGX);
    double gyNorm = gy.norm();

    Vector3 computedUGY = (gyNorm > 1e-14) ? (gy / gyNorm) : Vector3{};
    uGY = computedUGY;

    // (4) Compute the elements of the 2x2 matrix M_GPXY_RRdot
    math::linear::MatrixMxN<2, 2> GPXY;
    GPXY(0, 0) = -bpPt.dot(computedUGX);
    GPXY(0, 1) = 0.0;
    GPXY(1, 0) = -bpDotPt.dot(computedUGX);
    GPXY(1, 1) = -bpDotPt.dot(computedUGY);

    GPXY_RRdot = GPXY;

    // (5) Compute the inverse matrix M_RRdot_GPXY = (M_GPXY_RRdot)^-1
    math::linear::MatrixMxN<2, 2> RRdot;
    // explicitly compute the inverse
    double det = (GPXY(0, 0) * GPXY(1, 1)) - (GPXY(0, 1) * GPXY(1, 0));
    if (std::abs(det) > 1e-14)
    {
        RRdot(0, 0) =  GPXY(1, 1) / det;
        RRdot(0, 1) = -GPXY(0, 1) / det;
        RRdot(1, 0) = -GPXY(1, 0) / det;
        RRdot(1, 1) =  GPXY(0, 0) / det;
    }
    else
    {
        // Fallback / zero matrix if singular
        for (int r = 0; r < 2; ++r)
        {
            for (int c = 0; c < 2; ++c)
            {
                RRdot(r, c) = 0.0;
            }
        }
    }
    RRdot_GPXY = RRdot;
}

// 5.3 Bistatic R/Rdot Contour Ground Plane Intersection (Vol.3 pg 60)
// This is an iterative procedure in the bistatic case
Vector3 ProjectionModel::contourToGroundPlane(
    double rAvgCOA,
    double rDotAvgCOA,
    const Vector3& txCOA,
    const Vector3& txVelCOA,
    const Vector3& rxCOA,
    const Vector3& rxVelCOA,
    const Vector3& groundPlaneNormal,
    const Vector3& groundRefPoint) const
{
    // (1) Compute initial ground point G(0) that lies in the ground plane,
    // and is located in or near the imaged scene is required.
    // Nn or compute them from mSCP ECEF:
    const LatLonAlt refPt = Utilities::ecefToLatLon(mSCP);

    double scpLat = refPt.getLat();
    double scpLon = refPt.getLon();

    Vector3 uUPSCP{{
        std::cos(scpLat) * std::cos(scpLon),
        std::cos(scpLat) * std::sin(scpLon),
        std::sin(scpLat)
    }};

    double denominator = uUPSCP.dot(groundPlaneNormal);
    double distGP = (denominator != 0.0) ? (groundRefPoint - mSCP).dot(groundPlaneNormal) / denominator : 0.0;
    Vector3 gPoint = mSCP + distGP * uUPSCP; // G(0) (pg 62)

    constexpr double threshold = 0.010; // 1 cm threshold suggested
    constexpr int maxIter = 10;

    Vector3 uGX;
    Vector3 uGY;
    math::linear::MatrixMxN<2, 2> mGPXY_RRdot;
    math::linear::MatrixMxN<2, 2> mRRdot_GPXY;

    for (int iter = 0; iter < maxIter; iter++)
    {
        // (2) Compute range and range rate parameters relative to G(n)
        // We can evaluate the range/range-rate components for gPoint using our vector logic
        // from section 5.3.1 (Vol 3. pg 64) (SAMH can we combine this somehow?)
        Vector3 bP, bPDot, uSPN;
        double rAvg_n, rDotAvg_n;
        computePTRRdotParamsFromDoc(
            gPoint,
            txCOA,
            txVelCOA,
            rxCOA,
            rxVelCOA,
            bP,
            bPDot,
            uSPN,
            rAvg_n,
            rDotAvg_n);

        // (3) For scene point G(n) compute Ground Plane X,Y parameters using the unit GPN and the
        // pointing vector and its derivative w.r.t. time, bP(n) and bPDot(n). Use the method specified in
        // Section 5.3.2. (pg 66)
        computeGroundPlaneXYParams(
            gPoint,
            bP,
            bPDot,
            groundPlaneNormal,
            uGX,
            uGY,
            mGPXY_RRdot,
            mRRdot_GPXY);

        // (4) Compute difference in range and range rate...
        double deltaR = rAvgCOA - rAvg_n;
        double deltaRdot = rDotAvgCOA - rDotAvg_n;

        // (5) Compute an estimate of the displacements DeltaGX, DeltaGY...
        double deltaGX = mRRdot_GPXY(0, 0) * deltaR + mRRdot_GPXY(0, 1) * deltaRdot;
        double deltaGY = mRRdot_GPXY(1, 0) * deltaR + mRRdot_GPXY(1, 1) * deltaRdot;
        double deltaGP = std::sqrt(deltaGX * deltaGX + deltaGY * deltaGY);

        // (6) Compute point G(n+1) using displacements...
        gPoint += deltaGX * uGX + deltaGY * uGY;

        if (deltaGP <= threshold)
        {
            break;
        }
    }

   return gPoint;
}

ProjectionModel::~ProjectionModel() = default;

math::linear::MatrixMxN<2, 2> ProjectionModel::slantToImagePartials(
    const types::RowCol<double>& /*imageGridPoint*/, double /*elevation*/) const
{
    return {};
}

math::linear::MatrixMxN<3, 2> ProjectionModel::imageToScenePartials(
    const types::RowCol<double>& /*imageGridPoint*/, double /*elevation*/,
    const Vector3& /*groundRefPoint*/, double /*tCOA*/) const
{
    return {};
}

math::linear::MatrixMxN<3, 2> ProjectionModel::imageToScenePartials(
    const types::RowCol<double>& /*imageGridPoint*/, double /*elevation*/, double /*tCOA*/) const
{
    return {};
}

math::linear::MatrixMxN<3, 1> ProjectionModel::imageToSceneHeightPartial(
    const types::RowCol<double>& /*imageGridPoint*/, double /*elevation*/,
    const Vector3& /*groundRefPoint*/, double /*tCOA*/) const
{
    return {};
}

math::linear::MatrixMxN<3, 1> ProjectionModel::imageToSceneHeightPartial(
    const types::RowCol<double>& /*imageGridPoint*/, double /*elevation*/, double /*tCOA*/) const
{
    return {};
}

math::linear::MatrixMxN<2, 3> ProjectionModel::sceneToImagePartials(
    const Vector3& /*scenePoint*/, const types::RowCol<double>& /*imageGridPoint*/, double /*delta*/) const
{
    return {};
}

math::linear::MatrixMxN<2, 3> ProjectionModel::sceneToImagePartials(
    const Vector3& /*scenePoint*/, double /*delta*/) const
{
    return {};
}

math::linear::MatrixMxN<2, 2> ProjectionModel::getUnmodeledErrorCovariance(
    const types::RowCol<double>& /*imageGridPoint*/) const
{
    return {};
}

AdjustableParams& ProjectionModel::getAdjustableParams()
{
    return mAdjustableParams;
}

const AdjustableParams& ProjectionModel::getAdjustableParams() const
{
    return mAdjustableParams;
}

Errors& ProjectionModel::getErrors()
{
    return mErrors;
}

const Errors& ProjectionModel::getErrors() const
{
    return mErrors;
}

ProjectionModelWithImageVectors::ProjectionModelWithImageVectors(
    const Vector3& slantPlaneNormal,
    const Vector3& imagePlaneRowVector,
    const Vector3& imagePlaneColVector,
    const Vector3& scp,
    const math::poly::OneD<Vector3>& txPoly,
    const math::poly::OneD<Vector3>& rxPoly,
    const math::poly::OneD<Vector3>& grpPoly,
    const math::poly::TwoD<double>& timeCOAPoly,
    int lookDir,
    const Errors& errors) :
    ProjectionModel(slantPlaneNormal,
                    scp,
                    txPoly,
                    rxPoly,
                    grpPoly,
                    timeCOAPoly,
                    lookDir,
                    errors),
    mImagePlaneRowVector(imagePlaneRowVector),
    mImagePlaneColVector(imagePlaneColVector)
{
    mImagePlaneNormal = math::linear::cross(imagePlaneRowVector,
                                            imagePlaneColVector);
    mImagePlaneNormal.normalize();

    mScaleFactor = mSlantPlaneNormal.dot(mImagePlaneNormal);
}



types::RowCol<double>
ProjectionModelWithImageVectors::computeImageCoordinates(
        const Vector3& imagePlanePoint) const
{
    // Delta IPP = xrow * uRow + ycol * uCol
    const Vector3 delta(imagePlanePoint - mSCP);

    // What is the x contribution?
    return types::RowCol<double>(delta.dot(mImagePlaneRowVector),
                                 delta.dot(mImagePlaneColVector));
}

Vector3
ProjectionModelWithImageVectors::imageGridToECEF(
        const types::RowCol<double> gridPt) const
{
    return (mSCP +
            gridPt.row * mImagePlaneRowVector +
            gridPt.col * mImagePlaneColVector);
}

RangeAzimProjectionModel::RangeAzimProjectionModel(
    const math::poly::OneD<double>& polarAnglePoly,
    const math::poly::OneD<double>& ksfPoly,
    const Vector3& slantPlaneNormal,
    const Vector3& imagePlaneRowVector,
    const Vector3& imagePlaneColVector,
    const Vector3& scp,
    const math::poly::OneD<Vector3>& txPoly,
    const math::poly::OneD<Vector3>& rxPoly,
    const math::poly::OneD<Vector3>& grpPoly,
    const math::poly::TwoD<double>& timeCOAPoly,
    int lookDir,
    const Errors& errors) :
    ProjectionModelWithImageVectors(
        slantPlaneNormal,
        imagePlaneRowVector,
        imagePlaneColVector,
        scp,
        txPoly,
        rxPoly,
        grpPoly,
        timeCOAPoly,
        lookDir,
        errors),
    mPolarAnglePoly(polarAnglePoly),
    mPolarAnglePolyPrime(verboseDerivative(mPolarAnglePoly, "mPolarAnglePoly")),
    mKSFPoly(ksfPoly),
    mKSFPolyPrime(verboseDerivative(mKSFPoly, "mKSFPoly"))
{
}



// 4.1 PFA Image Grid Location To R/Rdot Contour  (Vol. 3 pg 43)
void RangeAzimProjectionModel::computeContour(
    const types::RowCol<double>& imageGridPoint,
    double* rAvgCOA,
    double* rDotAvgCOA) const
{
    Vector3 grpCOA;
    Vector3 txPosCOA,txVelCOA;
    Vector3 rxPosCOA,rxVelCOA;
    double tCOA, txCOA, rxCOA;

 //   double tCOA = mTimeCOAPoly(imageGridPoint.row, imageGridPoint.col);

    // (1) For a tgt with imp restp centered at image grid location, compute COA time and
    // coa positions and velocities. Section 2.5 (Vol 3. pg 30)
    computeAPCPosVel(imageGridPoint,
                     tCOA,
                     txCOA,
                     rxCOA,
                     grpCOA,
                     txPosCOA,
                     txVelCOA,
                     rxPosCOA,
                     rxVelCOA);

    // (2) Compute the r/rdot to the SCP relative to the COA positions and vels.
    // For bistatic, compute avg. r/rdot to the COA APCs using the scene point
    // bistatic r/rdot function defined in section 5.3.1 (Vol 3. pg 64)
    computePTRRdotParams(imageGridPoint,
                         mSCP,
                         *rAvgCOA,
                         *rDotAvgCOA);

    // (3) Compute polar angle (theta) and its derivative w.r.t. time
    const double thetaCOA = mPolarAnglePoly(tCOA);
    const double dThetaDt = mPolarAnglePolyPrime(tCOA);

    // (4) Compute polar aperture scale factor (KSF) and its derivative w.r.t. theta
    const double ksf = mKSFPoly(thetaCOA);
    const double dKSFDTheta = mKSFPolyPrime(thetaCOA);

    double sinTheta, cosTheta;
    math::SinCos(thetaCOA, sinTheta, cosTheta);

    // (5) Compute spatial frequency domain phase slopes in radial (Ka) and cross-radial (Kc) directions
    // imageGridPoint here corresponds to (rgTGT, azTGT) relative to SCP in meters
    const double slopeRadial =
        imageGridPoint.row * cosTheta + imageGridPoint.col * sinTheta;

    const double slopeCrossRadial =
        -imageGridPoint.row * sinTheta +imageGridPoint.col * cosTheta;

    // (6) Compute range relative to SCP (Delta R)
    double dR = ksf * slopeRadial;

    // (7) Compute derivative of range relative to SCP w.r.t time (Delta Rdot)
    const double dDrDTheta = dKSFDTheta * slopeRadial + ksf * slopeCrossRadial;
    const double dRDot = dDrDTheta * dThetaDt;

    // (8) Add the Delta R and Delta Rdot perturbations for the bistatic contour
    *rAvgCOA += dR;
    *rDotAvgCOA += dRDot;
}


} //namespace bistatic

} //namespace scene


