/* =========================================================================
 * This file is part of the CSM SIX Plugin
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
 *
 * The CSM SIX Plugin is free software; you can redistribute it and/or modify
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
 * License along with this program; if not,
 * see <http://www.gnu.org/licenses/>.
 *
 */

#include <assert.h>

#include <cmath>
#include <limits>
#include <std/filesystem>

#include "Error.h"
#include <six/NITFReadControl.h>
#include <six/csm/SIXSensorModel.h>
#include <six/ErrorStatistics.h>

#undef min
#undef max

namespace fs = std::filesystem;
using math::linear::MatrixMxN;

// Indices for the two parameters that are added to the base uniform error model
// specifically for monostatic images
constexpr size_t MONO_COMPOSITE_RG = scene::AdjustableParams::MONO_NUM_PARAMS + 0;
constexpr size_t MONO_COMPOSITE_AZ = scene::AdjustableParams::MONO_NUM_PARAMS + 1;

namespace
{
inline
double square(double val)
{
    return (val * val);
}

inline
double cube(double val)
{
    return (val * val * val);
}

math::linear::MatrixMxN<3, 3>
pseudoInverse(const math::linear::MatrixMxN<3, 3>& m)
{
    const math::linear::Matrix2D<double> input(m);
    const math::linear::Eigenvalue<double> Veig(input.transpose() * input);
    const math::linear::Vector<double> eigs = Veig.getRealEigenvalues();
    const double eigMax = std::max(std::max(std::sqrt(eigs[0]),
                                            std::sqrt(eigs[1])),
                                   std::sqrt(eigs[2]));

    if (eigMax <= std::numeric_limits<double>::epsilon() * 3.0)
    {
        return math::linear::MatrixMxN<3, 3>(0.0);
    }

    math::linear::Matrix2D<double> D(3, 3, 0.0);
    for (size_t ii = 0; ii < 3; ii++)
    {
        if  (std::sqrt(eigs[ii]) >=
             std::numeric_limits<double>::epsilon() * 3.0 * eigMax)
        {
            D[ii][ii] = 1.0 / std::sqrt(eigs[ii]);
        }
    }

    const math::linear::Eigenvalue<double> Ueig(input * input.transpose());

    const math::linear::Matrix2D<double> V = Veig.getV();
    const math::linear::Matrix2D<double> U = Ueig.getV();
    const math::linear::Matrix2D<double> returnMat = U * D * V.transpose();

    math::linear::MatrixMxN<3, 3> returnMatFixedSize;
    for (size_t ii = 0; ii < 3; ++ii)
    {
        for (size_t jj = 0; jj < 3; ++jj)
        {
            returnMatFixedSize[ii][jj] = returnMat[ii][jj];
        }
    }

    return returnMatFixedSize;
}

math::linear::MatrixMxN<3, 3>
inverse(const math::linear::MatrixMxN<3, 3>& mat)
{
    math::linear::MatrixMxN<3, 3> invMat;
    try
    {
        invMat = math::linear::inverse(mat);
    }
    catch (const except::Exception&)
    {
        invMat = pseudoInverse(mat);
    }

    return invMat;
}

// TODO: Does this belong in math.linear?
template<typename T>
math::linear::Matrix2D<T> matrixSqrt(const math::linear::Matrix2D<T>& m)
{
    const math::linear::Eigenvalue<T> eig(m);
    math::linear::Matrix2D<T> diag;
    eig.getD(diag);

    for (size_t ii = 0; ii < m.rows(); ii++)
    {
        if (diag[ii][ii] < 0)
        {
            throw except::Exception(Ctxt("Matrix is not Positive-Definite"));
        }

        diag[ii][ii] = std::sqrt(diag[ii][ii]);
    }

    const math::linear::Matrix2D<T> eigenVec = eig.getV();
    return (eigenVec * diag * eigenVec.transpose());
}

template <long unsigned int N>
void matrixCondition(const math::linear::MatrixMxN<N, N>& m,
                     double& cond,
                     bool& posDefinite)
{
    const math::linear::Eigenvalue<double> Veig(m);
    const math::linear::Vector<double> eigs = Veig.getRealEigenvalues();
    std::vector<double> eigsVec(eigs.get(), eigs.get() + eigs.size());
    std::sort(eigsVec.begin(), eigsVec.end());

    cond = std::abs(eigsVec[eigsVec.size() - 1] / eigsVec[0]);
    posDefinite = eigsVec[eigsVec.size() - 1] > 0;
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

}

namespace six
{
namespace CSM
{
using math::linear::MatrixMxN;

const char SIXSensorModel::FAMILY[] = CSM_GEOMETRIC_MODEL_FAMILY CSM_RASTER_FAMILY;

SIXSensorModel::SIXSensorModel()
{
}

std::string SIXSensorModel::getModelState() const
{
    SIXSensorModelState modelState;

    modelState.setOverrideParameters(true);
    for (size_t index = 0; index < getNumParameters(); index++)
    {
        modelState.setAdjustableType(index, mAdjustableTypes[index]);
        modelState.setAdjustableValue(index, getParameterValue(index));
    }

    modelState.setDatasetName(getImageIdentifier());

    modelState.setOverrideParameterCovariance(true);
    for (size_t idx1 = 0; idx1 < getNumParameters(); idx1++)
    {
        for (size_t idx2 = 0; idx2 < getNumParameters(); idx2++)
        {
            modelState.setParameterCovariance(idx1,
                                              idx2,
                                              getParameterCovariance(idx1, idx2));
        }
    }

    // get xml as string for sensor model state
    return getModelName() + modelState.toString() + std::string(" ") +
            getXmlString();
}

void SIXSensorModel::replaceModelState(const std::string& argState)
{
    if (!argState.empty())
    {
        replaceModelStateImpl(argState);
    }
}

std::string SIXSensorModel::getReferenceDateAndTime() const
{
    return getReferenceDateAndTimeImpl().format("%Y%m%dT%H%M%.2SZ");
}

std::string SIXSensorModel::getTrajectoryIdentifier() const
{
    return "UNKNOWN";
}

std::string SIXSensorModel::getSensorType() const
{
    return CSM_SENSOR_TYPE_SAR;
}

int SIXSensorModel::getNumParameters() const
{
    if (isMonostatic())
    {
        return mProjection->getAdjustableParams().getNumParams() + 2;
    }
    return mProjection->getAdjustableParams().getNumParams();
}

std::string SIXSensorModel::getParameterName(int index) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::getParameterName");
    }
    if (isMonostatic() && index == MONO_COMPOSITE_RG)
    {
        return "Composite Range";
    }
    if (isMonostatic() && index == MONO_COMPOSITE_AZ)
    {
        return "Composite Azimuth";
    }
    return mProjection->getAdjustableParams().name(
            static_cast<scene::AdjustableParams::ParamsEnum>(index));
}

std::string SIXSensorModel::getParameterUnits(int index) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::getParameterUnits");
    }
    if (isMonostatic() && index == MONO_COMPOSITE_RG)
    {
        return "m";
    }
    if (isMonostatic() && index == MONO_COMPOSITE_AZ)
    {
        return "m";
    }
    return mProjection->getAdjustableParams().units(
            static_cast<scene::AdjustableParams::ParamsEnum>(index));
}

bool SIXSensorModel::hasShareableParameters() const
{
    return false;
}

bool SIXSensorModel::isParameterShareable(int index) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::isParameterShareable");
    }

    return false;
}

csm::SharingCriteria
SIXSensorModel::getParameterSharingCriteria(int index) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::getParameterSharingCriteria");
    }

    return csm::SharingCriteria();
}

double SIXSensorModel::getParameterValue(int index) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::getParameterValue");
    }
    if (isMonostatic() && index == MONO_COMPOSITE_RG)
    {
        return mMonoCompositeRg;
    }
    if (isMonostatic() && index == MONO_COMPOSITE_AZ)
    {
        return mMonoCompositeAz;
    }
    return mProjection->getAdjustableParams()[index];
}

void SIXSensorModel::setParameterValue(int index, double value)
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::setParameterValue");
    }
    if (isMonostatic() && index == MONO_COMPOSITE_RG)
    {
        mMonoCompositeRg = value;
    }
    if (isMonostatic() && index == MONO_COMPOSITE_AZ)
    {
        mMonoCompositeAz = value;
    }
    mProjection->getAdjustableParams().mParams[index] = value;
}

csm::param::Type SIXSensorModel::getParameterType(int index) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::getParameterType");
    }
    return mAdjustableTypes[index];
}

void SIXSensorModel::setParameterType(int index, csm::param::Type pType)
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d in function call", index),
                "SIXSensorModel::setParameterType");
    }
    mAdjustableTypes[index] = pType;
}

double SIXSensorModel::getParameterCovariance(int index1, int index2) const
{
    if (index1 < 0 || index1 >= getNumParameters() ||
        index2 < 0 || index2 >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d or %d in function call", index1, index2),
                "SIXSensorModel::getParameterCovariance");
    }

    return mProjection->getUniformModelCovarianceValue(index1, index2);
}

void SIXSensorModel::setParameterCovariance(int index1,
                                            int index2,
                                            double covariance)
{
    if (index1 < 0 || index1 >= getNumParameters() ||
        index2 < 0 || index2 >= getNumParameters() )
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                FmtX("Invalid index %d or %d in function call", index1, index2),
                "SIXSensorModel::setParameterCovariance");
    }

    mProjection->setUniformModelCovarianceValue(index1, index2, covariance);
}

int SIXSensorModel::getNumGeometricCorrectionSwitches() const
{
    return 0;
}

std::string SIXSensorModel::getGeometricCorrectionName(int ) const
{
    throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                       "Sensor model has no geometric correction switches",
                       "SIXSensorModel::getGeometricCorrectionName");
}

void SIXSensorModel::setGeometricCorrectionSwitch(int ,
                                                  bool ,
                                                  csm::param::Type )
{
    throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                       "Sensor model has no geometric correction switches",
                       "SIXSensorModel::setGeometricCorrectionName");
}

bool SIXSensorModel::getGeometricCorrectionSwitch(int ) const
{
    throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                       "Sensor model has no geometric correction switches",
                       "SIXSensorModel::getGeometricCorrectionSwitch");
}

std::pair< csm::ImageCoord, csm::ImageCoord>
SIXSensorModel::getValidImageRange() const
{
    return std::pair< csm::ImageCoord, csm::ImageCoord>(
            csm::ImageCoord(-99999.0, -99999.0),
            csm::ImageCoord( 99999.0,  99999.0));
}

std::pair<double,double> SIXSensorModel::getValidHeightRange() const
{
    return std::pair<double, double>(-99999.0, 99999);
}

std::vector<double>
SIXSensorModel::computeGroundPartials(const csm::EcefCoord& groundPt) const
{
    try
    {
        const scene::Vector3 sceneGroundPt(toVector3(groundPt));
        const types::RowCol<double> imagePt =
                mProjection->sceneToImage(sceneGroundPt);

        const math::linear::MatrixMxN<2, 3> groundPartials =
                mProjection->sceneToImagePartials(sceneGroundPt, imagePt);

        // sceneToImagePartials() return value is in m/m,
        // computeGroundPartials wants pixels/m
        const types::RowCol<double> ss = getSampleSpacing();

        std::vector<double> groundPartialsVec(6);
        groundPartialsVec[0] = groundPartials[0][0] / ss.row;
        groundPartialsVec[1] = groundPartials[0][1] / ss.row;
        groundPartialsVec[2] = groundPartials[0][2] / ss.row;
        groundPartialsVec[3] = groundPartials[1][0] / ss.col;
        groundPartialsVec[4] = groundPartials[1][1] / ss.col;
        groundPartialsVec[5] = groundPartials[1][2] / ss.col;
        return groundPartialsVec;
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::computeGroundPartials");
    }
}

csm::RasterGM::SensorPartials SIXSensorModel::computeSensorPartials(
        int index,
        const csm::EcefCoord& groundPt,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    try
    {
        const scene::Vector3 sceneGroundPt(toVector3(groundPt));
        const types::RowCol<double> imagePt =
                mProjection->sceneToImage(sceneGroundPt);
        const types::RowCol<double> pixelPt = toPixel(imagePt);
        const csm::ImageCoord imageCoordPt(pixelPt.row, pixelPt.col);
        return computeSensorPartials(index,
                                     imageCoordPt,
                                     groundPt,
                                     desiredPrecision,
                                     achievedPrecision,
                                     warnings);
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                ex.getMessage(),
                "SIXSensorModel::computeSensorPartials");
    }

}

csm::RasterGM::SensorPartials SIXSensorModel::computeSensorPartials(
        int index,
        const csm::ImageCoord& imagePt,
        const csm::EcefCoord& groundPt,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    if (index < 0 || index >= getNumParameters())
    {
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                        FmtX("Invalid index %d in function call", index),
                        "SIXSensorModel::computeSensorPartials");
    }

    try
    {
        const scene::Vector3 sceneGroundPt(toVector3(groundPt));

        const types::RowCol<double> pixelPt = fromPixel(imagePt);

        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        auto* biProj = dynamic_cast<scene::bistatic::ProjectionModel*>(mProjection.get());

        math::linear::Matrix2D<double> sensorPartials;
        if (monoProj)
        {
            math::linear::Matrix2D<double> first7 = monoProj->sceneToImageSensorPartials(sceneGroundPt, pixelPt);
            sensorPartials = math::linear::Matrix2D<double>(2, 9);
            for (size_t r = 0; r < 2; r++)
            {
                for (size_t c = 0; c < 7; c++)
                {
                    sensorPartials(r, c) = first7(r, c);
                }
            }

            scene::ImageLocationSensitivityMatrices ilMats = monoProj->computeImageLocationSensitivityMatrices(sceneGroundPt);

            // Augment the partials matrix for the additional sensor model parameters
            sensorPartials(0, 7) = ilMats.m_IL_SPXY(0, 0);
            sensorPartials(1, 7) = ilMats.m_IL_SPXY(1, 0);
            sensorPartials(0, 8) = ilMats.m_IL_SPXY(0, 1);
            sensorPartials(1, 8) = ilMats.m_IL_SPXY(1, 1);
        }
        else if (biProj)
        {
            sensorPartials = biProj->sceneToImageSensorPartials(sceneGroundPt, pixelPt);
        }
        else
        {
            throw csm::Error(csm::Error::UNKNOWN_ERROR,
                    "Unrecognized collection type",
                    "SIXSensorModel::computeSensorPartials");
        }

        // TODO: Currently no way to determine the actual precision that was
        //       achieved, so setting it to the desired precision
        if (achievedPrecision)
        {
            *achievedPrecision = desiredPrecision;
        }

        // Return value is in pixels / sensor units
        types::RowCol<double> ss = getSampleSpacing();
        return csm::RasterGM::SensorPartials(
                sensorPartials[0][index] / ss.row,
                sensorPartials[1][index] / ss.col);
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                ex.getMessage(),
                "SIXSensorModel::computeSensorPartials");
    }
}

std::vector< csm::RasterGM::SensorPartials>
SIXSensorModel::computeAllSensorPartials(
        const csm::EcefCoord& groundPt,
        csm::param::Set pSet,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    try
    {
        const scene::Vector3 sceneGroundPt(toVector3(groundPt));
        const types::RowCol<double> imagePt =
                mProjection->sceneToImage(sceneGroundPt);
        const types::RowCol<double> pixelPt = toPixel(imagePt);
        const csm::ImageCoord imageCoordPt(pixelPt.row, pixelPt.col);
        return computeAllSensorPartials(imageCoordPt,
                                        groundPt,
                                        pSet,
                                        desiredPrecision,
                                        achievedPrecision,
                                        warnings);
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                ex.getMessage(),
                "SIXSensorModel::computeSensorPartials");
    }
}

std::vector< csm::RasterGM::SensorPartials>
SIXSensorModel::computeAllSensorPartials(
        const csm::ImageCoord& imagePt,
        const csm::EcefCoord& groundPt,
        csm::param::Set pSet,
         double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    try
    {
        const scene::Vector3 sceneGroundPt(toVector3(groundPt));

        const types::RowCol<double> pixelPt = fromPixel(imagePt);
        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        auto* biProj = dynamic_cast<scene::bistatic::ProjectionModel*>(mProjection.get());

        math::linear::Matrix2D<double> sensorPartials;
        if (monoProj)
        {
            math::linear::Matrix2D<double> first7 = monoProj->sceneToImageSensorPartials(sceneGroundPt, pixelPt);
            sensorPartials = math::linear::Matrix2D<double>(2, 9);
            for (size_t r = 0; r < 2; r++)
            {
                for (size_t c = 0; c < 7; c++)
                {
                    sensorPartials(r, c) = first7(r, c);
                }
            }

            scene::ImageLocationSensitivityMatrices ilMats = monoProj->computeImageLocationSensitivityMatrices(sceneGroundPt);

            // Augment the partials matrix for the additional sensor model parameters
            sensorPartials(0, 7) = ilMats.m_IL_SPXY(0, 0);
            sensorPartials(1, 7) = ilMats.m_IL_SPXY(1, 0);
            sensorPartials(0, 8) = ilMats.m_IL_SPXY(0, 1);
            sensorPartials(1, 8) = ilMats.m_IL_SPXY(1, 1);
        }
        else if (biProj)
        {
            sensorPartials = biProj->sceneToImageSensorPartials(sceneGroundPt, pixelPt);
        }
        else
        {
            throw csm::Error(csm::Error::UNKNOWN_ERROR,
                    "Unrecognized collection type",
                    "SIXSensorModel::computeSensorPartials");
        }

        // TODO: Currently no way to determine the actual precision that was
        //       achieved, so setting it to the desired precision
        if (achievedPrecision)
        {
            *achievedPrecision = desiredPrecision;
        }

        const std::vector<int> paramSet = getParameterSetIndices(pSet);

        // Return value is in pixels/sensor units
        std::vector<SensorPartials> sensorPartialsVec(paramSet.size(), SensorPartials(0,0));
        types::RowCol<double> ss = getSampleSpacing();
        for (size_t idx = 0; idx < paramSet.size(); ++idx)
        {
            sensorPartialsVec[idx].first =
                    sensorPartials[0][paramSet[idx]] / ss.row;
            sensorPartialsVec[idx].second =
                    sensorPartials[1][paramSet[idx]] / ss.col;
        }
        return sensorPartialsVec;
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                ex.getMessage(),
                "SIXSensorModel::computeAllSensorPartials");
    }
}

csm::EcefCoord SIXSensorModel::getReferencePoint() const
{
    return toEcefCoord(mGeometry->getReferencePosition());
}

csm::EcefLocus SIXSensorModel::imageToProximateImagingLocus(
        const csm::ImageCoord& imagePt,
        const csm::EcefCoord& groundPt,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    scene::Vector3 sceneGroundPt;
    sceneGroundPt[0] = groundPt.x;
    sceneGroundPt[1] = groundPt.y;
    sceneGroundPt[2] = groundPt.z;
    const double height = mECEFToLLA.transform(sceneGroundPt).getAlt();

    const double DELTA = 1.0;

    const csm::EcefCoord gp0 = imageToGround(imagePt,
                                             height,
                                             desiredPrecision,
                                             achievedPrecision,
                                             warnings);

    const csm::EcefCoord gp1 = imageToGround(imagePt,
                                             height + DELTA,
                                             desiredPrecision,
                                             achievedPrecision,
                                             warnings);

    // TODO: Not sure how to calculate achievedPrecision
    if (achievedPrecision)
    {
        *achievedPrecision = desiredPrecision;
    }

    csm::EcefLocus locus;
    locus.point = gp0;
    locus.direction.x = gp0.x - gp1.x;
    locus.direction.y = gp0.y - gp1.y;
    locus.direction.z = gp0.z - gp1.z;

    return locus;
}

const csm::CorrelationModel& SIXSensorModel::getCorrelationModel() const
{
    return mCorrelationModel;
}

std::vector<double> SIXSensorModel::getUnmodeledCrossCovariance(
        const csm::ImageCoord& pt1, const csm::ImageCoord& pt2) const
{
    // returns line and sample covariance in pixels squared
    try
    {
        // Per the CSM documentation, unmodeled error (in the CSM sense) needs
        // to roll up all errors besides the APO-related errors and the point
        // selection error.  However, there are two sources of error covariance
        // for the APO values: component and composite.  There is one component
        // covariance for each APO parameter.  The composite is a rollup of the
        // component errors at the SCP and is only a 2x2 matrix.
        //
        // The component covariances will be used directly for the parameter
        // covariance values, allowing them to be visible and editable through
        // the CSM API.  Some collections may have both component and composite
        // errors available.  In those cases, the component errors should be
        // used.
        //
        // The composite covariances cannot be unique mapped backwards to the
        // full component covariance matrix, so they are not used like that.
        // Instead, if the component errors are not available, the composite
        // errors are folded into the unmodeled error through this call.  The
        // parameter covariances in the CSM API will be all zeros.  If a
        // non-zero value is set for a parameter covariance, then the
        // calculations will switch to using component values and will ignore
        // the composite values that were originally provided in the product
        // metadata.

        const scene::Vector3& scp = mProjection->imageGridToECEF({0., 0.});
        Vector3 uGPN_ETP = scene::Utilities::computeETPNormal(scp);

        const types::RowCol<double> imagePtMeters1 = fromPixel(pt1);
        const scene::Vector3 groundPt1 = mProjection->imageToScene(imagePtMeters1, scp, uGPN_ETP);

        const types::RowCol<double> imagePtMeters2 = fromPixel(pt2);
        const scene::Vector3 groundPt2 = mProjection->imageToScene(imagePtMeters2, scp, uGPN_ETP);

        MatrixMxN<2, 2> c_ilpt_rgaz1 = mProjection->uniformUnmodeledError(groundPt1);
        MatrixMxN<2, 2> c_ilpt_rgaz2 = mProjection->uniformUnmodeledError(groundPt2);

        MatrixMxN<2, 2> unmodeledError1 = mProjection->computeSceneToImageError(groundPt1, c_ilpt_rgaz1, {});
        MatrixMxN<2, 2> unmodeledError2 = mProjection->computeSceneToImageError(groundPt2, c_ilpt_rgaz2, {});

        // Get in the right units
        const types::RowCol<double> ss = getSampleSpacing();

        math::linear::Matrix2D<double> covarP1(unmodeledError1);
        math::linear::Matrix2D<double> covarP2(unmodeledError2);

        math::linear::Matrix2D<double> crossCovar;
        math::linear::Matrix2D<double> ssScaling(
                2, 2, {1. / ss.row, 0., 0., 1. / ss.col});
        crossCovar = ssScaling * matrixSqrt(covarP1) * matrixSqrt(covarP2) *
                ssScaling;

        std::vector<double> unmodeledErrorVec(4);
        unmodeledErrorVec[0] = crossCovar[0][0];
        unmodeledErrorVec[1] = crossCovar[0][1];
        unmodeledErrorVec[2] = crossCovar[1][0];
        unmodeledErrorVec[3] = crossCovar[1][1];

        types::RowCol<double> diff{std::abs(imagePtMeters1.row - imagePtMeters2.row),
                                   std::abs(imagePtMeters1.col - imagePtMeters2.col)};

        // If optional unmodeled decorrelation block is not present, assume full
        // correlation of the covariance matrix for a point with itself, but
        // full decorrelation in all other cases.
        double zeroRow = 0.0;
        double rateRow = 0.0;
        double zeroCol = 0.0;
        double rateCol = 0.0;
        if (diff.row == 0 && diff.col == 0)
        {
            zeroRow = 1.0;
            zeroCol = 1.0;
        }

        const six::ErrorStatistics* errorStatistics = getErrorStatisticsBlock();
        if (errorStatistics && has_value(errorStatistics->unmodeled))
        {
            auto& unmodeled = value(errorStatistics->unmodeled);
            if (has_value(unmodeled.unmodeledDecorr))
            {
                zeroRow = value(value(unmodeled.unmodeledDecorr).Xrow)
                                  .corrCoefZero;
                rateRow =
                        value(value(unmodeled.unmodeledDecorr).Xrow).decorrRate;
                zeroCol = value(value(unmodeled.unmodeledDecorr).Ycol)
                                  .corrCoefZero;
                rateCol =
                        value(value(unmodeled.unmodeledDecorr).Ycol).decorrRate;
            }
        }

        double coeffRow =
                std::min(1.0, std::max(0.0, zeroRow - rateRow * diff.row));
        double coeffCol =
                std::min(1.0, std::max(0.0, zeroCol - rateCol * diff.col));
        unmodeledErrorVec[0] *= coeffRow;
        unmodeledErrorVec[1] *= ::sqrt(coeffRow * coeffCol);
        unmodeledErrorVec[2] *= ::sqrt(coeffRow * coeffCol);
        unmodeledErrorVec[3] *= coeffCol;

        return unmodeledErrorVec;
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                         ex.getMessage(),
                         "SIXSensorModel::getUnmodeledCrossCovariance");
    }
}

void SIXSensorModel::setReferencePoint(const csm::EcefCoord& )
{
    throw csm::Error(csm::Error::UNSUPPORTED_FUNCTION,
                       "Function not supported",
                       "SIXSensorModel::setReferencePoint");
}

csm::ImageCoord SIXSensorModel::groundToImageImpl(
        const csm::EcefCoord& groundPt,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    const scene::Vector3 sceneGroundPt(toVector3(groundPt));

    // TODO: Currently no way to specify desiredPrecision when calling
    //       sceneToImage()
    types::RowCol<double> imagePt =
            mProjection->sceneToImage(sceneGroundPt);

    if (isMonostatic())
    {
        // Apply adjustments from augmented sensor model
        scene::ImageLocationSensitivityMatrices ilMats = mProjection->computeImageLocationSensitivityMatrices(sceneGroundPt);
        double deltaRg = mProjection->getAdjustableParams().mParams[MONO_COMPOSITE_RG];
        double deltaAz = mProjection->getAdjustableParams().mParams[MONO_COMPOSITE_AZ];
        MatrixMxN<2, 1> ilOffset = ilMats.m_IL_SPXY * MatrixMxN<2, 1>({deltaRg, deltaAz});
        imagePt.row += ilOffset(0, 0);
        imagePt.col += ilOffset(1, 0);
    }

    const types::RowCol<double> pixelPt = toPixel(imagePt);

    Vector3 groundPlaneNormal(sceneGroundPt);
    groundPlaneNormal.normalize();
    scene::Vector3 diff = sceneGroundPt -
            mProjection->imageToScene(imagePt,
                                      sceneGroundPt,
                                      groundPlaneNormal);
    double dist = diff.norm();

    if (achievedPrecision)
    {
        *achievedPrecision = dist;
    }
    if (dist > desiredPrecision && warnings)
    {
        warnings->push_back(csm::Warning(csm::Warning::PRECISION_NOT_MET,
                                         "Requested precision not met",
                                         "SIXSensorModel::groundToImageImpl"));
    }

    return toImageCoord(pixelPt);
}

csm::ImageCoord SIXSensorModel::groundToImage(const csm::EcefCoord& groundPt,
                                              double desiredPrecision,
                                              double* achievedPrecision,
                                              csm::WarningList* warnings) const
{
    try
    {
        return groundToImageImpl(groundPt,
                                 desiredPrecision,
                                 achievedPrecision,
                                 warnings);
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::groundToImage");
    }
}

csm::ImageCoordCovar SIXSensorModel::groundToImage(
        const csm::EcefCoordCovar& groundPt,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    try
    {
        const csm::ImageCoord imagePt = groundToImageImpl(groundPt,
                                                          desiredPrecision,
                                                          achievedPrecision,
                                                          warnings);

#if 1
        // EcefCoordCovar is in meters squared, which is what SIX expects.  The
        // values can be copied through directly.
        math::linear::MatrixMxN<3, 3> c_pt_sel(0.);
        for (size_t i1 = 0; i1 < 3; i1++)
        {
            for (size_t i2 = 0; i2 < 3; i2++)
            {
                c_pt_sel(i1, i2) = groundPt.covar2d(i1, i2);
            }
        }

        MatrixMxN<2, 2> c_ilpt_rgaz =
                mProjection->uniformModeledError(toVector3(groundPt)) +
                mProjection->uniformUnmodeledError(toVector3(groundPt));

        MatrixMxN<2, 2> result = mProjection->computeSceneToImageError(
                                    toVector3(groundPt), c_ilpt_rgaz, c_pt_sel);

        csm::ImageCoordCovar csmErrorCovar;
        csmErrorCovar.line = imagePt.line;
        csmErrorCovar.samp = imagePt.samp;

        // SIX produces covariance in meters squared.  ImageCoordCovar
        // covariances are in pixels squared.  Use sample spacing to convert.
        types::RowCol<double> ss = getSampleSpacing();
        csmErrorCovar.covariance[0] = result(0, 0) / (ss.row * ss.row);
        csmErrorCovar.covariance[1] = result(0, 1) / (ss.row * ss.col);
        csmErrorCovar.covariance[2] = result(1, 0) / (ss.col * ss.row);
        csmErrorCovar.covariance[3] = result(1, 1) / (ss.col * ss.col);

        return csmErrorCovar;

#else
        const scene::Vector3 scenePt(toVector3(groundPt));
        types::RowCol<double> pixelPt(fromPixel(imagePt));
        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        MatrixMxN<7, 7> sensorCovarMono;
        for (int ii = 0; ii < 7; ii++)
        {
            for (int jj = 0; jj < 7; jj++)
            {
                sensorCovarMono(ii, jj) = getParameterCovariance(ii, jj);
            }
        }
        //auto sensorCovarMono = subsetMatrix<7,MAX_NUM_PARAMS>(mSensorCovariance);
        // m^2
        // NOTE: See mSensorCovariance member variable definition in header
        //       for why we're not computing the sensor covariance for this
        //       point
        const MatrixMxN<3, 3> userCovar(groundPt.covariance);
        const MatrixMxN<2, 7> sensorPartials = monoProj->sceneToImageSensorPartials(scenePt);
        const MatrixMxN<2, 3> imagePartials = mProjection->sceneToImagePartials(scenePt);
        const MatrixMxN<2, 2> unmodeledCovar = mProjection->getUnmodeledErrorCovariance(pixelPt);
        const MatrixMxN<2, 2> errorCovar =
                unmodeledCovar +
                (imagePartials * userCovar * imagePartials.transpose()) +
                (sensorPartials * sensorCovarMono * sensorPartials.transpose());
        csm::ImageCoordCovar csmErrorCovar;
        csmErrorCovar.line = imagePt.line;
        csmErrorCovar.samp = imagePt.samp;

        types::RowCol<double> ss = getSampleSpacing();
        csmErrorCovar.covariance[0] = errorCovar[0][0] / (ss.row * ss.row);
        csmErrorCovar.covariance[1] = errorCovar[0][1] / (ss.row * ss.col);
        csmErrorCovar.covariance[2] = errorCovar[1][0] / (ss.row * ss.col);
        csmErrorCovar.covariance[3] = errorCovar[1][1] / (ss.col * ss.col);
        return csmErrorCovar;
#endif
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::groundToImage");
    }
}

csm::EcefCoord SIXSensorModel::imageToGround(const csm::ImageCoord& imagePt,
                                             double height,
                                             double desiredPrecision,
                                             double* achievedPrecision,
                                             csm::WarningList* warnings) const
{
    try
    {
        const types::RowCol<double> imagePtMeters = fromPixel(imagePt);

        scene::Vector3 groundPt =
                mProjection->imageToScene(imagePtMeters, height);

        if (isMonostatic())
        {
            // Apply adjustments from augmented sensor model
            scene::ImageLocationSensitivityMatrices ilMats = mProjection->computeImageLocationSensitivityMatrices(groundPt);
            MatrixMxN<2, 1> ilOffset = ilMats.m_IL_SPXY * MatrixMxN<2, 1>({mMonoCompositeRg, mMonoCompositeAz});

            types::RowCol<double> imageGridPointOffset;
            imageGridPointOffset.row = imagePtMeters.row + ilOffset(0, 0);
            imageGridPointOffset.col = imagePtMeters.col + ilOffset(1, 0);

            groundPt = mProjection->imageToScene(imageGridPointOffset, height);
        }

        const scene::ECEFToLLATransform ecefToLatLon;
        const LatLonAlt groundPtLatLon = ecefToLatLon.transform(groundPt);

        const double achievedError = std::abs(groundPtLatLon.getAlt() - height);
        if (achievedPrecision)
        {
            *achievedPrecision = achievedError;
        }
        if (achievedError > desiredPrecision && warnings)
        {
            warnings->push_back(csm::Warning(csm::Warning::PRECISION_NOT_MET,
                                             "Requested precision not met",
                                             "SIXSensorModel::imageToGround"));
        }

        return toEcefCoord(groundPt);
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::imageToGround");
    }
}

csm::EcefCoordCovar SIXSensorModel::imageToGround(
        const csm::ImageCoordCovar& imagePt,
        double height,
        double heightVariance,
        double desiredPrecision,
        double* achievedPrecision,
        csm::WarningList* warnings) const
{
    try
    {
        const csm::EcefCoord groundPt = imageToGround(imagePt,
                                                      height,
                                                      desiredPrecision,
                                                      achievedPrecision,
                                                      warnings);

        types::RowCol<double> ss = getSampleSpacing();
#if 1
        // ImageCoordCovar covariances are in pixels squared.  SIX expects
        // covariance in meters squared.  Use sample spacing to convert.
        MatrixMxN<2, 2> c_il_sel;
        c_il_sel(0, 0) = imagePt.covar2d(0, 0) * (ss.row * ss.row);
        c_il_sel(0, 1) = imagePt.covar2d(0, 1) * (ss.row * ss.col);
        c_il_sel(1, 0) = imagePt.covar2d(1, 0) * (ss.col * ss.row);
        c_il_sel(1, 1) = imagePt.covar2d(1, 1) * (ss.col * ss.col);

        MatrixMxN<2, 2> c_ilpt_rgaz =
                mProjection->uniformModeledError(toVector3(groundPt)) +
                mProjection->uniformUnmodeledError(toVector3(groundPt));

        MatrixMxN<3, 3> result = mProjection->computeImageToSceneError(
                                    toVector3(groundPt), c_ilpt_rgaz, c_il_sel, heightVariance);

        csm::EcefCoordCovar csmErrorCovar;
        csmErrorCovar.x = groundPt.x;
        csmErrorCovar.y = groundPt.y;
        csmErrorCovar.z = groundPt.z;
        for (size_t ii = 0; ii < 3; ++ii)
        {
            for (size_t jj = 0; jj < 3; ++jj)
            {
                csmErrorCovar.covariance[ii * 3 + jj] = result(ii, jj);
            }
        }

        return csmErrorCovar;

#else
        const double a = scene::WGS84EllipsoidModel::EQUATORIAL_RADIUS_METERS;
        const double b = scene::WGS84EllipsoidModel::POLAR_RADIUS_METERS;
        const scene::Vector3 scenePt(toVector3(groundPt));
        types::RowCol<double> pixelPt(fromPixel((csm::ImageCoord&) imagePt));


        MatrixMxN<7, 7> sensorCovarMono;
        for (int ii = 0; ii < 7; ii++)
        {
            for (int jj = 0; jj < 7; jj++)
            {
                sensorCovarMono(ii, jj) = getParameterCovariance(ii, jj);
            }
        }

        // NOTE: See mSensorCovariance member variable definition in header
        //       for why we're not computing the sensor covariance for this
        //       point
        const MatrixMxN<2, 2> userCovar(imagePt.covariance);
        MatrixMxN<2, 2> unmodeledCovar = mProjection->getUnmodeledErrorCovariance(pixelPt);
        MatrixMxN<2, 3> groundPartials = mProjection->sceneToImagePartials(scenePt);
        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        MatrixMxN<2, 7> sensorPartials = monoProj->sceneToImageSensorPartials(scenePt);

        math::linear::MatrixMxN<10, 10> fullCovar(0.0);
        unmodeledCovar = unmodeledCovar + userCovar;
        fullCovar.addInPlace(unmodeledCovar, 0, 0);
        fullCovar[2][2] = heightVariance;
        fullCovar.addInPlace(sensorCovarMono, 3, 3);
        for (size_t ii = 0; ii < 3; ++ii)
        {
            groundPartials[0][ii] /= ss.row;
            groundPartials[1][ii] /= ss.col;
        }

        for (size_t ii = 0; ii < 7; ++ii)
        {
            sensorPartials[0][ii] /= ss.row;
            sensorPartials[1][ii] /= ss.col;
        }

        math::linear::MatrixMxN<3, 3> B(0.0);
        B.addInPlace(groundPartials, 0, 0);
        B[2][0] = 2 * groundPt.x / square(a + height);
        B[2][1] = 2 * groundPt.y / square(a + height);
        B[2][2] = 2 * groundPt.z / square(b + height);

        math::linear::MatrixMxN<3, 10> A(0.0);
        A[2][2] = -2.0 * ((square(groundPt.x) + square(groundPt.y)) / cube(a + height) +
                square(groundPt.z) / cube(b + height));
        A.addInPlace(sensorPartials, 0, 3);
        A[0][0] = A[1][1] = 1.0;

        const MatrixMxN<3, 3> Q = A * fullCovar * A.transpose();

        const MatrixMxN<3, 3> Qinv = inverse(Q);

        const MatrixMxN<3, 3> imageToGroundCovarInv =
                B.transpose() * Qinv * B;

        const MatrixMxN<3, 3> errorCovar =
                inverse(imageToGroundCovarInv);

        csm::EcefCoordCovar csmErrorCovar;
        csmErrorCovar.x = groundPt.x;
        csmErrorCovar.y = groundPt.y;
        csmErrorCovar.z = groundPt.z;
        for (size_t ii = 0; ii < 3; ++ii)
        {
            for (size_t jj = 0; jj < 3; ++jj)
            {
                csmErrorCovar.covariance[ii * 3 + jj] = errorCovar[ii][jj];
            }
        }

        return csmErrorCovar;
#endif
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::imageToGround");
    }
}

csm::EcefLocus SIXSensorModel::imageToRemoteImagingLocus(
        const csm::ImageCoord& ,
        double ,
        double* ,
        csm::WarningList* ) const
{
    throw csm::Error(csm::Error::UNSUPPORTED_FUNCTION,
                       "Function not supported",
                       "SIXSensorModel::imageToRemoteImagingLocus");
}

csm::EcefVector SIXSensorModel::getIlluminationDirection(
        const csm::EcefCoord& groundPt) const
{
    const scene::Vector3 groundPos(toVector3(groundPt));

    scene::Vector3 illumVec = groundPos - mGeometry->getARPPosition();
    illumVec.normalize();

    return toEcefVector(illumVec);
}

double SIXSensorModel::getImageTime(const csm::ImageCoord& imagePt) const
{
    try
    {
        return mProjection->computeImageTime(fromPixel(imagePt));
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::getImageTime");
    }
}

csm::EcefCoord
SIXSensorModel::getSensorPosition(const csm::ImageCoord& imagePt) const
{
    try
    {
        const double time = mProjection->computeImageTime(fromPixel(imagePt));

        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        auto* biProj = dynamic_cast<scene::bistatic::ProjectionModel*>(mProjection.get());

        if (monoProj)
        {
            return toEcefCoord(monoProj->computeARPPosition(time));
        }
        else if (biProj)
        {
            Vector3 grpCOA;
            Vector3 txPosCOA, txVelCOA;
            Vector3 rxPosCOA, rxVelCOA;
            double tCOA, txCOA, rxCOA;

            biProj->computeAPCPosVel(tCOA, txCOA, rxCOA,
                                     grpCOA,
                                     txPosCOA, txVelCOA,
                                     rxPosCOA, rxVelCOA);

            Vector3 bistaticPos = (txPosCOA + rxPosCOA) / 2.;
            return toEcefCoord(bistaticPos);
        }
        else
        {
            throw csm::Error(csm::Error::UNKNOWN_ERROR,
                    "Unrecognized collection type",
                    "SIXSensorModel::getSensorPosition");
        }
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::getSensorPosition");
    }
}

csm::EcefCoord SIXSensorModel::getSensorPosition(double time) const
{
    try
    {
        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        auto* biProj = dynamic_cast<scene::bistatic::ProjectionModel*>(mProjection.get());

        if (monoProj)
        {
            return toEcefCoord(monoProj->computeARPPosition(time));
        }
        else if (biProj)
        {
            Vector3 grpCOA;
            Vector3 txPosCOA, txVelCOA;
            Vector3 rxPosCOA, rxVelCOA;
            double tCOA, txCOA, rxCOA;

            biProj->computeAPCPosVel(tCOA, txCOA, rxCOA,
                                     grpCOA,
                                     txPosCOA, txVelCOA,
                                     rxPosCOA, rxVelCOA);

            Vector3 bistaticPos = (txPosCOA + rxPosCOA) / 2.;
            return toEcefCoord(bistaticPos);
        }
        else
        {
            throw csm::Error(csm::Error::UNKNOWN_ERROR,
                    "Unrecognized collection type",
                    "SIXSensorModel::getSensorPosition");
        }
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::getSensorPosition");
    }
}

csm::EcefVector
SIXSensorModel::getSensorVelocity(const csm::ImageCoord& imagePt) const
{
    try
    {
        const double time = mProjection->computeImageTime(fromPixel(imagePt));

        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        auto* biProj = dynamic_cast<scene::bistatic::ProjectionModel*>(mProjection.get());

        if (monoProj)
        {
            return toEcefVector(monoProj->computeARPPosition(time));
        }
        else if (biProj)
        {
            Vector3 grpCOA;
            Vector3 txPosCOA, txVelCOA;
            Vector3 rxPosCOA, rxVelCOA;
            double tCOA, txCOA, rxCOA;

            biProj->computeAPCPosVel(tCOA, txCOA, rxCOA,
                                     grpCOA,
                                     txPosCOA, txVelCOA,
                                     rxPosCOA, rxVelCOA);

            Vector3 bistaticVel = (txVelCOA + rxVelCOA) / 2.;
            return toEcefVector(bistaticVel);
        }
        else
        {
            throw csm::Error(csm::Error::UNKNOWN_ERROR,
                    "Unrecognized collection type",
                    "SIXSensorModel::getSensorPosition");
        }
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::getSensorVelocity");
    }
}

csm::EcefVector SIXSensorModel::getSensorVelocity(double time) const
{
    try
    {
        auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
        auto* biProj = dynamic_cast<scene::bistatic::ProjectionModel*>(mProjection.get());

        if (monoProj)
        {
            return toEcefVector(monoProj->computeARPPosition(time));
        }
        else if (biProj)
        {
            Vector3 grpCOA;
            Vector3 txPosCOA, txVelCOA;
            Vector3 rxPosCOA, rxVelCOA;
            double tCOA, txCOA, rxCOA;

            biProj->computeAPCPosVel(tCOA, txCOA, rxCOA,
                                     grpCOA,
                                     txPosCOA, txVelCOA,
                                     rxPosCOA, rxVelCOA);

            Vector3 bistaticVel = (txVelCOA + rxVelCOA) / 2.;
            return toEcefVector(bistaticVel);
        }
        else
        {
            throw csm::Error(csm::Error::UNKNOWN_ERROR,
                    "Unrecognized collection type",
                    "SIXSensorModel::getSensorPosition");
        }
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           ex.getMessage(),
                           "SIXSensorModel::getSensorVelocity");
    }
}

static std::string getSchemaPath(std::vector<std::string>& mSchemaDirs)
{
    // OK, but you better have your schema path set then
    std::string schemaPath;
    try
    {
        schemaPath = six::getSchemaPath(mSchemaDirs, true /*tryToExpandIfNotFound*/);
    }
    catch (const except::IOException&)
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
            "Must specify SICD schema path via "
            "Plugin::getDataDirectory() or " +
            std::string(six::SCHEMA_PATH) + " environment variable",
            "SIXSensorModel::setSchemaDir");
    }

    if (schemaPath.empty())
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
            std::string(six::SCHEMA_PATH) +
            " environment variable is set but is empty",
            "SIXSensorModel::setSchemaDir");
    }
    return schemaPath;
}
void SIXSensorModel::setSchemaDir(const std::string& dataDir)
{
    sys::OS os;
    if (dataDir.empty())
    {
        mSchemaDirs.clear();

        // OK, but you better have your schema path set then
        std::string schemaPath = getSchemaPath(mSchemaDirs);
        assert(!schemaPath.empty());
    }
    else
    {
        std::vector<std::string> dataDirs = str::split(dataDir, ";");

        std::vector<std::string> result;
        for (std::string& thisDataDir : dataDirs)
        {
            const auto schemaDir = fs::path(thisDataDir) / "schema" / "six";
            if (fs::exists(schemaDir))
            {
                result.push_back(schemaDir.string());
            }

            // We will also allow pointing directly to a schema directory for a
            // particular module (SICD or SIDD) to allow the CSM plugin unit tests
            // to function properly.
            const auto schemaFile1 =
                    fs::path(thisDataDir) / "SICD_schema_V0.5.0_2011_01_12.xsd";
            const auto schemaFile2 =
                    fs::path(thisDataDir) / "SIDD_schema_V2.0.0_2020_06_02.xsd";
            if (fs::exists(schemaFile1) || fs::exists(schemaFile2))
            {
                result.push_back(thisDataDir);
            }
        }

        if (!result.empty())
        {
            mSchemaDirs = result;
            return;
        }

        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                         "No schema directories found in '" + dataDir + "'",
                         "SIXSensorModel::setSchemaDir");
    }
}

std::vector<double> SIXSensorModel::getCrossCovarianceMatrix(
        const GeometricModel& comparisonModel,
        csm::param::Set pSet,
        const GeometricModelList& otherModels) const
{
    const std::vector<int> paramSetP1 = getParameterSetIndices(pSet);
    const std::vector<int> paramSetP2 =
            comparisonModel.getParameterSetIndices(pSet);
    std::vector<double> returnVal(paramSetP1.size() * paramSetP2.size(),
                                  0.0);

    if (comparisonModel.getPlatformIdentifier() == getPlatformIdentifier())
    {
        const SIXSensorModel& comparisonSIXModel =
                (const SIXSensorModel&)comparisonModel;

        const bool selfCovar = (this == &comparisonSIXModel);
        if (selfCovar)
        {
            for (size_t jj = 0; jj < paramSetP1.size(); jj++)
            {
                for (size_t kk = 0; kk < paramSetP1.size(); kk++)
                {
                    returnVal[paramSetP2.size() * paramSetP1[jj] +
                              paramSetP2[kk]] = getParameterCovariance(jj, kk);
                }
            }
            return returnVal;
        }

        const size_t numGroups = mProjection->getAdjustableParams().getNumGroups();
        const six::DateTime timeP1 = getReferenceDateAndTimeImpl();
        const six::DateTime timeP2 =
                comparisonSIXModel.getReferenceDateAndTimeImpl();
        const double time =
                0.001 * (timeP1.getTimeInMillis() - timeP2.getTimeInMillis());
        std::vector<size_t> m(numGroups);

        for (size_t ii = 0; ii < numGroups; ++ii)
        {
            m[ii] = 0;
            const double corrCoeff = getCorrelationCoefficient(ii, time);
            for (size_t jj = 0; jj < paramSetP1.size(); ++jj)
            {
                if (getCorrelationParameterGroup(paramSetP1[jj]) == ii)
                {
                    ++m[ii];
                }
            }
            math::linear::Matrix2D<double> covarP1(m[ii], m[ii], 0.0);
            math::linear::Matrix2D<double> covarP2(m[ii], m[ii], 0.0);
            size_t jjP = 0;
            size_t kkP = 0;
            for (size_t jj = 0; jj < paramSetP1.size(); ++jj)
            {
                kkP = 0;
                if (getCorrelationParameterGroup(paramSetP1[jj]) == ii)
                {
                    for (size_t kk = 0; kk < paramSetP1.size(); ++kk)
                    {
                        if (getCorrelationParameterGroup(paramSetP1[kk]) == ii)
                        {
                            covarP1[jjP][kkP] = getParameterCovariance(jj, kk);
                            covarP2[jjP][kkP] =
                                    comparisonModel.getParameterCovariance(jj, kk);
                            ++kkP;
                        }
                    }
                    ++jjP;
                }
            }
            math::linear::Matrix2D<double> crossCovar;
            crossCovar = matrixSqrt(covarP1) * matrixSqrt(covarP2);
            crossCovar.scale(corrCoeff);

            jjP = 0;
            kkP = 0;
            for (size_t jj = 0; jj < paramSetP1.size(); ++jj)
            {
                kkP = 0;
                if (getCorrelationParameterGroup(paramSetP1[jj]) == ii)
                {
                    for (size_t kk = 0; kk < paramSetP1.size(); ++kk)
                    {
                        if (getCorrelationParameterGroup(paramSetP1[kk]) == ii)
                        {
                            returnVal[paramSetP2.size() * jj + kk] =
                                    crossCovar(jjP, kkP);
                            ++kkP;
                        }
                    }
                    ++jjP;
                }
            }
        }
    }

    return returnVal;
}

size_t SIXSensorModel::getCorrelationParameterGroup(size_t smParamIndex) const
{
    return mProjection->getAdjustableParams().group(
            static_cast<scene::AdjustableParams::ParamsEnum>(smParamIndex));
}

double SIXSensorModel::getCorrelationCoefficient(size_t cpGroupIndex,
                                                 double deltaTime) const
{
    const scene::Errors errors = mProjection->getErrors();
    switch (cpGroupIndex)
    {
    case 0:
    {
        const double coeff = errors.mPositionCorrCoefZero -
                errors.mPositionDecorrRate * std::abs(deltaTime);
        return std::min(1.0, std::max(0.0, coeff));
    }
    case 1:
    {
        const double coeff = errors.mRangeCorrCoefZero -
                errors.mRangeDecorrRate * std::abs(deltaTime);
        return std::min(1.0, std::max(0.0, coeff));
    }
    default:
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE,
                         FmtX("Invalid index %d in function call", cpGroupIndex),
                         "SIXSensorModel::getCorrelationCoefficient");
    }
}

DataType SIXSensorModel::getDataType(const csm::Des& des)
{
    // This should be the length of everything up to the user-defined section
    static const size_t DES_SUBHEADER_LENGTH = 200;
    const std::string& subheader = des.subHeader();
    if (subheader.length() < DES_SUBHEADER_LENGTH)
    {
        return DataType::NOT_SET;
    }

    // Pull out DESID
    std::string desid = subheader.substr(NITF_DE_SZ, NITF_DESTAG_SZ);
    str::trim(desid);

    // Pull out DESSHL
    // This is the last 4 byte field in the first 200 bytes
    const size_t desshl = six::toType<size_t>(
            subheader.substr(DES_SUBHEADER_LENGTH - NITF_DESSHL_SZ,
                             NITF_DESSHL_SZ));

    // For newer SICDs/SIDDs, we have XML_DATA_CONTENT which contains DESSHSI
    // which we also need to use
    // If we've got it, grab it
    // Otherwise, leave it as an empty string - NITFReadControl won't be using
    // it
    static const size_t DESSHSI_OFFSET = DES_SUBHEADER_LENGTH + 73;
    static const size_t DESSHSI_LENGTH = 60;

    std::string desshsi;
    if (subheader.length() >= DESSHSI_OFFSET + DESSHSI_LENGTH)
    {
        desshsi = subheader.substr(DESSHSI_OFFSET, DESSHSI_LENGTH);
        str::trim(desshsi);
    }

    return NITFReadControl::getDataType(desid, desshl, desshsi, desid);
}

void SIXSensorModel::reinitialize(SIXSensorModelState& state)
{
    /*
     * Set all parameter types to REAL if they represent actual APO values from
     * the SICD/SIDD metadata, or NONE otherwise.  This plugin does not use the
     * types for anything but callers can query and set them through other
     * functions.  Values set in this loop only apply to first initializations
     * from a SICD/SIDD file.  Reinitialization from a state string will trigger
     * the override conditions below and the parameter types will be re-set from
     * the state object.
     */
    bool haveAPOs = mProjection->getAdjustableParams().hasValues();

    mProjection->populateUniformErrorModel();

    for (size_t idx = 0; idx < state.MAX_NUM_PARAMS; idx++)
    {
        mAdjustableTypes[idx] = csm::param::REAL;
    }

    mMonoCompositeRg = 0.;
    mMonoCompositeAz = 0.;

    /*
     * Prior versions of the state string were intended to be used with a
     * different error propagation algorithm.  These versions put the sensor
     * covariance values into the model parameter covariance matrix.
     */
    bool useCovarOverride = true;
    if (state.getStateVersion() < 2 && state.getOverrideParameterCovariance())
    {
        // Older, non-versioned state strings are always monostatic
        if (getNumParameters() != 7)
        {
            throw except::Exception("Non-versioned state string must be monostatic");
        }

        bool matching = true;
        math::linear::MatrixMxN<7, 7> v1covar = getSensorCovarianceV1();
        for (size_t idx1 = 0; idx1 < getNumParameters(); idx1++)
        {
            for (size_t idx2 = 0; idx2 < getNumParameters(); idx2++)
            {
                matching &= (state.getParameterCovariance(idx1, idx2) == v1covar(idx1, idx2));
            }
        }

        if (matching)
        {
            /*
             * The state string contained unmodified covariance values.  We can
             * update to this sensor model version by ignoring the covariance
             * values in the state string and letting the model recompute the
             * covariance values.
             */
            useCovarOverride = false;
        }
        else
        {
            throw except::Exception(
                "Current CSM model version does not support loading older CSM "
                "model versions with modified covariance values");
        }
    }

    if (state.getOverrideParameters())
    {
        for (size_t idx = 0; idx < state.MAX_NUM_PARAMS; idx++)
        {
            // TODO: It would be nice to use setParameterValue but it has a
            // range check on the index, and this loop resets every parameter
            // value, even the unused ones
            if (isMonostatic() && idx == MONO_COMPOSITE_RG)
            {
                mMonoCompositeRg = state.getAdjustableValue(idx);
            }
            else if (isMonostatic() && idx == MONO_COMPOSITE_AZ)
            {
                mMonoCompositeAz = state.getAdjustableValue(idx);
            }
            else
            {
                mProjection->getAdjustableParams().mParams[idx] =
                        state.getAdjustableValue(idx);
            }
            mAdjustableTypes[idx] = state.getAdjustableType(idx);
        }
    }

    if (useCovarOverride && state.getOverrideParameterCovariance())
    {
        for (size_t idx1 = 0; idx1 < getNumParameters(); idx1++)
        {
            for (size_t idx2 = 0; idx2 < getNumParameters(); idx2++)
            {
                setParameterCovariance(idx1, idx2, state.getParameterCovariance(idx1, idx2));
            }
        }
    }
}

math::linear::MatrixMxN<7, 7> SIXSensorModel::getSensorCovarianceV1()
{
    /*
     * This function returns the sensor covariance matrix that a prior version
     * of the CSM plugin would have returned.  It is used for determining if a
     * state string contains an unmodified covariance matrix and hence can be
     * migrated to the current version successfully.
     */

    auto* monoProj = dynamic_cast<scene::monostatic::ProjectionModel*>(mProjection.get());
    math::linear::MatrixMxN<7, 7> sensorCovariance =
            monoProj->getErrorCovariance(mGeometry->getReferencePosition());

    // If no covariance matrix is available due to lack of error statistics,
    // or if any diagonal values are 0, use nominal values.  This will allow
    // the adjustable parameters to still be set and used.
    if (sensorCovariance[0][0] <= 0.0)
        sensorCovariance[0][0] = 10.0;

    if (sensorCovariance[1][1] <= 0.0)
        sensorCovariance[1][1] = 10.0;

    if (sensorCovariance[2][2] <= 0.0)
        sensorCovariance[2][2] = 10.0;

    if (sensorCovariance[3][3] <= 0.0)
        sensorCovariance[3][3] = 0.1;

    if (sensorCovariance[4][4] <= 0.0)
        sensorCovariance[4][4] = 0.1;

    if (sensorCovariance[5][5] <= 0.0)
        sensorCovariance[5][5] = 0.1;

    if (sensorCovariance[6][6] <= 0.0)
        sensorCovariance[6][6] = 0.1;

    return sensorCovariance;
}
}
}
