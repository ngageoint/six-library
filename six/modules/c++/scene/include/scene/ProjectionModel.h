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
#pragma once
#ifndef __SCENE_PROJECTION_MODEL_H__
#define __SCENE_PROJECTION_MODEL_H__

#include <std/optional>

#include <math/poly/OneD.h>
#include <math/poly/TwoD.h>

#include <scene/Types.h>
#include <scene/GridECEFTransform.h>
#include <scene/AdjustableParams.h>
#include <scene/Errors.h>
#include <scene/Exports.h>

using math::linear::MatrixMxN;

namespace scene
{

// Naming format: m_{SUPERSCRIPT}_{SUBSCRIPT}
// Table 11-2 set (Vol 3 pg 113)
struct SlantPlaneSensitivityMatrices
{
    math::linear::MatrixMxN<2, 3> m_SPXY_PT;
    math::linear::MatrixMxN<2, 2> m_SPXY_GPXY;
    math::linear::MatrixMxN<2, 2> m_GPXY_SPXY;
    math::linear::MatrixMxN<3, 2> m_PT_GPXY;
    math::linear::MatrixMxN<3, 1> m_PT_HAE;
    math::linear::MatrixMxN<2, 2> m_RRdot_SPXY;
    math::linear::MatrixMxN<2, 2> m_SPXY_RRdot;
};

// Table 11-3 set (Vol 3 pg 116)
struct ImageLocationSensitivityMatrices
{
    math::linear::MatrixMxN<2, 3> m_IL_PT;
    math::linear::MatrixMxN<2, 2> m_GPXY_IL;
    math::linear::MatrixMxN<2, 2> m_SPXY_IL;
    math::linear::MatrixMxN<2, 2> m_IL_SPXY;
    math::linear::MatrixMxN<2, 2> m_RRdot_IL;
    math::linear::MatrixMxN<2, 2> m_IL_RRdot;
};


class SIX_SCENE_API ProjectionModel
{
public:
    virtual ~ProjectionModel();

    /*!
     *  Utility function that evaluates the TimeCOAPoly at the
     *  given pixel.
     */
    virtual
    double computeImageTime(const types::RowCol<double> pixel) const = 0;

    /*!
     *  Implements the transform from a plane point to row column
     *  by subtracting of the SCP projecting into row and column
     *  contributions.
     */
    virtual types::RowCol<double>
        computeImageCoordinates(const Vector3& imagePlanePoint) const = 0;

    virtual Vector3
    imageGridToECEF(const types::RowCol<double> gridPt) const = 0;

    /*!
     *  Implements chapter 6 Precise Scene to Image Grid
     *  Projection from SICD Image Projections, 6.1
     *  Scene to Image: Single Scene Point
     *
     *  This method is iterative.  Using a scenePoint, it iteratively
     *  projects this point into an image plane point, and
     *  converting that to a rg/az coord.  These rg/az coords
     *  are used in a IFP algorithm/grid-type specific way to
     *  find the range/range-rate contour (called R/Rdot in the doc).
     *  Finally this is used to perform a projection to the ground plane
     *  and compare with the reference until convergence is reached.
     *
     *  Note that in the document, Scene and Ground are used
     *  interchangeably,
     *  and sometimes even Image and Slant are as well.
     *
     *  \param scenePoint A scene (ground) point in 3-space
     *  \param delta Delta values to apply for the adjustable parameters
     *  \param oTimeCOA [output] An optional ptr to the timeCOA,
     *  which, if nullptr is not set.
     *  \return An continuous surface image point
     *
     */
    virtual
    types::RowCol<double> sceneToImage(const Vector3& scenePoint,
                                       const AdjustableParams& delta,
                                       double* oTimeCOA = nullptr) const;

    // Same as above but with a delta of all 0's
    virtual
    types::RowCol<double> sceneToImage(const Vector3& scenePoint,
                                       double* oTimeCOA = nullptr) const
    {
        return sceneToImage(scenePoint, getBlankParameters(), oTimeCOA);
    }

    /*!
     *  Implements (Slant plane) Image to Scene (Ground plane)
     *  projection using computerContour and contourToGroundPlane
     *
     *  \param imageGridPoint A point in the image surface (continuous)
     *  \param A ground plane reference point
     *  \param groundPlaneNormal A parameter which could just be the
     *  normalized ground plane reference point
     *  \param delta Delta values to apply for the adjustable parameters
     *  \param oTimeCOA [output] optional evaluation of TimeCOAPoly at
     *                  imageGridPoint.row, imageGridPoint.col
     *  \return A scene (ground) point in 3 space
     */
    virtual
    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         const Vector3& groundRefPoint,
                         const Vector3& groundPlaneNormal,
                         const AdjustableParams& delta,
                         double* oTimeCOA = nullptr) const = 0;

    // Same as above but with a delta of all 0's
    virtual
    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         const Vector3& groundRefPoint,
                         const Vector3& groundPlaneNormal,
                         double* oTimeCOA = nullptr) const
    {
        return imageToScene(imageGridPoint,
                            groundRefPoint,
                            groundPlaneNormal,
                            getBlankParameters(),
                            oTimeCOA);
    }

    /*!
     * Implements chapter 9 Precise R/Rdot To Constant HAE Surface Projection
     * from SICD Image Projections, 9.1 Constant Height Surface & Surface
     * Normal
     *
     * This method is iterative.  It computes the R/Rdot projection to one
     * or more ground planes that are tangent to the constant height surface.
     * Each ground plane projection point computed is slightly above the
     * constant HAE surface.  The final surface position is computed by
     * projecting from the final ground plane projection point down to the
     * HAE surface
     *
     *  \param imageGridPoint A point (meters) in the image surface
     *  (continuous)
     *  \param height Surface height (meters) above the WGS-84 reference
     *  ellipsoid
     *  \param delta Delta values to apply for the adjustable parameters
     *  \param heightThreshold Height threshold (meters) for convergence of
     *  iterative projection sequence.  Must be positive.  Default value will
     *  yield highly accurate projection results, including for very short
     *  range and step grazing angle geometries.  Reducing this threshold will
     *  have negligible improvements in projection accuracy.
     *  \maxNumIters Maximum number of iterations to perform.  Even for very
     *  large images, the maximum iteration count required is expected to be
     *  2 for the default heightThreshold.
     *
     *  \return A scene (ground) point in 3 space at the desired height
     *
     */
    virtual
    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         double height,
                         const AdjustableParams& delta,
                         double heightThreshold = 1.0,
                         size_t maxNumIters = 3) const = 0;

    virtual
    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         double height) const
    {
        return imageToScene(imageGridPoint, height, getBlankParameters());
    }

    virtual
    math::linear::MatrixMxN<2, 2> slantToImagePartials(
            const types::RowCol<double>& imageGridPoint,
            double delta = 0.0001) const = 0;

    /*
     * Computes partials for imageToScene() (row and col)
     */
    virtual
    math::linear::MatrixMxN<3, 2> imageToScenePartials(
            const types::RowCol<double>& imageGridPoint,
            double height,
            const Vector3& scenePoint,
            double delta = 0.0001) const;

    // Same as above but computes scene point via imageToScene()
    virtual
    math::linear::MatrixMxN<3, 2> imageToScenePartials(
            const types::RowCol<double>& imageGridPoint,
            double height,
            double delta = 0.0001) const
    {
        const Vector3 scenePt = imageToScene(imageGridPoint, height);
        return imageToScenePartials(imageGridPoint, height, scenePt, delta);
    }

    /*
     * Computes partial derivative for imageToScene() w.r.t. height
     */
    virtual
    math::linear::MatrixMxN<3, 1> imageToSceneHeightPartial(
            const types::RowCol<double>& imageGridPoint,
            double height,
            const Vector3& scenePoint,
            double delta = 0.0001) const;

    // Same as above but computes scene point via imageToScene()
    virtual
    math::linear::MatrixMxN<3, 1> imageToSceneHeightPartial(
            const types::RowCol<double>& imageGridPoint,
            double height,
            double delta = 0.0001) const
    {
        const Vector3 scenePt = imageToScene(imageGridPoint, height);
        return imageToSceneHeightPartial(imageGridPoint, height, scenePt, delta);
    }

    /*!
     * Computes partials for sceneToImage() (row and col)
     */
    virtual
    math::linear::MatrixMxN<2, 3> sceneToImagePartials(
            const Vector3& scenePoint,
            const types::RowCol<double>& imageGridPoint,
            double delta = 0.0001) const;

    // Same as above but computes image grid point via sceneToImage()
    virtual
    math::linear::MatrixMxN<2, 3> sceneToImagePartials(
            const Vector3& scenePoint,
            double delta = 0.0001) const
    {
        const types::RowCol<double> imagePt = sceneToImage(scenePoint);
        return sceneToImagePartials(scenePoint, imagePt, delta);
    }

    virtual
    math::linear::MatrixMxN<2, 2> getUnmodeledErrorCovariance(
            const types::RowCol<double>& imageGridPoint) const = 0;

    // Uniform error model functions, used for CSM
    virtual
    void populateUniformErrorModel() = 0;

    virtual
    double getUniformModelCovarianceValue(size_t index1, size_t index2) const = 0;

    virtual
    void setUniformModelCovarianceValue(size_t index1, size_t index2, double value) = 0;

    virtual
    MatrixMxN<2, 2> uniformModeledError(const Vector3& il0) const = 0;

    virtual
    MatrixMxN<2, 2> uniformUnmodeledError(const Vector3& il0) const = 0;

    virtual
    AdjustableParams& getAdjustableParams() = 0;

    virtual
    const AdjustableParams& getAdjustableParams() const = 0;

    virtual
    Errors& getErrors() = 0;

    virtual
    const Errors& getErrors() const = 0;

    virtual
    AdjustableParams getBlankParameters() const = 0;

    SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& P,
            const Vector3& PDot,
            const Vector3& u_gpn0) const;

    virtual SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& u_gpn0) const = 0;

    virtual SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0) const = 0;

    virtual ImageLocationSensitivityMatrices computeImageLocationSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& u_gpn0) const = 0;

    virtual ImageLocationSensitivityMatrices computeImageLocationSensitivityMatrices(
            const Vector3& pt0) const = 0;


    // Error statistics
    // APOs Not Applied, model selects error source
    virtual MatrixMxN<2, 2> computeErrorNoApo(const Vector3& il0) const = 0;

    // APOs Applied, model selects error source
    virtual MatrixMxN<2, 2> computeErrorApo(const Vector3& il0) const = 0;

    // APOs Not Applied w/ SCP Composite Statistics
    virtual math::linear::MatrixMxN<2, 2> computeCompositeErrorNoApo(
            const Vector3& il0) const = 0;

    // APOs Not Applied w/ SCP Component Statistics
    virtual math::linear::MatrixMxN<2, 2> computeComponentErrorNoApo(
            const Vector3& il0) const = 0;

    // APOs Applied w/ APO Composite Statistics
    virtual math::linear::MatrixMxN<2, 2> computeCompositeErrorApo(
            const Vector3& il0) const = 0;

    // APOs Applied w/ SCP Component Statistics
    virtual math::linear::MatrixMxN<2, 2> computeComponentErrorApo(
            const Vector3& il0) const = 0;

    // 12.5 Image-to-Scene Error Propagation (Vol 3 pg 149)
    virtual math::linear::MatrixMxN<3, 3> computeImageToSceneError(
        const Vector3& il0,
        const math::linear::MatrixMxN<2, 2>& c_ilpt_rgaz,
        const math::linear::MatrixMxN<2, 2>& c_il_sel,
        double var_hae) const;

    // 12.6 Scene-to-Image Error Propagation (Vol 3 pg 153)
    virtual math::linear::MatrixMxN<2, 2> computeSceneToImageError(
        const Vector3& il0,
        const math::linear::MatrixMxN<2, 2>& c_ilpt_rgaz,
        const math::linear::MatrixMxN<3, 3>& c_pt_sel) const;


protected:
    enum { MAX_ITER = 50 };

    ProjectionModel(const Vector3& slantPlaneNormal,
                    const Vector3& scp,
                    int lookDir) :
            mSlantPlaneNormal(slantPlaneNormal),
            mSCP(scp),
            mLookDir(lookDir)
    {
    }

    Vector3 mSlantPlaneNormal{};
    Vector3 mImagePlaneNormal{};
    Vector3 mSCP{};
    double mScaleFactor = 0.0;
    int mLookDir = 0;
};


namespace monostatic
{
// Table 11-4 (Vol 3 pg 122)
struct PVTSensitivityMatrices
{
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_ARP;
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_VARP;
    math::linear::MatrixMxN<2, 1> m_RRdot_clk_SF;
};

class SIX_SCENE_API ProjectionModel : public scene::ProjectionModel
{
public:

    virtual ~ProjectionModel();

    double computeImageTime(const types::RowCol<double> pixel) const override
    {
        return mTimeCOAPoly(pixel.row, pixel.col);
    }

    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         const Vector3& groundRefPoint,
                         const Vector3& groundPlaneNormal,
                         const AdjustableParams& delta,
                         double* oTimeCOA = nullptr) const override;

    using scene::ProjectionModel::imageToScene;
    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         double height,
                         const AdjustableParams& delta,
                         double heightThreshold = 1.0,
                         size_t maxNumIters = 3) const override;

    math::linear::MatrixMxN<2, 2> slantToImagePartials(
            const types::RowCol<double>& imageGridPoint,
            double delta = 0.0001) const override;

    math::linear::MatrixMxN<2, 2> getUnmodeledErrorCovariance(
            const types::RowCol<double>& imageGridPoint) const override;

    SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& u_gpn0) const override;

    SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0) const override;

    ImageLocationSensitivityMatrices computeImageLocationSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& u_gpn0) const override;

    ImageLocationSensitivityMatrices computeImageLocationSensitivityMatrices(
            const Vector3& pt0) const override;

    PVTSensitivityMatrices computePVTSensitivityMatrices(const Vector3& pt0) const;

    // APOs Not Applied, model selects error source
    MatrixMxN<2, 2> computeErrorNoApo(const Vector3& il0) const override;

    // APOs Applied, model selects error source
    MatrixMxN<2, 2> computeErrorApo(const Vector3& il0) const override;

    // 12.3.1 APOs Not Applied w/ SCP Composite Statistics  (Vol 3 pg 140)
    math::linear::MatrixMxN<2, 2> computeCompositeErrorNoApo(
            const Vector3& il0) const override;

    // 12.3.2 APOs Not Applied w/ SCP Component Statistics  (Vol 3 pg 140)
    math::linear::MatrixMxN<2, 2> computeComponentErrorNoApo(
            const Vector3& il0) const override;

    // 12.3.3 APOs Applied w/ APO Composite Statistics (Vol 3 pg 142)
    math::linear::MatrixMxN<2, 2> computeCompositeErrorApo(
            const Vector3& il0) const override;

    // 12.3.4 APOs Applied w/ SCP Component Statistics (Vol 3 pg 143)
    math::linear::MatrixMxN<2, 2> computeComponentErrorApo(
            const Vector3& il0) const override;

    // Uniform error model functions, used for CSM
    void populateUniformErrorModel() override;

    double getUniformModelCovarianceValue(size_t index1, size_t index2) const override;

    void setUniformModelCovarianceValue(size_t index1, size_t index2, double value) override;

    MatrixMxN<2, 2> uniformModeledError(const Vector3& il0) const override;

    MatrixMxN<2, 2> uniformUnmodeledError(const Vector3& il0) const override;

    AdjustableParams& getAdjustableParams() override
    {
        return mAdjustableParams;
    }

    const AdjustableParams& getAdjustableParams() const override
    {
        return mAdjustableParams;
    }

    Errors& getErrors() override
    {
        return mErrors;
    }

    const Errors& getErrors() const override
    {
        return mErrors;
    }

    AdjustableParams getBlankParameters() const override
    {
        return AdjustableParams(AdjustableParams::MONOSTATIC);
    }

public:
    // MONOSTATIC-specific functions and implementation

    /*!
     *  Utility function that evaluates the ARPPoly at the
     *  given time.
     */
    Vector3 computeARPPosition(const double time) const
    {
        return mARPPoly(time);
    }

    /*!
     *  Utility function that evaluates the ARPVelPoly at the
     *  given time.
     */
    Vector3 computeARPVelocity(const double time) const
    {
        return mARPVelPoly(time);
    }

    /*!
     *  Virtual method to compute the R/Rdot contour from an
     *  image grid point.  Described in Chapter 4 of
     *  SICD Image Projections.  This routine is specific to IFP
     *  algorithm and to grid type, and so is provided in sub-classes
     *
     */
    virtual void computeContour(const Vector3& arpCOA,
                                const Vector3& velCOA,
                                double timeCOA,
                                const types::RowCol<double>& imageGridPoint,
                                double* r,
                                double* rDot) const = 0;

    /*!
     *  Calculations for section 5.2 in SICD Image Projections:
     *  R/Rdot Contour Ground Plane Intersection
     *
     */
    Vector3
        contourToGroundPlane(double rCOA, double rDotCOA,
                             const Vector3& arpCOA,
                             const Vector3& velCOA,
                             const Vector3& groundPlaneNormal,
                             const Vector3& groundRefPoint) const;

    /*!
     * Computes sensor partials for imageToScene()
     * Provides a Jacobian matrix of form [ARP-RIC, Vel-RIC, Rbias]
     */
    math::linear::MatrixMxN<3, 7> imageToSceneSensorPartials(
            const types::RowCol<double>& imageGridPoint,
            double height,
            const Vector3& scenePoint,
            double delta = 0.0001) const;

    // Same as above but computes scene point via imageToScene()
    math::linear::MatrixMxN<3, 7> imageToSceneSensorPartials(
            const types::RowCol<double>& imageGridPoint,
            double height,
            double delta = 0.0001) const;

    /*
     * Computes sensor partials for sceneToImage()
     */
    math::linear::MatrixMxN<2, 7> sceneToImageSensorPartials(
            const Vector3& scenePoint,
            const types::RowCol<double>& imageGridPoint,
            double delta = 0.0001) const;

    // Same as above but computes image grid point via sceneToImage()
    math::linear::MatrixMxN<2,7,double> sceneToImageSensorPartials(
            const Vector3& scenePoint,
            double delta = 0.0001) const;

    /*!
     * Provides sensor error covariance matrix with tropo and iono errors
     * rolled in
     */
    math::linear::MatrixMxN<7, 7> getErrorCovariance(
                const Vector3& scenePoint,
                double timeCOA) const;

    // Same as above but gets timeCOA from imageGridPoint
    math::linear::MatrixMxN<7, 7> getErrorCovariance(
            const Vector3& scenePoint,
            const types::RowCol<double>& imageGridPoint) const;

    // Same as above but gets imageGridPoint by using sceneToImage()
    math::linear::MatrixMxN<7, 7> getErrorCovariance(
            const Vector3& scenePoint) const;

    // Same as above but uses the SCP as scenePoint
    math::linear::MatrixMxN<7, 7> getErrorCovariance() const;

protected:
    // Inheriting classes must initialize mImagePlaneNormal and mScaleFactor
    // in their constructors
    // TODO: Could make these virtual methods instead but this would make some
    //       methods cost more ops
    ProjectionModel(const Vector3& slantPlaneNormal,
                    const Vector3& scp,
                    const math::poly::OneD<Vector3>& arpPoly,
                    const math::poly::TwoD<double>& timeCOAPoly,
                    int lookDir,
                    const Errors& errors = Errors());

    void imageToSceneAdjustment(const AdjustableParams& delta,
                                double timeCOA,
                                double& r,
                                Vector3& arpCOA,
                                Vector3& velCOA) const;

protected:
    math::poly::OneD<Vector3> mARPPoly;
    math::poly::OneD<Vector3> mARPVelPoly;
    math::poly::TwoD<double> mTimeCOAPoly;

    MatrixMxN<7, 7> mUniformErrorCovariance;
    double mUniformClockVar;
    MatrixMxN<2, 2> mUniformUnmodeledRgAz;
    MatrixMxN<2, 2> mUniformUnmodeledRRdot;
    MatrixMxN<2, 2> mUniformUnmodeledIL;

    AdjustableParams mAdjustableParams;
    Errors mErrors;
};

class SIX_SCENE_API ProjectionModelWithImageVectors : public ProjectionModel
{
public:
    ProjectionModelWithImageVectors(
        const Vector3& slantPlaneNormal,
        const Vector3& imagePlaneRowVector,
        const Vector3& imagePlaneColVector,
        const Vector3& scp,
        const math::poly::OneD<Vector3>& arpPoly,
        const math::poly::TwoD<double>& timeCOAPoly,
        int lookDir,
        const Errors& errors = Errors());

    virtual types::RowCol<double>
        computeImageCoordinates(const Vector3& imagePlanePoint) const;

    virtual Vector3
    imageGridToECEF(const types::RowCol<double> gridPt) const;

protected:
    Vector3 mImagePlaneRowVector;
    Vector3 mImagePlaneColVector;
};

class SIX_SCENE_API RangeAzimProjectionModel : public ProjectionModelWithImageVectors
{
public:
    RangeAzimProjectionModel(const math::poly::OneD<double>& polarAnglePoly,
                             const math::poly::OneD<double>& ksfPoly,
                             const Vector3& slantPlaneNormal,
                             const Vector3& imagePlaneRowVector,
                             const Vector3& imagePlaneColVector,
                             const Vector3& scp,
                             const math::poly::OneD<Vector3>& arpPoly,
                             const math::poly::TwoD<double>& timeCOAPoly,
                             int lookDir,
                             const Errors& errors = Errors());

    virtual void computeContour(const Vector3& arpCOA,
                                const Vector3& velCOA,
                                double timeCOA,
                                const types::RowCol<double>& imageGridPoint,
                                double* r,
                                double* rDot) const;

private:
    math::poly::OneD<double> mPolarAnglePoly;
    math::poly::OneD<double> mPolarAnglePolyPrime;
    math::poly::OneD<double> mKSFPoly;
    math::poly::OneD<double> mKSFPolyPrime;
};

class SIX_SCENE_API RangeZeroProjectionModel : public ProjectionModelWithImageVectors
{
public:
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
                             const Errors& errors = Errors());

    virtual void computeContour(const Vector3& arpCOA,
                                const Vector3& velCOA,
                                double timeCOA,
                                const types::RowCol<double>& imageGridPoint,
                                double* r,
                                double* rDot) const;

private:
    math::poly::OneD<double> mTimeCAPoly;
    math::poly::TwoD<double> mDSRFPoly;
    double mRangeCA;
};

class SIX_SCENE_API PlaneProjectionModel : public ProjectionModelWithImageVectors
{
public:
    PlaneProjectionModel(const Vector3& slantPlaneNormal,
                         const Vector3& imagePlaneRowVector,
                         const Vector3& imagePlaneColVector,
                         const Vector3& scp,
                         const math::poly::OneD<Vector3>& arpPoly,
                         const math::poly::TwoD<double>& timeCOAPoly,
                         int lookDir,
                         const Errors& errors = Errors());

    virtual void computeContour(const Vector3& arpCOA,
                                const Vector3& velCOA,
                                double timeCOA,
                                const types::RowCol<double>& imageGridPoint,
                                double* r,
                                double* rDot) const;
};

typedef PlaneProjectionModel XRGYCRProjectionModel;
typedef PlaneProjectionModel XCTYATProjectionModel;

class SIX_SCENE_API GeodeticProjectionModel : public ProjectionModel
{
public:
    GeodeticProjectionModel(const Vector3& slantPlaneNormal,
                            const Vector3& scp,
                            const math::poly::OneD<Vector3>& arpPoly,
                            const math::poly::TwoD<double>& timeCOAPoly,
                            int lookDir,
                            const Errors& errors = Errors());

    virtual types::RowCol<double>
    computeImageCoordinates(const Vector3& imagePlanePoint) const;

    virtual void computeContour(const Vector3& arpCOA,
                                const Vector3& velCOA,
                                double timeCOA,
                                const types::RowCol<double>& imageGridPoint,
                                double* r,
                                double* rDot) const;

    virtual Vector3 imageGridToECEF(const types::RowCol<double> gridPt) const;

};
}


namespace bistatic
{
// Table 11-5 (Vol 3 pg 124)
struct PVTSensitivityMatrices
{
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_Xmt;
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_VXmt;
    math::linear::MatrixMxN<2, 2> m_RRdot_XTF;
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_Rcv;
    math::linear::MatrixMxN<2, 3> m_RRdot_delta_VRcv;
    math::linear::MatrixMxN<2, 2> m_RRdot_RTF;
};

class SIX_SCENE_API ProjectionModel : public scene::ProjectionModel
{
public:
    virtual ~ProjectionModel();

    double computeImageTime(const types::RowCol<double> pixel) const override
    {
        return mTimeCOAPoly(pixel.row, pixel.col);
    }

    using scene::ProjectionModel::imageToScene;

    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         const Vector3& groundRefPoint,
                         const Vector3& groundPlaneNormal,
                         const AdjustableParams& delta,
                         double* oTimeCOA = nullptr) const override;

    Vector3 imageToScene(const types::RowCol<double>& imageGridPoint,
                         double height,
                         const AdjustableParams& delta,
                         double heightThreshold = 1.0,
                         size_t maxNumIters = 3) const override;

    math::linear::MatrixMxN<2, 2> slantToImagePartials(
            const types::RowCol<double>& imageGridPoint,
            double delta = 0.0001) const override;

    math::linear::MatrixMxN<2, 2> getUnmodeledErrorCovariance(
            const types::RowCol<double>& imageGridPoint) const override;

    SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& u_gpn0) const override;

    SlantPlaneSensitivityMatrices computeSlantPlaneSensitivityMatrices(
            const Vector3& pt0) const override;

    ImageLocationSensitivityMatrices computeImageLocationSensitivityMatrices(
            const Vector3& pt0,
            const Vector3& u_gpn0) const override;

    ImageLocationSensitivityMatrices computeImageLocationSensitivityMatrices(
            const Vector3& pt0) const override;

    PVTSensitivityMatrices computePVTSensitivityMatrices(const Vector3& pt0) const;

    // Uniform error model functions, used for CSM
    void populateUniformErrorModel() override;

    double getUniformModelCovarianceValue(size_t index1, size_t index2) const override;

    void setUniformModelCovarianceValue(size_t index1, size_t index2, double value) override;

    MatrixMxN<2, 2> uniformModeledError(const Vector3& il0) const override;

    MatrixMxN<2, 2> uniformUnmodeledError(const Vector3& il0) const override;

    AdjustableParams& getAdjustableParams() override;

    const AdjustableParams& getAdjustableParams() const override;

    Errors& getErrors() override;

    const Errors& getErrors() const override;

    AdjustableParams getBlankParameters() const override
    {
        return AdjustableParams(AdjustableParams::BISTATIC);
    }

public:
    // BISTATIC-specific functions and implementation

    // Handle eqs 1 - 5, section 2.5.3 page 30.
    void computeAPCPosVel(
        const types::RowCol<double>& imageGridPoint,
        double& tCOA,
        double& txCOA,
        double& rxCOA,
        Vector3& grpCOA,
        Vector3& txPosCOA,
        Vector3& txVelCOA,
        Vector3& rxPosCOA,
        Vector3& rxVelCOA) const;

    void computeAPCPosVel(
        const double& tCOA,
        double& txCOA,
        double& rxCOA,
        Vector3& grpCOA,
        Vector3& txPosCOA,
        Vector3& txVelCOA,
        Vector3& rxPosCOA,
        Vector3& rxVelCOA) const;

    // 5.3.1 Scene Point Range & Range Rate Parameters (Vol 3. pg 64), works more closely to the doc
    void computePTRRdotParamsFromDoc(
        const Vector3& pt,
        const Vector3& txPosCOA,
        const Vector3& txVelCOA,
        const Vector3& rxPosCOA,
        const Vector3& rxVelCOA,
        Vector3& bPPT,
        Vector3& bPDotPT,
        Vector3& uSPNPT,
        double& rAvgCOA,
        double& rDotAvgCOA) const;

    //  5.3.1 Scene Point and Range Rate Parameters
    void computePTRRdotParams(
        const types::RowCol<double>& imageGridPoint,
        const Vector3& pt,
        double& rAvgCOA,
        double& rDotAvgCOA) const;

    void computeGroundPlaneXYParams(
        const Vector3& pt,
        const Vector3& bpPt,
        const Vector3& bpDotPt,
        const Vector3& groundPlaneNormal,
        Vector3& uGX,
        Vector3& uGY,
        math::linear::MatrixMxN<2, 2>& GPXY_RRdot,
        math::linear::MatrixMxN<2, 2>& RRdot_GPXY) const;

    /*!
     *  Calculations for section 5.2 in SICD Image Projections:
     *  R/Rdot Contour Ground Plane Intersection. This is an iterative
     *  procedure for the bistatic case.
     */
    Vector3
        contourToGroundPlane(double rAvgCOA,
                             double rDotAvgCOA,
                             const Vector3& txCOA,
                             const Vector3& txVelCOA,
                             const Vector3& rxCOA,
                             const Vector3& rxVelCOA,
                             const Vector3& groundPlaneNormal,
                             const Vector3& groundRefPoint) const;

    /*
     * Computes sensor partials for sceneToImage()
     */
    math::linear::MatrixMxN<2, 16> sceneToImageSensorPartials(
            const Vector3& scenePoint,
            const types::RowCol<double>& imageGridPoint,
            double delta = 0.0001) const;

    // Same as above but computes image grid point via sceneToImage()
    math::linear::MatrixMxN<2, 16> sceneToImageSensorPartials(
            const Vector3& scenePoint,
            double delta = 0.0001) const;

    // Error statistics

    // APOs Not Applied, model selects error source
    MatrixMxN<2, 2> computeErrorNoApo(const Vector3& il0) const override;

    // APOs Applied, model selects error source
    MatrixMxN<2, 2> computeErrorApo(const Vector3& il0) const override;

    // 12.4.1 APOs Not Applied w/ SCP Composite Statistics  (Vol 3 pg 144)
    math::linear::MatrixMxN<2, 2> computeCompositeErrorNoApo(
            const Vector3& il0) const override;

    // 12.4.2 APOs Not Applied w/ SCP Component Statistics  (Vol 3 pg 144)
    math::linear::MatrixMxN<2, 2> computeComponentErrorNoApo(
            const Vector3& il0) const override;

    // 12.4.3 APOs Applied w/ APO Composite Statistics (Vol 3 pg 147)
    math::linear::MatrixMxN<2, 2> computeCompositeErrorApo(
            const Vector3& il0) const override;

    // 12.4.4 APOs Applied w/ SCP Component Statistics (Vol 3 pg 147)
    math::linear::MatrixMxN<2, 2> computeComponentErrorApo(
            const Vector3& il0) const override;

    /*!
     * Depends on the projection type
     */
    virtual void computeContour(
                        const types::RowCol<double>& imageGridPoint,
                        double* rAvgCOA,
                        double* rDotAvgCOA
                       ) const = 0;

protected:
    // scene::bistatic::ProjectionModel constructor
    ProjectionModel(const Vector3& slantPlaneNormal,
                    const Vector3& scp,
                    const math::poly::OneD<Vector3>& txPoly,
                    const math::poly::OneD<Vector3>& rxPoly,
                    const math::poly::OneD<Vector3>& grpPoly,
                    const math::poly::TwoD<double>& timeCOAPoly,
                    int lookDir,
                    const Errors& errors = Errors());

    // Returns matrix for RIC to ECEF coordinate transform.
    // Set earthInitialSpin equal to 0 for RIC_ECF
    math::linear::MatrixMxN<3, 3> getRICtoECEFTransformMatrix(
            double earthInitialSpin,
            double timeCOA) const;

    math::linear::MatrixMxN<3, 3> getRICtoECEFTransformMatrix(
            double earthInitialSpin,
            const types::RowCol<double>& imageGridPoint) const;

    void imageToSceneAdjustment(const AdjustableParams& delta,
                                 double tCOA,
                                 double txCOA,
                                 double rxCOA,
                                 double& rAvg,
                                 double& rDotAvg,
                                 Vector3& txPosCOA,
                                 Vector3& txVelCOA,
                                 Vector3& rxPosCOA,
                                 Vector3& rxVelCOA) const;

protected:
    math::poly::OneD<Vector3> mGRPPoly;
    math::poly::OneD<Vector3> mTxPoly;
    math::poly::OneD<Vector3> mRxPoly;
    math::poly::OneD<Vector3> mTxVelPoly;
    math::poly::OneD<Vector3> mRxVelPoly;
    math::poly::TwoD<double> mTimeCOAPoly;

    MatrixMxN<16, 16> mUniformErrorCovariance;
    MatrixMxN<2, 2> mUniformUnmodeledRRdot;
    MatrixMxN<2, 2> mUniformUnmodeledIL;

    AdjustableParams mAdjustableParams;
    Errors mErrors;
};

class SIX_SCENE_API ProjectionModelWithImageVectors : public ProjectionModel
{
public:
    ProjectionModelWithImageVectors(
        const Vector3& slantPlaneNormal,
        const Vector3& imagePlaneRowVector,
        const Vector3& imagePlaneColVector,
        const Vector3& scp,
        const math::poly::OneD<Vector3>& txPoly,
        const math::poly::OneD<Vector3>& rxPoly,
        const math::poly::OneD<Vector3>& grpPoly,
        const math::poly::TwoD<double>& timeCOAPoly,
        int lookDir,
        const Errors& errors = Errors());

    virtual types::RowCol<double>
        computeImageCoordinates(const Vector3& imagePlanePoint) const;

    virtual Vector3
    imageGridToECEF(const types::RowCol<double> gridPt) const;

protected:
    Vector3 mImagePlaneRowVector;
    Vector3 mImagePlaneColVector;
};

class SIX_SCENE_API RangeAzimProjectionModel : public ProjectionModelWithImageVectors
{
public:
    RangeAzimProjectionModel(const math::poly::OneD<double>& polarAnglePoly,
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
                             const Errors& errors = Errors());


    // Vol 3 pg. 43 (2)
    void computeContour(const types::RowCol<double>& imageGridPoint,
                        double* rAvgCOA,
                        double* rDotAvgCOA) const override;

    /* (1)  use  scene::bistatic::ProjectionModel::computeAPCPosVel()
     *
     * (2) use scene::bistatic::ProjectionModel::computePTRRdotParams() with SCP as pt
     * For a PFA bistatic image, compute average range and average range rate to the COA APCs
     * using the Scene Point Bistatic R/Rdot function defined in Section 5.3.1. pg. 64
     * Only outputs rAvgCOA and rDotAvgCOA are used in the subsequent processing.
     *
     * (3) Compute stages (3) - (8) pg 43-44.
     */

private:
    math::poly::OneD<double> mPolarAnglePoly;
    math::poly::OneD<double> mPolarAnglePolyPrime;
    math::poly::OneD<double> mKSFPoly;
    math::poly::OneD<double> mKSFPolyPrime;
};

} //namespace bistatic

} //namespace scene

#endif
