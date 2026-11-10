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

using math::linear::MatrixMxN;

namespace  // Separate namespace for helper functions
{
constexpr double DELTA_GP_MAX = 0.0000001;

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

template <size_t _ND>
void assign_col(math::linear::MatrixMxN<3, _ND, double>& mat, size_t idx, const scene::Vector3& col)
{
    mat(0, idx) = col[0];
    mat(1, idx) = col[1];
    mat(2, idx) = col[2];
}

template <size_t _MD>
void assign_row(math::linear::MatrixMxN<_MD, 3, double>& mat, size_t idx, const scene::Vector3& row)
{
    mat(idx, 0) = row[0];
    mat(idx, 1) = row[1];
    mat(idx, 2) = row[2];
}

template <long unsigned int N, long unsigned int M>
math::linear::MatrixMxN<N,N> subsetMatrix(const math::linear::MatrixMxN<M,M>& input)
{
    static_assert(M >= N, "Matrix input smaller than output");

    math::linear::MatrixMxN<N,N> output;
    for (size_t idx1 = 0; idx1 < N; idx1++)
    {
        for (size_t idx2 = 0; idx2 < N; idx2++)
        {
            output[idx1][idx2] = input[idx1][idx2];
        }
    }

    return output;
}

// Returns matrix for RIC to ECEF coordinate transform.
// Set earthInitialSpin equal to 0 for RIC_ECF
math::linear::MatrixMxN<3, 3> getRICtoECEFTransformMatrix(
        const scene::Vector3& rARP,
        const scene::Vector3& vARP,
        double earthInitialSpin)
{
    scene::Vector3 omega(0.);
    omega[2] = earthInitialSpin;

    const scene::Vector3 V = vARP + math::linear::cross(omega, rARP);
    scene::Vector3 radial = rARP;
    radial.normalize();

    scene::Vector3 crossTrack = math::linear::cross(rARP, V);
    crossTrack.normalize();

    const scene::Vector3 inTrack = math::linear::cross(crossTrack, radial);

    math::linear::MatrixMxN<3, 3> ecefToRIC;
    ecefToRIC.col(0, radial.matrix());
    ecefToRIC.col(1, inTrack.matrix());
    ecefToRIC.col(2, crossTrack.matrix());

    return ecefToRIC;
}

// Helper: RIC basis vectors
math::linear::MatrixMxN<3, 3> computeRicBasisVectors(
    const scene::Vector3& p_ric,
    const scene::Vector3& v_ric)
{
    scene::Vector3 u_r = p_ric / p_ric.norm();
    scene::Vector3 c = math::linear::cross(u_r, v_ric);
    scene::Vector3 u_c = c / c.norm();
    scene::Vector3 u_i = math::linear::cross(u_c, u_r);

    math::linear::MatrixMxN<3, 3> t_ecef_3x3;
    for (int i = 0; i < 3; ++i)
    {
        t_ecef_3x3(i, 0) = u_r[i];
        t_ecef_3x3(i, 1) = u_i[i];
        t_ecef_3x3(i, 2) = u_c[i];
    }
    return t_ecef_3x3;
}

// Helper: ECEF PV Transformation
math::linear::MatrixMxN<6, 6> computeEcefPvTransformation(
    const scene::Vector3& p_ecef,
    const scene::Vector3& v_ecef,
    scene::FrameType frame)
{
    if (frame == scene::FrameType::ECF)
    {
        math::linear::MatrixMxN<6, 6> eye(0.);
        for (int i = 0; i < 6; ++i) { eye(i, i) = 1.0; }
        return eye;
    }

    math::linear::MatrixMxN<3, 3> t_ecef_3x3;
    const double omega = 7292115.1467e-11; // WGS84 nominal mean angular velocity

    if (frame == scene::FrameType::RIC_ECF)
    {
        t_ecef_3x3 = computeRicBasisVectors(p_ecef, v_ecef);
    }
    else if (frame == scene::FrameType::RIC_ECI)
    {
        scene::Vector3 omega_vec({0., 0., omega});
        scene::Vector3 v_eci = v_ecef + math::linear::cross(omega_vec, p_ecef);
        t_ecef_3x3 = computeRicBasisVectors(p_ecef, v_eci);
    }
    else
    {
        throw std::invalid_argument("Unsupported frame type for ECEF PV transformation");
    }

    math::linear::MatrixMxN<6, 6> result(0.);
    result.addInPlace(t_ecef_3x3, 0, 0);
    result.addInPlace(t_ecef_3x3, 3, 3);

    if (frame == scene::FrameType::RIC_ECI)
    {
        math::linear::MatrixMxN<3, 3> omega_3(0.);
        omega_3(0, 1) = omega;
        omega_3(1, 0) = -omega;
        math::linear::MatrixMxN<3, 3> lower_left = omega_3 * t_ecef_3x3;

        result.addInPlace(lower_left, 3, 0);
    }

    return result;
}
} // helper function namespace


namespace scene
{
ProjectionModel::~ProjectionModel() = default;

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

math::linear::MatrixMxN<2, 3> ProjectionModel::sceneToImagePartials(
        const Vector3& scenePoint,
        const types::RowCol<double>& /*imageGridPoint*/,
        double /*delta*/) const
{
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(scenePoint);
    MatrixMxN<2, 3> partials = ilMats.m_IL_PT;

    return partials;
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

// 11.3 Slant Plane Sensitivity Matrices (Vol 3. pg 113)
SlantPlaneSensitivityMatrices ProjectionModel::computeSlantPlaneSensitivityMatrices(
    const Vector3& pt0,
    const Vector3& P,
    const Vector3& PDot,
    const Vector3& u_gpn0) const
{
    // 11.2.3 SPC & GPC Parameters (Vol 3. pg 111)
    Vector3 u_spx = P;
    double look = mLookDir;
    Vector3 u_spz = look * math::linear::cross(u_spx, PDot);

    u_spx.normalize();
    u_spz.normalize();
    Vector3 u_spy = math::linear::cross(u_spz, u_spx);

    Vector3 u_gpz = u_gpn0;
    Vector3 u_gpy = math::linear::cross(u_gpz, u_spx);
    u_gpy.normalize();
    Vector3 u_gpx = math::linear::cross(u_gpy, u_gpz);

    // normal to surface of constant HAE at point pt0
    const Vector3 u_up0 = Utilities::computeETPNormal(pt0);

    // Angles and geometry ratios
    double cos_graz = u_spx.dot(u_gpx);
    double sin_graz = u_spx.dot(u_gpz);
    double cos_twst = u_spy.dot(u_gpy);
    double sin_twst = -u_spz.dot(u_gpy);
    double tan_graz = sin_graz / cos_graz;
    double tan_twst = sin_twst / cos_twst;

    // Begin Slant Plane Sensitivity Matrices (Vol 3. pg 114)

    // (1) M_SPXY_PT (2x3)
    math::linear::MatrixMxN<2, 3> m_SPXY_PT;
    assign_row(m_SPXY_PT, 0, u_spx);
    assign_row(m_SPXY_PT, 1, u_spy);

    // (2) M_SPXY_GPXY (2x2)
    math::linear::MatrixMxN<2, 2> m_SPXY_GPXY;
    m_SPXY_GPXY(0, 0) = cos_graz;
    m_SPXY_GPXY(0, 1) = 0.0;
    m_SPXY_GPXY(1, 0) = -sin_graz * sin_twst;
    m_SPXY_GPXY(1, 1) = cos_twst;

    // (3) M_GPXY_SPXY (2x2)
    math::linear::MatrixMxN<2, 2> m_GPXY_SPXY;
    m_GPXY_SPXY(0, 0) = 1.0 / cos_graz;
    m_GPXY_SPXY(0, 1) = 0.0;
    m_GPXY_SPXY(1, 0) = tan_graz * tan_twst;
    m_GPXY_SPXY(1, 1) = 1.0 / cos_twst;

    // (4) M_PT_GPXY (3x2)
    math::linear::MatrixMxN<3, 2> m_PT_GPXY;
    assign_col(m_PT_GPXY, 0, u_gpx);
    assign_col(m_PT_GPXY, 1, u_gpy);

    // (5) M_PT_HAE (3x1)
    double spz_sf = u_up0.dot(u_gpz) / u_spz.dot(u_gpz);
    math::linear::MatrixMxN<3, 1> m_PT_HAE(&(spz_sf * u_spz)[0]);

    // (7) M_RRdot_SPXY (2x2) (Vol 3. pg 115)
    math::linear::MatrixMxN<2, 2> m_RRdot_SPXY;
    m_RRdot_SPXY(0, 0) = -P.dot(u_spx);
    m_RRdot_SPXY(0, 1) = 0.0;
    m_RRdot_SPXY(1, 0) = -PDot.dot(u_spx);
    m_RRdot_SPXY(1, 1) = -PDot.dot(u_spy);

    // (8) M_SPXY_RRdot (2x2) - explicit inverse of M_RRdot_SPXY
    math::linear::MatrixMxN<2, 2> m_SPXY_RRdot = math::linear::inverse(m_RRdot_SPXY);

    return scene::SlantPlaneSensitivityMatrices{
        m_SPXY_PT,
        m_SPXY_GPXY,
        m_GPXY_SPXY,
        m_PT_GPXY,
        m_PT_HAE,
        m_RRdot_SPXY,
        m_SPXY_RRdot
    };
}

// 12.5 Image-to-Scene Error Propagation (Vol 3 pg 149)
math::linear::MatrixMxN<3, 3> ProjectionModel::computeImageToSceneError(
    const Vector3& il0,
    const math::linear::MatrixMxN<2, 2>& c_ilpt_rgaz,
    const math::linear::MatrixMxN<2, 2>& c_il_sel,
    double var_hae) const
{
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(il0);

    // (1) The image-to-scene projection error due to the composite image error
    // is a displacement in the ground plane
    math::linear::MatrixMxN<3, 2> m_pt_spxy = spMats.m_PT_GPXY * spMats.m_GPXY_SPXY;
    math::linear::MatrixMxN<3, 3> c_rgaz_pt = m_pt_spxy * c_ilpt_rgaz * m_pt_spxy.transpose();

    // (2) Image-to-scene error covariance due to image location selection error (IL_SEL)
    math::linear::MatrixMxN<3, 2> m_pt_il = spMats.m_PT_GPXY * ilMats.m_GPXY_IL;
    math::linear::MatrixMxN<3, 3> c_il_sel_pt = m_pt_il * c_il_sel * m_pt_il.transpose();

    // (4) Image-to-scene error covariance due to surface height error (HAE)
    math::linear::MatrixMxN<3, 1> m_pt_hae = spMats.m_PT_HAE;
    math::linear::MatrixMxN<3, 3> c_hae_pt = (m_pt_hae * m_pt_hae.transpose()) * var_hae;

    // (5) Total I2S error covariance (sum of independent contributions)
    math::linear::MatrixMxN<3, 3> c_pt = c_rgaz_pt + c_il_sel_pt + c_hae_pt;

    return c_pt;
}

// 12.6 Scene-to-Image Error Propagation (Vol 3 pg 153)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeSceneToImageError(
    const Vector3& il0,
    const math::linear::MatrixMxN<2, 2>& c_ilpt_rgaz,
    const math::linear::MatrixMxN<3, 3>& c_pt_sel) const
{
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(il0);

    // (1) Scene-to-image error covariance due to composite image error
    math::linear::MatrixMxN<2, 2> m_il_spxy = ilMats.m_IL_SPXY;
    math::linear::MatrixMxN<2, 2> c_rgaz_il = m_il_spxy * c_ilpt_rgaz * m_il_spxy.transpose();

    // (2) Scene-to-image error covariance due to scene point selection error (PT_SEL)
    math::linear::MatrixMxN<2, 3> m_il_pt = ilMats.m_IL_PT;
    math::linear::MatrixMxN<2, 2> c_pt_sel_il = m_il_pt * c_pt_sel * m_il_pt.transpose();

    // (3) Total S2I error covariance (sum of independent contributions)
    return c_rgaz_il + c_pt_sel_il;
}


namespace monostatic
{
ProjectionModel::
ProjectionModel(const Vector3& slantPlaneNormal,
                const Vector3& scp,
                const math::poly::OneD<Vector3>& arpPoly,
                const math::poly::TwoD<double>& timeCOAPoly,
                int lookDir,
                const Errors& errors) :
    scene::ProjectionModel(slantPlaneNormal, scp, lookDir),
    mARPPoly(arpPoly),
    mARPVelPoly(verboseDerivative(arpPoly, "arpPoly")),
    mTimeCOAPoly(timeCOAPoly),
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
    Vector3 groundPlaneNormal = Utilities::computeETPNormal(scpLatLon);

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
        uUP = Utilities::computeETPNormal(gppLatLon);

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
    // Section 8.1.1, pg 79
    // Now Add adjustable parameters to ARP and ARP-Velocity
    // Adjustable parameters are in ECEF; ARP and ARP-Velocity are in ECEF
    const Vector3 adjustedARP = mAdjustableParams.getARPVector(scene::AdjustableParams::MONO);
    const Vector3 deltaARP = delta.getARPVector(scene::AdjustableParams::MONO);
    const Vector3 adjustedVel = mAdjustableParams.getARPVelocityVector(scene::AdjustableParams::MONO);
    const Vector3 deltaVel = delta.getARPVelocityVector(scene::AdjustableParams::MONO);

    const Vector3 velAddition = deltaVel + adjustedVel;
    double timeSCPCOA = mTimeCOAPoly(0., 0.);
    Vector3 arpAddition = deltaARP + adjustedARP + velAddition * (timeCOA - timeSCPCOA);

    arpCOA = arpCOA + arpAddition;
    velCOA = velCOA + deltaVel + adjustedVel;
    r = r + mAdjustableParams[AdjustableParams::MONO_RANGE_BIAS] +
            delta[AdjustableParams::MONO_RANGE_BIAS];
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

math::linear::MatrixMxN<2, 7> ProjectionModel::sceneToImageSensorPartials(
        const Vector3& scenePoint,
        const types::RowCol<double>& /*imageGridPoint*/,
        double /*delta*/) const
{
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(scenePoint);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(scenePoint);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(scenePoint);

    MatrixMxN<2, 7> M_RRdot_APOM(0.);
    M_RRdot_APOM.addInPlace(pvtMats.m_RRdot_delta_ARP);
    M_RRdot_APOM.addInPlace(pvtMats.m_RRdot_delta_VARP, 0, 3);
    M_RRdot_APOM(0, 6) = 1;

    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    MatrixMxN<2, 2> m_il_spxy = ilMats.m_IL_SPXY;
    MatrixMxN<2, 7> partials = m_il_spxy * M_RGAZ_RRdot * M_RRdot_APOM;

    return partials;
}

math::linear::MatrixMxN<2, 7> ProjectionModel::sceneToImageSensorPartials(
        const Vector3& scenePoint,
        double delta) const
{
    const types::RowCol<double> imagePt = sceneToImage(scenePoint);
    return sceneToImageSensorPartials(scenePoint, imagePt, delta);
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
    clkMat3D(0, 0) = cRGSF * cRGSF * mErrors.mVarClkSF;
    clkMat3D(0, 1) = cRGSF * cAZSF * mErrors.mVarClkSF;
    clkMat3D(1, 0) = cRGSF * cAZSF * mErrors.mVarClkSF;
    clkMat3D(1, 1) = cAZSF * cAZSF * mErrors.mVarClkSF;

    // Converting Tropo, Iono, and Clock Errors from
    // Range & Azimuth Errors to RIC Errors
    math::linear::MatrixMxN<3, 3> raToEcef;
    raToEcef.col(0, range.matrix());
    raToEcef.col(1, azimuth.matrix());
    raToEcef.col(2, normal.matrix());
    const math::linear::MatrixMxN<3, 3> ricToEcef =
            getRICtoECEFTransformMatrix(rARP, vARP, 0.0);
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
    const math::linear::MatrixMxN<2, 2> slantToImageJacobian =
            slantToImagePartials(imageGridPoint);

    // Propagate unmodeled error from slant plane to image plane
    const math::linear::MatrixMxN<2, 2> returnMatrix =
            slantToImageJacobian * unmodeledCovar *
            slantToImageJacobian.transpose();
    return returnMatrix;
}

SlantPlaneSensitivityMatrices ProjectionModel::computeSlantPlaneSensitivityMatrices(
        const Vector3& pt0) const
{
    // Default u_gpn0 is the Earth Tangent Plane (ETP) normal at the SCP
    Vector3 uGPN_ETP = Utilities::computeETPNormal(pt0);

    return computeSlantPlaneSensitivityMatrices(pt0, uGPN_ETP);
}

SlantPlaneSensitivityMatrices ProjectionModel::computeSlantPlaneSensitivityMatrices(
        const Vector3& pt0, const Vector3& u_gpn0) const
{
    // Get the APC positions/velocities for this image grid point
    // coa positions and velocities. Section 2.5 (Vol 3. pg 30)
    types::RowCol<double> il = sceneToImage(pt0);

    const double tCOA = mTimeCOAPoly(il.row, il.col);
    const Vector3 arpCOA = mARPPoly(tCOA);
    const Vector3 velCOA = mARPVelPoly(tCOA);
    double r, rDot;

    computeContour(arpCOA, velCOA, tCOA, il, &r, &rDot);

    Vector3 uPT = arpCOA - pt0;
    uPT.normalize();
    Vector3 uPTDot = (velCOA - rDot*uPT) / (arpCOA - pt0).norm();

    return scene::ProjectionModel::computeSlantPlaneSensitivityMatrices(pt0, uPT, uPTDot, u_gpn0);
}

ImageLocationSensitivityMatrices scene::monostatic::ProjectionModel::computeImageLocationSensitivityMatrices(
    const Vector3& pt0) const
{
    Vector3 uGPN_ETP = Utilities::computeETPNormal(pt0);

    return computeImageLocationSensitivityMatrices(pt0, uGPN_ETP);
}

ImageLocationSensitivityMatrices ProjectionModel::computeImageLocationSensitivityMatrices(
    const Vector3& pt0,
    const Vector3& u_gpn0) const
{
    // TODO: IPDD recommends using the sample spacing
    const double Row_SS = 1.0;
    const double Col_SS = 1.0;

    // Get base image location corresponding to pt0
    types::RowCol<double> il0 = sceneToImage(pt0);

    // 11.4.1 Compute IL1x and IL1y (Vol 3. pg 117)
    // Select increments in row and column coordinates (pg. 117 "suggested value:")
    double delta_xrow = std::min(1.0, Row_SS);
    double delta_ycol = std::min(1.0, Col_SS);

    // (1) & (2) ---
    types::RowCol<double> il1x = il0;
    il1x.row += delta_xrow;

    types::RowCol<double> il1y = il0;
    il1y.col += delta_ycol;
    // --- (now to pg 118)

    // (1) Compute the monostatic COA projection set for image location IL10.
    // Apply APOs if available and if applied to the COA projection set for IL0.

    // (1) Apply APOs if available and if applied to the COA projection set for IL0. (Vol 3. pg 120)
    const double tCOA_0 = mTimeCOAPoly(il0.row, il0.col);
    Vector3 arpCOA_0 = mARPPoly(tCOA_0);
    Vector3 velCOA_0 = mARPVelPoly(tCOA_0);
    double r_0, rDot_0;

    computeContour(arpCOA_0, velCOA_0, tCOA_0, il0, &r_0, &rDot_0);
    imageToSceneAdjustment(getBlankParameters(), tCOA_0, r_0, arpCOA_0, velCOA_0);

    Vector3 uPT = arpCOA_0 - pt0;
    uPT.normalize();
    Vector3 uPTDot = (velCOA_0 - rDot_0*uPT) / (arpCOA_0 - pt0).norm();

    // (1) Compute the monostatic COA projection set for image location IL1x.
    // Apply APOs if available and if applied to the COA projection set for IL0.
    const double tCOA_1x = mTimeCOAPoly(il1x.row, il1x.col);
    Vector3 arpCOA_1x = mARPPoly(tCOA_1x);
    Vector3 velCOA_1x = mARPVelPoly(tCOA_1x);
    double r_1x, rDot_1x;

    computeContour(arpCOA_1x, velCOA_1x, tCOA_1x, il1x, &r_1x, &rDot_1x);
    imageToSceneAdjustment(getBlankParameters(), tCOA_1x, r_1x, arpCOA_1x, velCOA_1x);

    // (2) Compute the change in ARP COA position and velocity for image
    // location IL1x relative to IL0.
    Vector3 delta_arp_1xcoa = arpCOA_1x - arpCOA_0;
    Vector3 delta_varp_1xcoa = velCOA_1x - velCOA_0;

    // (3) Compute the effective change in range and range rate for the IL1x
    // projection contour relative to the IL0 projection contour.
    double delta_r_1x = (r_1x - r_0) - delta_arp_1xcoa.dot(uPT);
    double delta_rdot_1x = (rDot_1x - rDot_0) - (delta_arp_1xcoa.dot(uPTDot) + delta_varp_1xcoa.dot(uPT));

    // (4) Compute the monostatic COA projection set for image location IL1y.
    // Apply APOs if available and if applied to the COA projection set for IL0.
    const double tCOA_1y = mTimeCOAPoly(il1y.row, il1y.col);
    Vector3 arpCOA_1y = mARPPoly(tCOA_1y);
    Vector3 velCOA_1y = mARPVelPoly(tCOA_1y);
    double r_1y, rDot_1y;

    computeContour(arpCOA_1y, velCOA_1y, tCOA_1y, il1y, &r_1y, &rDot_1y);
    imageToSceneAdjustment(getBlankParameters(), tCOA_1y, r_1y, arpCOA_1y, velCOA_1y);

    // (5) Compute the change in ARP COA position and velocity for image
    // location IL1y relative to IL0.
    Vector3 delta_arp_1ycoa = arpCOA_1y - arpCOA_0;
    Vector3 delta_varp_1ycoa = velCOA_1y - velCOA_0;

    // (6) Compute the effective change in range and range rate for the IL1y
    // projection contour relative to the IL0 projection contour.
    double delta_r_1y = (r_1y - r_0) - delta_arp_1ycoa.dot(uPT);
    double delta_rdot_1y = (rDot_1y - rDot_0) - (delta_arp_1ycoa.dot(uPTDot) + delta_varp_1ycoa.dot(uPT));

    // (7) Compute the elements of the matrix M_RRdot_IL as shown below.
    // Matrix M_IL_RRdot is computed as by taking the inverse.
    math::linear::MatrixMxN<2, 2> m_RRdot_IL;
    m_RRdot_IL(0, 0) = delta_r_1x / delta_xrow;
    m_RRdot_IL(0, 1) = delta_r_1y / delta_ycol;
    m_RRdot_IL(1, 0) = delta_rdot_1x / delta_xrow;
    m_RRdot_IL(1, 1) = delta_rdot_1y / delta_ycol;

    // m_IL_RRdot by explicit inverse of m_RRdot_IL
    math::linear::MatrixMxN<2, 2> m_IL_RRdot = math::linear::inverse(m_RRdot_IL);

    // 11.4.4 Image Location & Slant Plane Sensitivity (Vol 3. pg 121)

    // (1) Compute the 2 x 2 matrices that relate changes in image location
    // delta_IL to changes in slant plane projection point delta_SPXY.
    SlantPlaneSensitivityMatrices sp_mats = computeSlantPlaneSensitivityMatrices(pt0, u_gpn0);

    math::linear::MatrixMxN<2, 2> m_SPXY_IL = sp_mats.m_SPXY_RRdot * m_RRdot_IL;
    math::linear::MatrixMxN<2, 2> m_IL_SPXY = m_IL_RRdot * sp_mats.m_RRdot_SPXY;

    // (2) Compute the 2 x 2 matrix that relates a change in image location
    // delta_IL to a change in ground plane point delta_GPXY.
    math::linear::MatrixMxN<2, 2> m_GPXY_IL = sp_mats.m_GPXY_SPXY * m_SPXY_IL;

    // (3) Compute the 2 x 3 matrix that relates a change in scene point
    // position delta_PT to a change in image location delta_IL.
    math::linear::MatrixMxN<2, 3> m_IL_PT = m_IL_SPXY * sp_mats.m_SPXY_PT;

    return scene::ImageLocationSensitivityMatrices{
        m_IL_PT,
        m_GPXY_IL,
        m_SPXY_IL,
        m_IL_SPXY,
        m_RRdot_IL,
        m_IL_RRdot,
    };
}

PVTSensitivityMatrices
ProjectionModel::computePVTSensitivityMatrices(const Vector3& pt0) const
{
    // Get base parameters, image location, and projection sets for pt0
    types::RowCol<double> il0 = sceneToImage(pt0);

    const double tCOA_0 = mTimeCOAPoly(il0.row, il0.col);
    const Vector3 arpCOA_0 = mARPPoly(tCOA_0);
    const Vector3 velCOA_0 = mARPVelPoly(tCOA_0);
    double r_0, rDot_0;

    computeContour(arpCOA_0, velCOA_0, tCOA_0, il0, &r_0, &rDot_0);

    Vector3 uPT = arpCOA_0 - pt0;
    uPT.normalize();
    Vector3 uPTDot = (velCOA_0 - rDot_0*uPT) / (arpCOA_0 - pt0).norm();

    double t_SCP_COA = computeImageTime({0., 0.});
    double delta_t_il0_coa = tCOA_0 - t_SCP_COA;

    // (1) M_RRdot_delta_ARP (2x3) (Vol 3 pg. 123)
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_ARP;
    assign_row(m_RRdot_delta_ARP, 0, -uPT);
    assign_row(m_RRdot_delta_ARP, 1, -uPTDot);

    // (2) M_RRdot_delta_VARP (2x3)
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_VARP;
    assign_row(m_RRdot_delta_VARP, 0, -uPT * delta_t_il0_coa);
    assign_row(m_RRdot_delta_VARP, 1, -(uPT + uPTDot * delta_t_il0_coa));

    // (3) M_RRdot_delta_VXmt (2x3)
    math::linear::MatrixMxN<2, 1> m_RRdot_CLK_SF;
    m_RRdot_CLK_SF(0, 0) = -r_0;
    m_RRdot_CLK_SF(1, 0) = 0.0;

    return PVTSensitivityMatrices{
        m_RRdot_delta_ARP,
        m_RRdot_delta_VARP,
        m_RRdot_CLK_SF
    };
}

MatrixMxN<2, 2> ProjectionModel::computeErrorNoApo(const Vector3& il0) const
{
    // Check if error statistics are populated
    if (mErrors.mSensorErrorCovar.normSq() == 0.0 &&
        mErrors.mIonoErrorCovar.normSq() == 0.0 &&
        mErrors.mTropoErrorCovar.normSq() == 0.0)
    {
        // Fall back to unmodeled composite error if component stats are absent
        return computeCompositeErrorNoApo(il0);
    }

    return computeComponentErrorNoApo(il0);
}

// 12.3.1 APOs Not Applied w/ SCP Composite Statistics  (Vol 3 pg 140)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeCompositeErrorNoApo(const Vector3& /*il0*/) const
{
    return mErrors.mCompositeErrorCovar;
}

// 12.3.2 APOs Not Applied w/ SCP Component Statistics  (Vol 3 pg 140)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeComponentErrorNoApo(const Vector3& il0) const
{
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(il0);

    MatrixMxN<2, 6> m_rrdot_apv(0.);
    m_rrdot_apv.addInPlace(pvtMats.m_RRdot_delta_ARP);
    m_rrdot_apv.addInPlace(pvtMats.m_RRdot_delta_VARP, 0, 3);

    double tCOA = mTimeCOAPoly(0., 0.);
    const Vector3 arpCOA = mARPPoly(tCOA);
    const Vector3 velCOA = mARPVelPoly(tCOA);

    MatrixMxN<6, 6> t_ecef_aif = computeEcefPvTransformation(arpCOA, velCOA, mErrors.mFrameType);

    MatrixMxN<6, 6> C_AIF_APV = subsetMatrix<6,7>(mErrors.mSensorErrorCovar);

    // (1) pg 141
    MatrixMxN<2, 2> C_APV_RRdot = m_rrdot_apv * t_ecef_aif * C_AIF_APV * (m_rrdot_apv * t_ecef_aif).transpose();

    // (2) pg 141
    MatrixMxN<2, 2> C_RB_RRdot({mErrors.mSensorErrorCovar(6, 6), 0., 0., 0.});

    // (3) pg 141
    MatrixMxN<2, 2> C_CLKSF_RRdot = pvtMats.m_RRdot_clk_SF * pvtMats.m_RRdot_clk_SF.transpose() * mErrors.mVarClkSF;

    // (4) pg 141
    MatrixMxN<2, 2> C_TROP_RRdot({mErrors.mTropoErrorCovar(0, 0), 0., 0., 0.});

    // (5) pg 142
    const MatrixMxN<2, 2>& C_IONO_RRdot = mErrors.mIonoErrorCovar;

    // (6) pg 142
    MatrixMxN<2, 2> C_UI_RRdot = ilMats.m_RRdot_IL * mErrors.mUnmodeledErrorCovar * ilMats.m_RRdot_IL.transpose();

    // (7) pg 142
    MatrixMxN<2, 2> C_ILPT_RRdot = C_APV_RRdot + C_RB_RRdot + C_CLKSF_RRdot + C_TROP_RRdot + C_IONO_RRdot + C_UI_RRdot;

    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    MatrixMxN<2, 2> C_ILPT_RGAZ = M_RGAZ_RRdot * C_ILPT_RRdot * M_RGAZ_RRdot.transpose();

    return C_ILPT_RGAZ;
}

MatrixMxN<2, 2> ProjectionModel::computeErrorApo(const Vector3& il0) const
{
    MatrixMxN<2, 2> componentError = computeComponentErrorApo(il0);

    if (componentError.normSq() != 0)
    {
        return componentError;
    }

    return computeCompositeErrorApo(il0);
}

// 12.3.3 APOs Applied w/ APO Composite Statistics (Vol 3 pg 142)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeCompositeErrorApo(const Vector3& /*il0*/) const
{
    return mErrors.mCompositeApoErrorCovar;
}

// 12.3.4 APOs Applied w/ SCP Component Statistics (Vol 3 pg 143)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeComponentErrorApo(const Vector3& il0) const
{
    MatrixMxN<2, 2>  c_ilpt_rgaz(0.);

    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);

    // (1) Form the 2 x 8 sensitivity matrix M_RRdot_XRT. ( Vol 3 pg 143 )
    MatrixMxN<2, 2> M_RRdot_XRT({-math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC/2.,
                                 +math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC/2.,
                                0., 0.});

    // (2) Form the 2 x 8 sensitivity matrix M_APOM. ( Vol 3 pg 143 )
    MatrixMxN<2, 8> M_RRdot_APOM(0.);
    M_RRdot_APOM.addInPlace(pvtMats.m_RRdot_delta_ARP);
    M_RRdot_APOM.addInPlace(pvtMats.m_RRdot_delta_VARP, 0, 3);
    M_RRdot_APOM.addInPlace(M_RRdot_XRT, 0, 6);

    // (3) ( Vol 3 pg 143 )
    MatrixMxN<2, 2> C_ILPT_RRdot = M_RRdot_APOM * mErrors.mApoErrorCovar * M_RRdot_APOM.transpose();

    // (4) ( Vol 3 pg 143 )
    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    c_ilpt_rgaz = M_RGAZ_RRdot * C_ILPT_RRdot * M_RGAZ_RRdot.transpose();

    return c_ilpt_rgaz;
}

void ProjectionModel::populateUniformErrorModel()
{
    mUniformErrorCovariance.scale(0.);
    mUniformClockVar = 0.;
    mUniformUnmodeledRRdot.scale(0.);
    mUniformUnmodeledIL.scale(0);

    if (mErrors.mApoErrorCovar.normSq() != 0.)
    {
        mUniformErrorCovariance.addInPlace(subsetMatrix<6, 8>(mErrors.mApoErrorCovar));
        double timeVariance = mErrors.mApoErrorCovar(6, 6) + mErrors.mApoErrorCovar(7, 7);
        // Convert time variance to range bias (distance) variance
        mUniformErrorCovariance(6, 6) = timeVariance *
            (math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.) *
            (math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.);
    }
    else if (mErrors.mCompositeApoErrorCovar.normSq() != 0.)
    {
        mUniformErrorCovariance.addInPlace(mErrors.mCompositeApoErrorCovar,
            scene::AdjustableParams::MONO_NUM_PARAMS, scene::AdjustableParams::MONO_NUM_PARAMS);
    }
    else if (mErrors.mSensorErrorCovar.normSq() != 0.)
    {
        double tCOA = mTimeCOAPoly(0., 0.);
        const Vector3 arpCOA = mARPPoly(tCOA);
        const Vector3 velCOA = mARPVelPoly(tCOA);

        MatrixMxN<6, 6> t_ecef_aif = computeEcefPvTransformation(arpCOA, velCOA, mErrors.mFrameType);
        MatrixMxN<6, 6> C_AIF_APV = subsetMatrix<6,7>(mErrors.mSensorErrorCovar);
        MatrixMxN<6, 6> C_ECEF_APV = t_ecef_aif * C_AIF_APV * t_ecef_aif.transpose();

        mUniformErrorCovariance.addInPlace(C_ECEF_APV);

        double rangeBiasCovar = mErrors.mSensorErrorCovar(6, 6);
        double tropoCovar = mErrors.mTropoErrorCovar(0, 0);
        double ionoCovar = mErrors.mIonoErrorCovar(0, 0);  // ignoring Rdot terms

        mUniformErrorCovariance(6, 6) = (rangeBiasCovar + tropoCovar + ionoCovar);

        mUniformClockVar = mErrors.mVarClkSF;

        mUniformUnmodeledIL = mErrors.mUnmodeledErrorCovar;

        // (5) pg 142
        MatrixMxN<2, 2> C_IONO_RRdot = mErrors.mIonoErrorCovar;
        C_IONO_RRdot(0, 0) = 0.;  // handled in the range bias modeled error

        // (6) pg 142
        mUniformUnmodeledRRdot = C_IONO_RRdot;
    }
    else if (mErrors.mCompositeErrorCovar.normSq() != 0.)
    {
        mUniformErrorCovariance.addInPlace(mErrors.mCompositeErrorCovar,
            scene::AdjustableParams::MONO_NUM_PARAMS, scene::AdjustableParams::MONO_NUM_PARAMS);
    }
    else
    {
        // If no covariance matrix is available due to lack of error statistics,
        // use nominal values.  This will allow the adjustable parameters to
        // still be set and used.
        mUniformErrorCovariance[0][0] = 10.0;
        mUniformErrorCovariance[1][1] = 10.0;
        mUniformErrorCovariance[2][2] = 10.0;
        mUniformErrorCovariance[3][3] = 0.1;
        mUniformErrorCovariance[4][4] = 0.1;
        mUniformErrorCovariance[5][5] = 0.1;
        mUniformErrorCovariance[6][6] = 0.1;
    }

    // The uniform component matrix is now populated from some error source.  If
    // there are impossible or invalid values, set them to something very small
    // that should not increase the final error result by much.
    for (size_t ii = 0; ii < 9; ii++)
    {
        if (mUniformErrorCovariance[ii][ii] <= 0.)
        {
            mUniformErrorCovariance[ii][ii] = 1e-8;
        }
    }
}

double ProjectionModel::getUniformModelCovarianceValue(size_t index1, size_t index2) const
{
    return mUniformErrorCovariance(index1, index2);
}

void ProjectionModel::setUniformModelCovarianceValue(size_t index1, size_t index2, double value)
{
    mUniformErrorCovariance(index1, index2) = value;
}

MatrixMxN<2, 2> ProjectionModel::uniformModeledError(const Vector3& il0) const
{
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);

    MatrixMxN<2, 7> M_RRdot_APOM(0.);
    M_RRdot_APOM.addInPlace(pvtMats.m_RRdot_delta_ARP);
    M_RRdot_APOM.addInPlace(pvtMats.m_RRdot_delta_VARP, 0, 3);
    M_RRdot_APOM(0, 6) = 1;

    MatrixMxN<2, 2> C_ILPT_RRdot = M_RRdot_APOM * subsetMatrix<7, 9>(mUniformErrorCovariance) * M_RRdot_APOM.transpose();

    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    MatrixMxN<2, 2> c_ilpt_rgaz = M_RGAZ_RRdot * C_ILPT_RRdot * M_RGAZ_RRdot.transpose();

    constexpr size_t MONO_NUM_PARAMS = scene::AdjustableParams::MONO_NUM_PARAMS;

    MatrixMxN<2, 2> unmodeledRgAz;
    unmodeledRgAz(0, 0) = mUniformErrorCovariance(MONO_NUM_PARAMS + 0, MONO_NUM_PARAMS + 0);
    unmodeledRgAz(0, 1) = mUniformErrorCovariance(MONO_NUM_PARAMS + 0, MONO_NUM_PARAMS + 1);
    unmodeledRgAz(1, 0) = mUniformErrorCovariance(MONO_NUM_PARAMS + 1, MONO_NUM_PARAMS + 0);
    unmodeledRgAz(1, 1) = mUniformErrorCovariance(MONO_NUM_PARAMS + 1, MONO_NUM_PARAMS + 1);

    return c_ilpt_rgaz + unmodeledRgAz;
}

MatrixMxN<2, 2> ProjectionModel::uniformUnmodeledError(const Vector3& il0) const
{
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(il0);

    MatrixMxN<2, 2> C_UI_RRdot = ilMats.m_RRdot_IL * mUniformUnmodeledIL * ilMats.m_RRdot_IL.transpose();

    // (3) pg 141
    MatrixMxN<2, 2> C_CLKSF_RRdot = pvtMats.m_RRdot_clk_SF * pvtMats.m_RRdot_clk_SF.transpose() * mUniformClockVar;

    // (7) pg 142
    MatrixMxN<2, 2> C_ILPT_RRdot = C_CLKSF_RRdot + mUniformUnmodeledRRdot + C_UI_RRdot;

    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    MatrixMxN<2, 2> C_ILPT_RGAZ = M_RGAZ_RRdot * C_ILPT_RRdot * M_RGAZ_RRdot.transpose();

    return C_ILPT_RGAZ;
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

    //  The method for setting lookDir is specified in SICD Volume 1, Section 4.6.3 & Section 4.9.1.
    //  lookDir is provided in SCPCOA for bistatic as well, but may be incorrect.
    scene::ProjectionModel(slantPlaneNormal, scp, lookDir),

    mGRPPoly(grpPoly),
    mTxPoly(txPoly),
    mRxPoly(rxPoly),

    mTxVelPoly(verboseDerivative(txPoly, "txPoly")),
    mRxVelPoly(verboseDerivative(rxPoly, "rxPoly")),
    mTimeCOAPoly(timeCOAPoly),
    mAdjustableParams(AdjustableParams::BISTATIC),
    mErrors(errors)
{
    mSlantPlaneNormal.normalize();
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
    Vector3 uUPSCP = Utilities::computeETPNormal(mSCP);
    const LatLonAlt scpLla = Utilities::ecefToLatLon(mSCP);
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

    // coa positions and velocities. Section 2.5 (Vol 3. pg 30)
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
    // 8.1.2 Collect Type = Bistatic (Vol 3. pg. 81)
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
        double gppHae = gppLlh.getAlt();

        // (4) Compute the unit vector in the increasing height direction at GPP(n) (uUP(n))
        // and the height difference relative to HAE0 (deltaHae)
        uUpN = Utilities::computeETPNormal(gppN);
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

void ProjectionModel::imageToSceneAdjustment(const AdjustableParams& delta,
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
    const Vector3 deltaTxARP = mAdjustableParams.getARPVector(scene::AdjustableParams::BISTATIC_TX) +
                               delta.getARPVector(scene::AdjustableParams::BISTATIC_TX);
    const Vector3 deltaTxVel = mAdjustableParams.getARPVelocityVector(scene::AdjustableParams::BISTATIC_TX) +
                               delta.getARPVelocityVector(scene::AdjustableParams::BISTATIC_TX);
    const Vector3 deltaRxARP = mAdjustableParams.getARPVector(scene::AdjustableParams::BISTATIC_RX) +
                               delta.getARPVector(scene::AdjustableParams::BISTATIC_RX);
    const Vector3 deltaRxVel = mAdjustableParams.getARPVelocityVector(scene::AdjustableParams::BISTATIC_RX) +
                               delta.getARPVelocityVector(scene::AdjustableParams::BISTATIC_RX);

    double deltaTxSCPCOA = mAdjustableParams[scene::AdjustableParams::TX_TIME_SCP_COA] +
                           delta[scene::AdjustableParams::TX_TIME_SCP_COA];
    double f_Clk_X_SF = mAdjustableParams[scene::AdjustableParams::TX_CLOCK_FREQ_SF] +
                        delta[scene::AdjustableParams::TX_CLOCK_FREQ_SF];
    double deltaRxSCPCOA = mAdjustableParams[scene::AdjustableParams::RX_TIME_SCP_COA] +
                           delta[scene::AdjustableParams::RX_TIME_SCP_COA];
    double f_Clk_R_SF = mAdjustableParams[scene::AdjustableParams::RX_CLOCK_FREQ_SF] +
                        delta[scene::AdjustableParams::RX_CLOCK_FREQ_SF];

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
    // 1. Compute scalar time
    tCOA = mTimeCOAPoly(imageGridPoint.row, imageGridPoint.col);

    return computeAPCPosVel(tCOA, txCOA, rxCOA, grpCOA, txPosCOA, txVelCOA, rxPosCOA, rxVelCOA);
}

void ProjectionModel::computeAPCPosVel(
    const double& tCOA,
    double& txCOA,
    double& rxCOA,
    Vector3& grpCOA,
    Vector3& txPosCOA,
    Vector3& txVelCOA,
    Vector3& rxPosCOA,
    Vector3& rxVelCOA) const
{
    // (1) Compute GRP position at time localTCOA
    grpCOA = mGRPPoly(tCOA);

    // (2) Compute the transmit time txCOA
    Vector3 x0 = mTxPoly(tCOA);
    double rX0 = (x0 - grpCOA).norm();
    txCOA = tCOA - (rX0 / math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC);

    // (3) Compute transmit APC position and velocity at time localTxCOA
    txPosCOA = mTxPoly(txCOA);
    txVelCOA = mTxVelPoly(txCOA);

    // (4) Compute the receive time rxCOA
    Vector3 r0 = mRxPoly(tCOA);
    double rR0 = (r0 - grpCOA).norm();
    rxCOA = tCOA + (rR0 / math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC);

    // (5) Compute receive APC position and velocity at time localTrCOA
    rxPosCOA = mRxPoly(rxCOA);
    rxVelCOA = mRxVelPoly(rxCOA);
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
    bPPT = 0.5 * (uTxPT + uRxPT);
    bPDotPT = 0.5 * (uTxDotPT + uRxDotPT);
    uSPNPT = static_cast<double>(mLookDir) * math::linear::cross(bPPT, bPDotPT);
    uSPNPT.normalize();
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

    // (1) Compute range, range rate, unit vector, and unit vector derivative for transmit APC
    Vector3 rTxVec = txPosCOA - pt;
    double rTxPT = rTxVec.norm();
    Vector3 uTxPT = rTxVec / rTxPT;
    double rdotTxPT = txVelCOA.dot(uTxPT);
    //Vector3 uTxDotPT = (txVelCOA - (rdotTxPT * uTxPT)) / rTxPT;

    // (2) Compute range, range rate, unit vector, and unit vector derivative for receive APC
    Vector3 rRxVec = rxPosCOA - pt;
    double rRxPT = rRxVec.norm();
    Vector3 uRxPT = rRxVec / rRxPT;
    double rdotRxPT = rxVelCOA.dot(uRxPT);
    //Vector3 uRxDotPT = (rxVelCOA - (rdotRxPT * uRxPT)) / rRxPT;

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
    RRdot_GPXY(0, 0) = -bpPt.dot(computedUGX);
    RRdot_GPXY(0, 1) = 0.0;
    RRdot_GPXY(1, 0) = -bpDotPt.dot(computedUGX);
    RRdot_GPXY(1, 1) = -bpDotPt.dot(computedUGY);

    // (5) Compute the inverse matrix M_RRdot_GPXY = (M_GPXY_RRdot)^-1
    // explicitly compute the inverse
    double det = (RRdot_GPXY(0, 0) * RRdot_GPXY(1, 1)) - (RRdot_GPXY(0, 1) * RRdot_GPXY(1, 0));
    if (std::abs(det) > 1e-14)
    {
        GPXY_RRdot(0, 0) =  RRdot_GPXY(1, 1) / det;
        GPXY_RRdot(0, 1) = -RRdot_GPXY(0, 1) / det;
        GPXY_RRdot(1, 0) = -RRdot_GPXY(1, 0) / det;
        GPXY_RRdot(1, 1) =  RRdot_GPXY(0, 0) / det;
    }
    else
    {
        // Fallback / zero matrix if singular
        for (int r = 0; r < 2; ++r)
        {
            for (int c = 0; c < 2; ++c)
            {
                GPXY_RRdot(r, c) = 0.0;
            }
        }
    }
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
    Vector3 uUPSCP = Utilities::computeETPNormal(mSCP);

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
        // from section 5.3.1 (Vol 3. pg 64)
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
        double deltaGX = mGPXY_RRdot(0, 0) * deltaR + mGPXY_RRdot(0, 1) * deltaRdot;
        double deltaGY = mGPXY_RRdot(1, 0) * deltaR + mGPXY_RRdot(1, 1) * deltaRdot;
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
    const types::RowCol<double>& /*imageGridPoint*/, double /*delta*/) const
{
    throw except::NotImplementedException();
}

math::linear::MatrixMxN<2, 16> ProjectionModel::sceneToImageSensorPartials(
        const Vector3& scenePoint,
        const types::RowCol<double>& /*imageGridPoint*/,
        double /*delta*/) const
{
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(scenePoint);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(scenePoint);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(scenePoint);

    // (1) Form the 2 x 16 sensitivity matrix M_APOXRR_Rdot. ( Vol 3 pg 148 )
    // [ M_XPVRRdot (2x6) | M_XTFRRdot (2x2) | M_RPVRRdot (2x6) | M_RTFRRdot (2x2) ]
    math::linear::MatrixMxN<2, 16> m_rrdot_apoxr(0.);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_Xmt, 0, 0);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_VXmt, 0, 3);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_XTF, 0, 6);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_Rcv, 0, 8);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_VRcv, 0, 11);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_RTF, 0, 14);

    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    MatrixMxN<2, 2> m_il_spxy = ilMats.m_IL_SPXY;
    MatrixMxN<2, 16> partials = m_il_spxy * M_RGAZ_RRdot * m_rrdot_apoxr;

    return partials;
}

math::linear::MatrixMxN<2, 16> ProjectionModel::sceneToImageSensorPartials(
        const Vector3& scenePoint,
        double delta) const
{
    const types::RowCol<double> imagePt = sceneToImage(scenePoint);
    return sceneToImageSensorPartials(scenePoint, imagePt, delta);
}

math::linear::MatrixMxN<2, 2> ProjectionModel::getUnmodeledErrorCovariance(
    const types::RowCol<double>& /*imageGridPoint*/) const
{
    return {};
}

SlantPlaneSensitivityMatrices ProjectionModel::computeSlantPlaneSensitivityMatrices(
        const Vector3& pt0) const
{
    // Default u_gpn0 is the Earth Tangent Plane (ETP) normal at the SCP
    Vector3 uGPN_ETP = Utilities::computeETPNormal(pt0);

    return computeSlantPlaneSensitivityMatrices(pt0, uGPN_ETP);
}

// 11.3 Slant Plane Sensitivity Matrices (Vol 3. pg 113)
SlantPlaneSensitivityMatrices ProjectionModel::computeSlantPlaneSensitivityMatrices(
    const Vector3& pt0,
    const Vector3& u_gpn0) const
{
    // Get the image location (RowCol) corresponding to pt0
    // 11.1 Image/Scene Pair Projection Parameters (Vol 3. pg 108)
    Vector3 bPPT, bPDotPT, uSPNPT;
    double rAvgCOA, rDotAvgCOA;
    Vector3 grpCOA;
    Vector3 txPosCOA, txVelCOA;
    Vector3 rxPosCOA, rxVelCOA;
    double tCOA, txCOA, rxCOA;

    // Get the APC positions/velocities for this image grid point
    // coa positions and velocities. Section 2.5 (Vol 3. pg 30)
    types::RowCol<double> il0 = sceneToImage(pt0);
    computeAPCPosVel(il0,
                     tCOA,
                     txCOA,
                     rxCOA,
                     grpCOA,
                     txPosCOA,
                     txVelCOA,
                     rxPosCOA,
                     rxVelCOA);

    computePTRRdotParamsFromDoc(pt0,
                                txPosCOA,
                                txVelCOA,
                                rxPosCOA,
                                rxVelCOA,
                                bPPT,
                                bPDotPT,
                                uSPNPT,
                                rAvgCOA,
                                rDotAvgCOA);

    return scene::ProjectionModel::computeSlantPlaneSensitivityMatrices(pt0, bPPT, bPDotPT, u_gpn0);
}


// 11.4 Image Location Sensitivity Matrices overload 1 (Vol 3 pg. 116)
ImageLocationSensitivityMatrices ProjectionModel::computeImageLocationSensitivityMatrices(
    const Vector3& pt0) const
{
    Vector3 uGPN_ETP = Utilities::computeETPNormal(pt0);

    return computeImageLocationSensitivityMatrices(pt0, uGPN_ETP);
}

// 11.4 Image Location Sensitivity Matrices overload 2 (Vol 3 pg. 116)
ImageLocationSensitivityMatrices ProjectionModel::computeImageLocationSensitivityMatrices(
    const Vector3& pt0,
    const Vector3& u_gpn0) const
{
    // TODO: IPDD recommends using the sample spacing
    const double Row_SS = 1.0;
    const double Col_SS = 1.0;

    // Get base image location corresponding to pt0
    types::RowCol<double> il0 = sceneToImage(pt0);

    // 11.4.1 Compute IL1x and IL1y (Vol 3. pg 117)
    // Select increments in row and column coordinates (pg. 117 "suggested value:")
    double delta_xrow = std::min(1.0, Row_SS);
    double delta_ycol = std::min(1.0, Col_SS);

    // (1) & (2) ---
    types::RowCol<double> il1x = il0;
    il1x.row += delta_xrow;

    types::RowCol<double> il1y = il0;
    il1y.col += delta_ycol;
    // --- (now skip to top of pg. 120)

    // (1) Compute the bistatic COA projection set for image location IL10.
    // Apply APOs if available and if applied to the COA projection set for IL0.
    double tCOA_0, txCOA_0, rxCOA_0;
    Vector3 grpCOA_0;
    Vector3 xmt_0COA, vxmt_0COA, rcv_0COA, vrcv_0COA;
    // 2.5 (Vol 3. pg 30)
    computeAPCPosVel(il0, tCOA_0, txCOA_0, rxCOA_0, grpCOA_0,
                     xmt_0COA, vxmt_0COA, rcv_0COA, vrcv_0COA);

    double rAvgCOA_0, rDotAvgCOA_0;

    // (1) Apply APOs if available and if applied to the COA projection set for IL0. (Vol 3. pg 120)
    computeContour(il0, &rAvgCOA_0, &rDotAvgCOA_0);
    imageToSceneAdjustment(getBlankParameters(),
                           tCOA_0, txCOA_0, rxCOA_0,
                           rAvgCOA_0, rDotAvgCOA_0,
                           xmt_0COA, vxmt_0COA, rcv_0COA, vrcv_0COA);

    // 11.4.3 Collect Type = Bistatic (Vol 3. pg 120)
    // (1) Compute the bistatic COA projection set for image location IL1x.
    // Apply APOs if available and if applied to the COA projection set for IL0.
    double tCOA_1x, txCOA_1x, rxCOA_1x;
    Vector3 grpCOA_1x;
    Vector3 xmt_1xCOA, vxmt_1xCOA, rcv_1xCOA, vrcv_1xCOA;
    computeAPCPosVel(il1x, tCOA_1x, txCOA_1x, rxCOA_1x, grpCOA_1x,
                     xmt_1xCOA, vxmt_1xCOA, rcv_1xCOA, vrcv_1xCOA);
    double rAvgCOA_1x, rDotAvgCOA_1x;

    computeContour(il1x, &rAvgCOA_1x, &rDotAvgCOA_1x);
    imageToSceneAdjustment(getBlankParameters(),
                           tCOA_1x, txCOA_1x, rxCOA_1x,
                           rAvgCOA_1x, rDotAvgCOA_1x,
                           xmt_1xCOA, vxmt_1xCOA, rcv_1xCOA, vrcv_1xCOA);

    // (2) Compute the change in APC COA positions and velocities for image
    // location IL1x relative to IL0.
    Vector3 delta_xmt_1xcoa = xmt_1xCOA - xmt_0COA;
    Vector3 delta_vxmt_1xcoa = vxmt_1xCOA - vxmt_0COA;
    Vector3 delta_rcv_1xcoa = rcv_1xCOA - rcv_0COA;
    Vector3 delta_vrcv_1xcoa = vrcv_1xCOA - vrcv_0COA;

    // (3) Compute the effective change in average range and average range rate
    // for the IL1x projection contour relative the IL0 projection contour.
    Vector3 uXmt = (xmt_0COA - pt0);
    uXmt.normalize();
    Vector3 uRcv = (rcv_0COA - pt0);
    uRcv.normalize();
    Vector3 uXmtDot = vxmt_0COA;
    uXmtDot.normalize();
    Vector3 uRcvDot = vrcv_0COA;
    uRcvDot.normalize();

    double delta_r_avg_1x = (rAvgCOA_1x - rAvgCOA_0)
                            - 0.5 * (delta_xmt_1xcoa.dot(uXmt) + delta_rcv_1xcoa.dot(uRcv));

    double delta_rdot_avg_1x = (rDotAvgCOA_1x - rDotAvgCOA_0)
                             - 0.5 * (delta_xmt_1xcoa.dot(uXmtDot) + delta_vxmt_1xcoa.dot(uXmt))
                             - 0.5 * (delta_rcv_1xcoa.dot(uRcvDot) + delta_vrcv_1xcoa.dot(uRcv));

    // (4) Compute the bistatic COA projection set for image location IL1y.
    // Apply APOs if available and if applied to the COA projection set for IL0.
    double tCOA_1y, txCOA_1y, rxCOA_1y;
    Vector3 grpCOA_1y;
    Vector3 xmt_1yCOA, vxmt_1yCOA, rcv_1yCOA, vrcv_1yCOA;
    computeAPCPosVel(il1y, tCOA_1y, txCOA_1y, rxCOA_1y, grpCOA_1y,
                     xmt_1yCOA, vxmt_1yCOA, rcv_1yCOA, vrcv_1yCOA);
    double rAvgCOA_1y, rDotAvgCOA_1y;

    computeContour(il1y, &rAvgCOA_1y, &rDotAvgCOA_1y);
    imageToSceneAdjustment(getBlankParameters(),
                           tCOA_1y, txCOA_1y, rxCOA_1y,
                           rAvgCOA_1y, rDotAvgCOA_1y,
                           xmt_1yCOA, vxmt_1yCOA, rcv_1yCOA, vrcv_1yCOA);

    // (5) Compute the change in APC COA positions and velocities for
    // image location IL1y relative to IL0. (Vol 3 pg. 121)
    Vector3 delta_xmt_1ycoa = xmt_1yCOA - xmt_0COA;
    Vector3 delta_vxmt_1ycoa = vxmt_1yCOA - vxmt_0COA;
    Vector3 delta_rcv_1ycoa = rcv_1yCOA - rcv_0COA;
    Vector3 delta_vrcv_1ycoa = vrcv_1yCOA - vrcv_0COA;

    // (6) Compute the effective change in average range and average range rate
    // for the IL1y projection contour relative the IL0 projection contour.
    double delta_r_avg_1y = (rAvgCOA_1y - rAvgCOA_0)
                            - 0.5 * (delta_xmt_1ycoa.dot(uXmt) + delta_rcv_1ycoa.dot(uRcv));

    double delta_rdot_avg_1y = (rDotAvgCOA_1y - rDotAvgCOA_0)
                             - 0.5 * (delta_xmt_1ycoa.dot(uXmtDot) + delta_vxmt_1ycoa.dot(uXmt))
                             - 0.5 * (delta_rcv_1ycoa.dot(uRcvDot) + delta_vrcv_1ycoa.dot(uRcv));

    // (7) Compute the elements of the matrix M_RRdot_IL as shown below.
    // Matrix M_IL_RRdot is computed as by taking the inverse.
    math::linear::MatrixMxN<2, 2> m_RRdot_IL;
    m_RRdot_IL(0, 0) = delta_r_avg_1x / delta_xrow;
    m_RRdot_IL(0, 1) = delta_r_avg_1y / delta_ycol;
    m_RRdot_IL(1, 0) = delta_rdot_avg_1x / delta_xrow;
    m_RRdot_IL(1, 1) = delta_rdot_avg_1y / delta_ycol;

    // m_IL_RRdot by explicit inverse of m_RRdot_IL
    math::linear::MatrixMxN<2, 2> m_IL_RRdot = math::linear::inverse(m_RRdot_IL);

    // 11.4.4 Image Location & Slant Plane Sensitivity (Vol 3. pg 121)

    // (1) Compute the 2 x 2 matrices that relate changes in image location
    // delta_IL to changes in slant plane projection point delta_SPXY.
    SlantPlaneSensitivityMatrices sp_mats = computeSlantPlaneSensitivityMatrices(pt0, u_gpn0);

    MatrixMxN<2, 2> m_SPXY_IL = sp_mats.m_SPXY_RRdot * m_RRdot_IL;
    MatrixMxN<2, 2> m_IL_SPXY = m_IL_RRdot * sp_mats.m_RRdot_SPXY;

    // (2) Compute the 2 x 2 matrix that relates a change in image location
    // delta_IL to a change in ground plane point delta_GPXY.
    math::linear::MatrixMxN<2, 2> m_GPXY_IL = sp_mats.m_GPXY_SPXY * m_SPXY_IL;

    // (3) Compute the 2 x 3 matrix that relates a change in scene point
    // position delta_PT to a change in image location delta_IL.
    math::linear::MatrixMxN<2, 3> m_IL_PT = m_IL_SPXY * sp_mats.m_SPXY_PT;

    return scene::ImageLocationSensitivityMatrices{
        m_IL_PT,
        m_GPXY_IL,
        m_SPXY_IL,
        m_IL_SPXY,
        m_RRdot_IL,
        m_IL_RRdot,
    };
}

// 11.5 Position/Velocity/Timing Sensitivity Matrices
// 11.5.2 Bistatic P/V/T Matrices (Vol 3 pg. 124)
PVTSensitivityMatrices
ProjectionModel::computePVTSensitivityMatrices(const Vector3& pt0) const
{
    // 1. Get base parameters, image location, and projection sets for pt0
    types::RowCol<double> il0 = sceneToImage(pt0);

    double tCOA_0, txCOA_0, rxCOA_0;
    Vector3 grpCOA_0;
    Vector3 xmt_0COA, vxmt_0COA, rcv_0COA, vrcv_0COA;
    computeAPCPosVel(il0, tCOA_0, txCOA_0, rxCOA_0, grpCOA_0,
                     xmt_0COA, vxmt_0COA, rcv_0COA, vrcv_0COA);

    Vector3 bPPT_0, bPDotPT_0, uSPNPT_0;
    double rAvgCOA_0, rDotAvgCOA_0;
    computePTRRdotParamsFromDoc(pt0, xmt_0COA, vxmt_0COA, rcv_0COA, vrcv_0COA,
                                bPPT_0, bPDotPT_0, uSPNPT_0, rAvgCOA_0, rDotAvgCOA_0);

    // 11.2 Projection Geometry Parameters
    // 11.2.2 Collect Type = Bistatic (Vol 3. pg 110)
    // (1) & (2), This is a detour to compute variables. --------------------
    double r_xmt_0coa = (xmt_0COA - pt0).norm();
    double r_rcv_0coa = (rcv_0COA - pt0).norm();

    Vector3 uXmt = (xmt_0COA - pt0) / r_xmt_0coa;
    Vector3 uRcv = (rcv_0COA - pt0) / r_rcv_0coa;

    double rdot_xmt_0coa = vxmt_0COA.dot(uXmt);
    double rdot_rcv_0coa = vrcv_0COA.dot(uRcv);

    Vector3 uXmtDot = (vxmt_0COA - uXmt * rdot_xmt_0coa) / r_xmt_0coa;
    Vector3 uRcvDot = (vrcv_0COA - uRcv * rdot_rcv_0coa) / r_rcv_0coa;

    Vector3 axmt_0coa = mTxVelPoly.derivative()(txCOA_0);
    Vector3 arcv_0coa = mRxVelPoly.derivative()(txCOA_0);

    double rddot_xmt_0coa = axmt_0coa.dot(uXmt) + (vxmt_0COA.normSq() - rdot_xmt_0coa * rdot_xmt_0coa) / r_xmt_0coa;
    double rddot_rcv_0coa = arcv_0coa.dot(uRcv) + (vrcv_0COA.normSq() - rdot_rcv_0coa * rdot_rcv_0coa) / r_rcv_0coa;

    double t_SCP_COA = computeImageTime({0., 0.});
    double delta_tx_il0_coa = txCOA_0 - t_SCP_COA;
    double delta_tr_il0_coa = rxCOA_0 - t_SCP_COA;

    // (3) Bistatic pointing vector and its time derivative (Vol 3. pg 111)
    //Vector3 bP = 0.5 * (uXmt + uRcv);
    //Vector3 bPDot = 0.5 * (uXmtDot + uRcvDot);

    // (4) M_RRdot_XTF (2x2)
    double c = math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC;
    double trtx_0 = (c + rdot_xmt_0coa) / (c - rdot_rcv_0coa);
    double trtxdot_0 = (1.0 / c) * (rddot_xmt_0coa + rddot_rcv_0coa);

    // The detour is over ---------------------------------------------------
    // (1) M_RRdot_delta_Xmt (2x3) (Vol 3 pg. 125)
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_Xmt;
    assign_row(m_RRdot_delta_Xmt, 0, -0.5 * uXmt);
    assign_row(m_RRdot_delta_Xmt, 1, -0.5 * uXmtDot);

    // (2) M_RRdot_delta_VXmt (2x3)
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_VXmt;
    assign_row(m_RRdot_delta_VXmt, 0, -0.5 * uXmt * delta_tx_il0_coa);
    assign_row(m_RRdot_delta_VXmt, 1, -0.5 * (uXmt + uXmtDot * delta_tx_il0_coa));

    // (3) M_RRdot_delta_VXmt (2x3)
    math::linear::MatrixMxN<2, 2> m_RRdot_XTF;
    m_RRdot_XTF(0, 0) = (c / 2.0) * (-trtx_0);
    m_RRdot_XTF(0, 1) = (c / 2.0) * delta_tx_il0_coa;
    m_RRdot_XTF(1, 0) = (c / 2.0) * (-trtxdot_0);
    m_RRdot_XTF(1, 1) = (c / 2.0) * 1.0;

    // (4) M_RRdot_delta_Rcv (2x3)
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_Rcv;
    assign_row(m_RRdot_delta_Rcv, 0, -0.5 * uRcv);
    assign_row(m_RRdot_delta_Rcv, 1, -0.5 * uRcvDot);

    // (5) M_RRdot_delta_VRcv (2x3)
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_VRcv;
    assign_row(m_RRdot_delta_VRcv, 0, -0.5 * uRcv * delta_tr_il0_coa);
    assign_row(m_RRdot_delta_VRcv, 1, -0.5 * (uRcv + uRcvDot * delta_tr_il0_coa));

    // (6) M_RRdot_RTF (2x2)
    math::linear::MatrixMxN<2, 2> m_RRdot_RTF;
    m_RRdot_RTF(0, 0) = (c / 2.0) * 1.0;
    m_RRdot_RTF(0, 1) = (c / 2.0) * (-delta_tr_il0_coa);
    m_RRdot_RTF(1, 0) = (c / 2.0) * 0.0;
    m_RRdot_RTF(1, 1) = (c / 2.0) * (-1.0);

    return PVTSensitivityMatrices{
        m_RRdot_delta_Xmt,
        m_RRdot_delta_VXmt,
        m_RRdot_XTF,
        m_RRdot_delta_Rcv,
        m_RRdot_delta_VRcv,
        m_RRdot_RTF
    };
}

void ProjectionModel::populateUniformErrorModel()
{
    mUniformErrorCovariance.scale(0.);
    mUniformUnmodeledIL.scale(0.);
    mUniformUnmodeledRRdot.scale(0.);

    if (mErrors.mBistaticApoErrorCovar.normSq() != 0.)
    {
        mUniformErrorCovariance = mErrors.mBistaticApoErrorCovar;
    }
    else if (mErrors.mBistaticCompositeApoErrorCovar.normSq() != 0.)
    {
        mUniformUnmodeledRRdot = mErrors.mBistaticCompositeApoErrorCovar;
    }
    else if (mErrors.mBistaticSensorErrorCovar.normSq() != 0.)
    {
        // Need position and velocity vectors at tSCPCOA for rotation matrices
        // Section 2.5 (Vol 3. pg 30)
        Vector3 grpCOA;
        Vector3 txPosCOA, txVelCOA;
        Vector3 rxPosCOA, rxVelCOA;
        double tCOA, txCOA, rxCOA;
        types::RowCol<double> imagePt = sceneToImage(mSCP);
        computeAPCPosVel(imagePt, tCOA, txCOA, rxCOA, grpCOA,
                        txPosCOA, txVelCOA, rxPosCOA, rxVelCOA);

        // (1) & (2): Get ECEF Position/Velocity transformation matrices for Transmit and Receive APCs (Vol 3. pg 145)
        math::linear::MatrixMxN<6, 6> t_ecef_xif = computeEcefPvTransformation(txPosCOA, txVelCOA, mErrors.mTxFrameType);
        math::linear::MatrixMxN<6, 6> t_ecef_rif = computeEcefPvTransformation(rxPosCOA, rxVelCOA, mErrors.mRcvFrameType);

        // Extract blocks from mBistaticSensorErrorCovar (16x16)
        // Top-left 6x6: Tx PV, Bottom-right 6x6 of PV block: Rcv PV, Off-diagonal: Cross-covariance

        // This was kept as a single block to mimic the monostatic 7x7.  Maybe it was not a good idea.
        math::linear::MatrixMxN<6, 6> c_xif_xpv;
        math::linear::MatrixMxN<6, 6> c_rif_rpv;
        math::linear::MatrixMxN<6, 6> cc_xif_rif_xpv_rpv;

        for (int i = 0; i < 6; ++i)
        {
            for (int j = 0; j < 6; ++j)
            {
                c_xif_xpv(i, j) = mErrors.mBistaticSensorErrorCovar(i, j);
                c_rif_rpv(i, j) = mErrors.mBistaticSensorErrorCovar(i + 8, j + 8);
                cc_xif_rif_xpv_rpv(i, j) = mErrors.mBistaticSensorErrorCovar(i, j + 8);
            }
        }

        // Transform to ECEF frame
        math::linear::MatrixMxN<6, 6> c_ecef_xpv = t_ecef_xif * c_xif_xpv * t_ecef_xif.transpose();
        math::linear::MatrixMxN<6, 6> c_ecef_rpv = t_ecef_rif * c_rif_rpv * t_ecef_rif.transpose();

        // (3) The cross covariance for the transmit APC position and velocity error delta_XPV_XIF
        // and the receive position and velocity error delta_RPV_RIF
        math::linear::MatrixMxN<6, 6> cc_ecef_xpv_rpv = t_ecef_xif * cc_xif_rif_xpv_rpv * t_ecef_rif.transpose();

        mUniformErrorCovariance.addInPlace(c_ecef_xpv, 0, 0);
        mUniformErrorCovariance.addInPlace(cc_ecef_xpv_rpv, 0, 8);
        mUniformErrorCovariance.addInPlace(cc_ecef_xpv_rpv.transpose(), 8, 0);
        mUniformErrorCovariance.addInPlace(c_ecef_rpv, 8, 8);

        // Copy time/freq covariances back into new matrix
        for (int i = 0; i < 2; ++i)
        {
            for (int j = 0; j < 2; ++j)
            {
                mUniformErrorCovariance(6 + i, 6 + j) = mErrors.mBistaticSensorErrorCovar(6 + i, 6 + j);
                mUniformErrorCovariance(14 + i, 14 + j) = mErrors.mBistaticSensorErrorCovar(14 + i, 14 + j);
                mUniformErrorCovariance(6 + i, 14 + j) = mErrors.mBistaticSensorErrorCovar(6 + i, 14 + j);
                mUniformErrorCovariance(14 + i, 6 + j) = mErrors.mBistaticSensorErrorCovar(14 + i, 6 + j);
            }
        }

        // (9) The contribution to composite error due to errors in the atmospheric delay estimates
        math::linear::MatrixMxN<2, 2> m_rrdot_atm(0.);
        m_rrdot_atm(0, 0) = -math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.0;
        m_rrdot_atm(0, 1) = -math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.0;
        math::linear::MatrixMxN<2, 2> c_atm_rrdot = m_rrdot_atm * mErrors.mBistaticAtmosphericErrorCovar * m_rrdot_atm.transpose();

        mUniformUnmodeledIL = mErrors.mUnmodeledErrorCovar;

        mUniformUnmodeledRRdot = c_atm_rrdot;
    }
    else if (mErrors.mBistaticCompositeErrorCovar.normSq() != 0.)
    {
        mUniformUnmodeledRRdot = mErrors.mBistaticCompositeErrorCovar;
    }
    else
    {
        // If no covariance matrix is available due to lack of error statistics,
        // use nominal values.  This will allow the adjustable parameters to
        // still be set and used.

        // TODO: revisit these defaults
        constexpr double varPos = 10.0;
        constexpr double varVel = 0.1;
        constexpr double varTime = 1e-16;
        constexpr double varClkSf = 1e-16;

        mUniformErrorCovariance[0][0] = varPos;
        mUniformErrorCovariance[1][1] = varPos;
        mUniformErrorCovariance[2][2] = varPos;
        mUniformErrorCovariance[3][3] = varVel;
        mUniformErrorCovariance[4][4] = varVel;
        mUniformErrorCovariance[5][5] = varVel;

        mUniformErrorCovariance[6][6] = varTime;
        mUniformErrorCovariance[7][7] = varClkSf;

        mUniformErrorCovariance[8][8] = varPos;
        mUniformErrorCovariance[9][9] = varPos;
        mUniformErrorCovariance[10][10] = varPos;
        mUniformErrorCovariance[11][11] = varVel;
        mUniformErrorCovariance[12][12] = varVel;
        mUniformErrorCovariance[13][13] = varVel;

        mUniformErrorCovariance[14][14] = varTime;
        mUniformErrorCovariance[15][15] = varClkSf;
    }

    // The uniform component matrix is now populated from some error source.  If
    // there are impossible or invalid values, set them to something very small
    // that should not increase the final error result by much.
    for (size_t ii = 0; ii < 16; ii++)
    {
        if (mUniformErrorCovariance[ii][ii] <= 0.)
        {
            if (ii == 6 || ii == 7 || ii == 14 || ii == 15)
            {
                mUniformErrorCovariance[ii][ii] = 1e-24;
            }
            else
            {
                mUniformErrorCovariance[ii][ii] = 1e-12;
            }
        }
    }
}

double ProjectionModel::getUniformModelCovarianceValue(size_t index1, size_t index2) const
{
    return mUniformErrorCovariance(index1, index2);
}

void ProjectionModel::setUniformModelCovarianceValue(size_t index1, size_t index2, double value)
{
    mUniformErrorCovariance(index1, index2) = value;
}

MatrixMxN<2, 2> ProjectionModel::uniformModeledError(const Vector3& il0) const
{
    // (1) Form the 2 x 16 sensitivity matrix M_APOXRR_Rdot. ( Vol 3 pg 148 )
    // [ M_XPVRRdot (2x6) | M_XTFRRdot (2x2) | M_RPVRRdot (2x6) | M_RTFRRdot (2x2) ]
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);

    math::linear::MatrixMxN<2, 16> m_rrdot_apoxr(0.);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_Xmt, 0, 0);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_VXmt, 0, 3);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_XTF, 0, 6);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_Rcv, 0, 8);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_VRcv, 0, 11);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_RTF, 0, 14);

    // (2) The composite error due to an error in bistatic APOs ( Vol 3 pg 148 )
    math::linear::MatrixMxN<2, 2> c_ilpt_rrdot = m_rrdot_apoxr * mUniformErrorCovariance * m_rrdot_apoxr.transpose();

    // Map to slant plane coordinates using M_RGAZ_RRdot
    math::linear::MatrixMxN<2, 2> m_RGAZ_RRdot = spMats.m_SPXY_RRdot * -1.0;

    // (3) The composite error expressed as a displacement in the COA slant plane
    MatrixMxN<2, 2> c_ilpt_rgaz = m_RGAZ_RRdot * c_ilpt_rrdot * m_RGAZ_RRdot.transpose();

    return c_ilpt_rgaz;
}

MatrixMxN<2, 2> ProjectionModel::uniformUnmodeledError(const Vector3& il0) const
{
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(il0);

    // (10) Unmodeled image error contribution, yes, we also include this!
    MatrixMxN<2, 2> c_ui_rrdot = ilMats.m_RRdot_IL * mUniformUnmodeledIL * ilMats.m_RRdot_IL.transpose();

    MatrixMxN<2, 2> M_RGAZ_RRdot = -spMats.m_SPXY_RRdot;
    MatrixMxN<2, 2> C_ILPT_RGAZ = M_RGAZ_RRdot * (c_ui_rrdot + mUniformUnmodeledRRdot) * M_RGAZ_RRdot.transpose();

    return C_ILPT_RGAZ;
}

MatrixMxN<2, 2> ProjectionModel::computeErrorNoApo(const Vector3& il0) const
{
    // Check if bistatic error statistics are populated
    if (mErrors.mBistaticSensorErrorCovar.normSq() == 0.0 &&
        mErrors.mBistaticAtmosphericErrorCovar.normSq() == 0.0)
    {
        // Fall back to unmodeled composite error if component stats are absent
        return computeCompositeErrorNoApo(il0);
    }

    return computeComponentErrorNoApo(il0);
}

// 12.4.1 APOs Not Applied w/ SCP Composite Statistics  (Vol 3 pg 144)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeCompositeErrorNoApo(const Vector3& il0) const
{
    // (3) Form the 2 x 2 matrix used to compute the composite error
    // expressed as a slant plane displacement. (Vol 3 pg 136)
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);
    math::linear::MatrixMxN<2, 2> m_RGAZ_RRdot = spMats.m_SPXY_RRdot * -1.0;

    MatrixMxN<2, 2> c_ilpt_rgaz = m_RGAZ_RRdot * mErrors.mBistaticCompositeErrorCovar * m_RGAZ_RRdot.transpose();

    return c_ilpt_rgaz;
}

// 12.4.2 APOs Not Applied w/ SCP Component Statistics  (Vol 3 pg 144)
// For an image/scene pair for which APOs have not been applied and for which
// bistatic component error statistics are provided, compute the composite error
// covariance from the component error statistics provided. Also include the
// contribution from unmodeled image error.
math::linear::MatrixMxN<2, 2> ProjectionModel::computeComponentErrorNoApo(const Vector3& il0) const
{
    // REMEMBER: Matrix notation is [m,c]_{SUPERSCRIPT}_{SUBSCRIPT}.

    // Need position and velocity vectors at tSCPCOA for rotation matrices
    // Section 2.5 (Vol 3. pg 30)
    Vector3 grpCOA;
    Vector3 txPosCOA, txVelCOA;
    Vector3 rxPosCOA, rxVelCOA;
    double tCOA, txCOA, rxCOA;
    types::RowCol<double> imagePt = sceneToImage(mSCP);
    computeAPCPosVel(imagePt, tCOA, txCOA, rxCOA, grpCOA,
                     txPosCOA, txVelCOA, rxPosCOA, rxVelCOA);

    // (1) & (2): Get ECEF Position/Velocity transformation matrices for Transmit and Receive APCs (Vol 3. pg 145)
    math::linear::MatrixMxN<6, 6> t_ecef_xif = computeEcefPvTransformation(txPosCOA, txVelCOA, mErrors.mTxFrameType);
    math::linear::MatrixMxN<6, 6> t_ecef_rif = computeEcefPvTransformation(rxPosCOA, rxVelCOA, mErrors.mRcvFrameType);

    // Extract blocks from mBistaticSensorErrorCovar (16x16) which is laid out like this:
    // [tx P/V 6x6]   [zeros 6x2]          [P/V xcov 6x6] [zeros 6x2]
    // [zeros 2x6]    [tx time/freq 2x2]   [zeros 2x6]    [time/freq xcov 2x2]
    // [P/V xcov 6x6] [zeros 6x2]          [rcv P/V 6x6]  [zeros 6x2]
    // [zeros 2x6]    [time/freq xcov 2x2] [zeros 2x6]    [rcv time/freq 2x2]
    math::linear::MatrixMxN<6, 6> c_xif_xpv;
    math::linear::MatrixMxN<6, 6> c_rif_rpv;
    math::linear::MatrixMxN<6, 6> cc_xif_rif_xpv_rpv;

    for (int i = 0; i < 6; ++i)
    {
        for (int j = 0; j < 6; ++j)
        {
            c_xif_xpv(i, j) = mErrors.mBistaticSensorErrorCovar(i, j);
            c_rif_rpv(i, j) = mErrors.mBistaticSensorErrorCovar(i + 8, j + 8);
            cc_xif_rif_xpv_rpv(i, j) = mErrors.mBistaticSensorErrorCovar(i, j + 8);
        }
    }

    // Transform to ECEF frame
    math::linear::MatrixMxN<6, 6> c_ecef_xpv = t_ecef_xif * c_xif_xpv * t_ecef_xif.transpose();
    math::linear::MatrixMxN<6, 6> c_ecef_rpv = t_ecef_rif * c_rif_rpv * t_ecef_rif.transpose();

    // (3) The cross covariance for the transmit APC position and velocity error delta_XPV_XIF
    // and the receive position and velocity error delta_RPV_RIF
    math::linear::MatrixMxN<6, 6> cc_ecef_xpv_rpv = t_ecef_xif * cc_xif_rif_xpv_rpv * t_ecef_rif.transpose();

    // (4) The joint transmit/receive position and velocity error vector... 12x12 cov matrix
    math::linear::MatrixMxN<12, 12> c_ecef_xpv_rpv(0.);
    c_ecef_xpv_rpv.addInPlace(c_ecef_xpv, 0, 0);
    c_ecef_xpv_rpv.addInPlace(cc_ecef_xpv_rpv, 0, 6);
    c_ecef_xpv_rpv.addInPlace(cc_ecef_xpv_rpv.transpose(), 6, 0);
    c_ecef_xpv_rpv.addInPlace(c_ecef_rpv, 6, 6);

    // (5) Form the 2 x 12 sensitivity matrix m_rrdot_xpv_rpv. (Vol 3. pg 145 bottom)
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);
    ImageLocationSensitivityMatrices ilMats = computeImageLocationSensitivityMatrices(il0);

    // Construct m_rrdot_xpv [2 x 6] from transmitter position & velocity blocks [2 x 3] | [2 x 3]
    // See 12.2.3 (1), (Vol 3 pg 138)
    math::linear::MatrixMxN<2, 6> m_rrdot_xpv(0.);
    m_rrdot_xpv.addInPlace(pvtMats.m_RRdot_delta_Xmt, 0, 0);
    m_rrdot_xpv.addInPlace(pvtMats.m_RRdot_delta_VXmt, 0, 3);

    // Construct m_rrdot_rpv [2 x 6] from receiver position & velocity blocks [2 x 3] | [2 x 3]
    // See 12.2.3 (2), (Vol 3 pg 138)
    math::linear::MatrixMxN<2, 6> m_rrdot_rpv(0.);
    m_rrdot_rpv.addInPlace(pvtMats.m_RRdot_delta_Rcv, 0, 0);
    m_rrdot_rpv.addInPlace(pvtMats.m_RRdot_delta_VRcv, 0, 3);

    // Concatenate to get 2x12 matrix of eq (5) [m_rrdot_xpv | m_rrdot_rpv]:
    math::linear::MatrixMxN<2, 12> m_rrdot_xpv_rpv(0.);
    m_rrdot_xpv_rpv.addInPlace(m_rrdot_xpv, 0, 0);
    m_rrdot_xpv_rpv.addInPlace(m_rrdot_rpv, 0, 6);

    // (6) The contribution to composite error due to the joint error vector (Vol 3. pg 146)
    math::linear::MatrixMxN<2, 2> c_xpv_rpv_rrdot = m_rrdot_xpv_rpv * c_ecef_xpv_rpv * m_rrdot_xpv_rpv.transpose();

    // (7) & (8) : Time and Frequency error contribution
    // (c_xrtf is stored in indices 12-15 of mBistaticSensorErrorCovar)
    math::linear::MatrixMxN<4, 4> c_xrtf(0.);
    for (int i = 0; i < 2; ++i)
    {
        for (int j = 0; j < 2; ++j)
        {
            c_xrtf(i, j) = mErrors.mBistaticSensorErrorCovar(i + 6, j + 6);
            c_xrtf(i + 2, j + 2) = mErrors.mBistaticSensorErrorCovar(i + 14, j + 14);
            c_xrtf(i, j + 2) = mErrors.mBistaticSensorErrorCovar(i + 6, j + 14);
            c_xrtf(i + 2, j) = mErrors.mBistaticSensorErrorCovar(i + 14, j + 6);
        }
    }

    math::linear::MatrixMxN<2, 4> m_rrdot_xrtf(0.);
    m_rrdot_xrtf.addInPlace(pvtMats.m_RRdot_XTF, 0, 0);
    m_rrdot_xrtf.addInPlace(pvtMats.m_RRdot_RTF, 0, 2);

    // Last equation of (8)
    math::linear::MatrixMxN<2, 2> c_xrtf_rrdot = m_rrdot_xrtf * c_xrtf * m_rrdot_xrtf.transpose();

    // (9) The contribution to composite error due to errors in the atmospheric delay estimates
    math::linear::MatrixMxN<2, 2> m_rrdot_atm(0.);
    m_rrdot_atm(0, 0) = -math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.0;
    m_rrdot_atm(0, 1) = -math::Constants::SPEED_OF_LIGHT_METERS_PER_SEC / 2.0;
    math::linear::MatrixMxN<2, 2> c_atm_rrdot = m_rrdot_atm * mErrors.mBistaticAtmosphericErrorCovar * m_rrdot_atm.transpose();

    // (10) Unmodeled image error contribution, yes, we also include this!
    math::linear::MatrixMxN<2, 2> c_ui_rrdot(0.);
    // Using M_RRdot_IL sensitivity matrix
    c_ui_rrdot = ilMats.m_RRdot_IL * mErrors.mUnmodeledErrorCovar * ilMats.m_RRdot_IL.transpose();

    // (11) The composite error covariance is computed by the sum of the covariances for each of the components.
    math::linear::MatrixMxN<2, 2> c_ilpt_rrdot = c_xpv_rpv_rrdot + c_xrtf_rrdot + c_atm_rrdot + c_ui_rrdot;

    // (12) The composite error expressed as a displacement in the COA slant plane (Vol 3. pg  147)
    math::linear::MatrixMxN<2, 2> m_rgaz_rrdot = spMats.m_SPXY_RRdot * -1.0;
    MatrixMxN<2, 2> c_ilpt_rgaz = m_rgaz_rrdot * c_ilpt_rrdot * m_rgaz_rrdot.transpose();

    return c_ilpt_rgaz;
}

MatrixMxN<2, 2> ProjectionModel::computeErrorApo(const Vector3& il0) const
{
    MatrixMxN<2, 2> componentError = computeComponentErrorApo(il0);

    if (componentError.normSq() != 0)
    {
        return componentError;
    }

    return computeCompositeErrorApo(il0);
}

// 12.4.3 APOs Applied w/ APO Composite Statistics (Vol 3 pg 147)
// Simply grab the covariance
math::linear::MatrixMxN<2, 2> ProjectionModel::computeCompositeErrorApo(const Vector3& il0) const
{
    math::linear::MatrixMxN<2, 2> c_ilpt_rgaz(0.);

    // Check if bistatic composite APO error covariance is populated
    if (mErrors.mBistaticCompositeApoErrorCovar.normSq() == 0.0)
    {
        return c_ilpt_rgaz;
    }

    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);

    // Set the range/range-rate error covariance equal to the composite APO error covariance provided
    math::linear::MatrixMxN<2, 2> c_ilpt_rrdot = mErrors.mBistaticCompositeApoErrorCovar;

    // Map to slant plane coordinates using M_RGAZ_RRdot
    math::linear::MatrixMxN<2, 2> m_RGAZ_RRdot = spMats.m_SPXY_RRdot * -1.0;
    c_ilpt_rgaz = m_RGAZ_RRdot * c_ilpt_rrdot * m_RGAZ_RRdot.transpose();

    return c_ilpt_rgaz;

}

// 12.4.4 APOs Applied w/ APO Component Statistics (Vol 3 pg 147)
// In this function, we apply the covariance of the APOs themselves, which are
// mErrors.mBistaticApoErrorCovar. Do not confuse this with mErrors.mBistaticSensorErrorCovar,
// which is the covariance of the underlying physical sensor model varaibles
// (platform position, velocity, timing errors.)
math::linear::MatrixMxN<2, 2> ProjectionModel::computeComponentErrorApo(const Vector3& il0) const
{
    math::linear::MatrixMxN<2, 2>  c_ilpt_rgaz(0.);

    // Check if bistatic sensor error covariance is populated
    if (mErrors.mBistaticApoErrorCovar.normSq() == 0.0)
    {
        return c_ilpt_rgaz;
    }

    // (1) Form the 2 x 16 sensitivity matrix M_APOXRR_Rdot. ( Vol 3 pg 148 )
    // [ M_XPVRRdot (2x6) | M_XTFRRdot (2x2) | M_RPVRRdot (2x6) | M_RTFRRdot (2x2) ]
    PVTSensitivityMatrices pvtMats = computePVTSensitivityMatrices(il0);
    SlantPlaneSensitivityMatrices spMats = computeSlantPlaneSensitivityMatrices(il0);

    math::linear::MatrixMxN<2, 16> m_rrdot_apoxr(0.);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_Xmt, 0, 0);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_VXmt, 0, 3);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_XTF, 0, 6);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_Rcv, 0, 8);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_delta_VRcv, 0, 11);
    m_rrdot_apoxr.addInPlace(pvtMats.m_RRdot_RTF, 0, 14);

    // Compute range/range-rate error covariance contribution
    // This is the error covariance of the applied APOs, not the pos/vel/timing covariance itself!
    math::linear::MatrixMxN<16, 16> c_apoxr = mErrors.mBistaticApoErrorCovar;

    // (2) The composite error due to an error in bistatic APOs ( Vol 3 pg 148 )
    math::linear::MatrixMxN<2, 2> c_ilpt_rrdot = m_rrdot_apoxr * c_apoxr * m_rrdot_apoxr.transpose();

    // Map to slant plane coordinates using M_RGAZ_RRdot
    math::linear::MatrixMxN<2, 2> m_RGAZ_RRdot = spMats.m_SPXY_RRdot * -1.0;

    // (3) The composite error expressed as a displacement in the COA slant plane
    c_ilpt_rgaz = m_RGAZ_RRdot * c_ilpt_rrdot * m_RGAZ_RRdot.transpose();

    return c_ilpt_rgaz;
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


