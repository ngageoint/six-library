/* =========================================================================
 * This file is part of six-c++
 * =========================================================================
 *
 * (C) Copyright 2026 The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
 *
 * six-c++ is free software; you can redistribute it and/or modify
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

#include <iostream>
#include <string>
#include <std/filesystem>

#include <import/sys.h>
#include <six/sicd/Utilities.h>

#include "TestCase.h"


constexpr bool debugPrint = false;

namespace fs = std::filesystem;

std::unique_ptr<six::sicd::ComplexData> getComplexData(const std::string& sicdName)
{
    static const auto modulePath = std::filesystem::path("croppedNitfs") / "SICD";
    const auto sicdPathname = six::testing::getModuleFile(modulePath, sicdName);

    std::vector<std::string> schemaPaths;
    return six::sicd::Utilities::getComplexData(sicdPathname.string(), schemaPaths);
}

std::unique_ptr<scene::ProjectionModel> buildProjectionModel(
    std::unique_ptr<six::sicd::ComplexData>& complexData)
{
    std::unique_ptr<scene::SceneGeometry> geom(six::sicd::Utilities::getSceneGeometry(complexData.get()));

    std::unique_ptr<scene::ProjectionModel> projection(six::sicd::Utilities::getProjectionModel(complexData.get(), geom.get()));

    projection->populateUniformErrorModel();

    return projection;
}

void addComposite(six::ErrorStatistics* errorStats)
{
    errorStats->compositeSCP.reset(new six::CompositeSCP(six::CompositeSCP::RG_AZ));
    errorStats->compositeSCP->xErr = 5;
    errorStats->compositeSCP->xyErr = 0.1;
    errorStats->compositeSCP->yErr = 6;
}

void addComponents(six::ErrorStatistics* errorStats)
{
    errorStats->components.reset(new six::Components());
    errorStats->components->posVelError.reset(new six::PosVelError());
    errorStats->components->posVelError->p1 = 1.;
    errorStats->components->posVelError->p2 = 2.;
    errorStats->components->posVelError->p3 = 3.;
    errorStats->components->posVelError->v1 = 0.1;
    errorStats->components->posVelError->v2 = 0.2;
    errorStats->components->posVelError->v3 = 0.3;
    errorStats->components->posVelError->corrCoefs.reset(new six::CorrCoefs());
    errorStats->components->posVelError->corrCoefs->p2v1 = 0.5;
    errorStats->components->posVelError->frame = six::FrameType::ECF;
    errorStats->components->radarSensor.reset(new six::RadarSensor());
    errorStats->components->radarSensor->rangeBias = 4;
    errorStats->components->tropoError.reset(new six::TropoError());
    errorStats->components->tropoError->tropoRangeVertical = 1.0;
    errorStats->components->ionoError.reset(new six::IonoError());
    errorStats->components->ionoError->ionoRangeVertical = 1.0;
    errorStats->components->ionoError->ionoRangeRateVertical = 0.1;
    errorStats->components->ionoError->ionoRgRgRateCC = 0.2;
}

void addUnmodeled(six::ErrorStatistics* errorStats)
{
    errorStats->unmodeled = six::Unmodeled();
    auto& unmodeled = six::value(errorStats->unmodeled);
    unmodeled.Xrow = 1.7;
    unmodeled.Ycol = 1.8;
    unmodeled.XrowYcol = -0.86;
}

void addApo(six::ErrorStatistics* errorStats)
{
    errorStats->adjustableParameterOffsets.reset(new six::AdjustableParameterOffsets());
    auto& apos = value(errorStats->adjustableParameterOffsets);
    apos->arpPosSCPCOA = {10., 11., 12.};
    apos->arpVel = {0.11, 0.12, 0.13};
    apos->txTimeSCPCOA = 0.000015;
    apos->rcvTimeSCPCOA = 0.000014;
}

void addApoComponents(six::ErrorStatistics* errorStats)
{
    errorStats->adjustableParameterOffsets->apoError.reset(new math::linear::MatrixMxN<8,8>());
    auto& apoError = *errorStats->adjustableParameterOffsets->apoError.get();
    for (size_t i1 = 0; i1 < 6; i1++)
    {
        apoError(i1, i1) = i1 / 10. + 1;
        for (size_t i2 = i1 + 1; i2 < 6; i2++)
        {
            double val = ((double)i1 - (double)i2) / 100. + 1.;
            apoError(i1, i2) = val;
            apoError(i2, i1) = val;
        }
    }

    apoError(6, 6) = 1e-9;
    apoError(7, 7) = 2e-9;
}

void addApoComposite(six::ErrorStatistics* errorStats)
{
    errorStats->adjustableParameterOffsets->compositeSCP.reset(new six::CompositeSCP(six::CompositeSCP::RG_AZ));
    auto& compositeSCP = errorStats->adjustableParameterOffsets->compositeSCP;
    compositeSCP->xErr = 5.;
    compositeSCP->xyErr = 0.2;
    compositeSCP->yErr = 6.;
}

void compareResultsSingle(const std::string& testName, bool useApo, scene::ProjectionModel* proj, const scene::Vector3& pt, const double absTol, double relTol)
{
    MatrixMxN<2, 2> c_ilpt_rgaz;
    if (useApo)
    {
        c_ilpt_rgaz = proj->computeErrorApo(pt);
    }
    else
    {
        c_ilpt_rgaz = proj->computeErrorNoApo(pt);
    }
    auto c_ilpt_rgaz_uniform = proj->uniformModeledError(pt) + proj->uniformUnmodeledError(pt);

    if (debugPrint)
    {
        std::cout << testName << std::endl;
        std::cout << "[0,0]: " << c_ilpt_rgaz_uniform(0, 0) << " " << c_ilpt_rgaz(0, 0) << " " << c_ilpt_rgaz_uniform(0, 0) - c_ilpt_rgaz(0, 0) << std::endl;
        std::cout << "[0,1]: " << c_ilpt_rgaz_uniform(0, 1) << " " << c_ilpt_rgaz(0, 1) << " " << c_ilpt_rgaz_uniform(0, 1) - c_ilpt_rgaz(0, 1) << std::endl;
        std::cout << "[1,0]: " << c_ilpt_rgaz_uniform(1, 0) << " " << c_ilpt_rgaz(1, 0) << " " << c_ilpt_rgaz_uniform(1, 0) - c_ilpt_rgaz(1, 0) << std::endl;
        std::cout << "[1,1]: " << c_ilpt_rgaz_uniform(1, 1) << " " << c_ilpt_rgaz(1, 1) << " " << c_ilpt_rgaz_uniform(1, 1) - c_ilpt_rgaz(1, 1) << std::endl;
        std::cout << std::endl;
    }

    for (size_t i1 = 0; i1 < 2; i1++)
    {
        for (size_t i2 = 0; i2 < 2; i2++)
        {
            double tol = std::max(absTol, std::abs(c_ilpt_rgaz(i1, i2)) * relTol);
            TEST_ASSERT_ALMOST_EQ_EPS(c_ilpt_rgaz_uniform(i1, i2), c_ilpt_rgaz(i1, i2), tol);
        }
    }
}

void compareResults(const std::string& testName, bool useApo, scene::ProjectionModel* proj, const scene::Vector3& refPt, const double absTol, double relTol)
{
    compareResultsSingle(testName, useApo, proj, refPt, absTol, relTol);
    compareResultsSingle(testName, useApo, proj, proj->imageToScene({-1000., -1000.}, 0.), absTol, relTol);
    compareResultsSingle(testName, useApo, proj, proj->imageToScene({-1000., +1000.}, 0.), absTol, relTol);
    compareResultsSingle(testName, useApo, proj, proj->imageToScene({+1000., +1000.}, 0.), absTol, relTol);
    compareResultsSingle(testName, useApo, proj, proj->imageToScene({+1000., -1000.}, 0.), absTol, relTol);
}

TEST_CASE(testMonostaticNoApo)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    auto complexData = getComplexData(sicdName);

    std::unique_ptr<scene::SceneGeometry> geom(six::sicd::Utilities::getSceneGeometry(complexData.get()));
    const auto refPt = geom->getReferencePosition();

    std::unique_ptr<scene::ProjectionModel> proj;

    constexpr double absTol = 1e-3;
    constexpr double relTol = 1e-3;

    constexpr double exactAbsTol = 1e-6;
    constexpr double exactRelTol = 1e-6;

    /********** No APO, no error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());

    proj = buildProjectionModel(complexData);
    MatrixMxN<2, 2> c_ilpt_rgaz_uniform = proj->uniformModeledError(refPt) + proj->uniformUnmodeledError(refPt);

    // Uniform model will never return all-zero results
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 1), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 1), 0.);

    /********** No APO, composite SCP only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addComposite(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite1", 0, proj.get(), refPt, absTol, relTol);

    /********** No APO, composite with ignored unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addComposite(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite2", 0, proj.get(), refPt, absTol, relTol);

    /********** No APO, component only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addComponents(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component1", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** No APO, component with unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component2", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** No APO, all error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());

    // Should ignore composite and be an exact match
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_all", 0, proj.get(), refPt, exactAbsTol, exactRelTol);
}

TEST_CASE(testMonostaticWithApo)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    auto complexData = getComplexData(sicdName);

    std::unique_ptr<scene::SceneGeometry> geom(six::sicd::Utilities::getSceneGeometry(complexData.get()));
    const auto refPt = geom->getReferencePosition();

    std::unique_ptr<scene::ProjectionModel> proj;

    constexpr double absTol = 1e-3;
    constexpr double relTol = 1e-3;

    constexpr double exactAbsTol = 1e-6;
    constexpr double exactRelTol = 1e-6;

    /********** With APO, no error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());

    proj = buildProjectionModel(complexData);
    MatrixMxN<2, 2> c_ilpt_rgaz_uniform = proj->uniformModeledError(refPt) + proj->uniformUnmodeledError(refPt);

    // Uniform model will never return all-zero results
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 1), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 1), 0.);

    /********** With APO, composite SCP only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite1", 0, proj.get(), refPt, absTol, relTol);

    /********** With APO, composite with ignored unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite2", 0, proj.get(), refPt, absTol, relTol);

    /********** With APO, component only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComponents(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component1", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, component with unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component2", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, all non-APO error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());

    // Should ignore composite and be an exact match
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_all", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, with APO component **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());
    addApoComponents(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_apo_component", 1, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, with APO composite **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());
    addApoComposite(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_apo_composite", 1, proj.get(), refPt, absTol, relTol);

    /********** With APO, APO component with ignored APO composite **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addApo(complexData->errorStatistics.get());
    addComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addComposite(complexData->errorStatistics.get());
    addApoComponents(complexData->errorStatistics.get());
    addApoComposite(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_apo_all", 1, proj.get(), refPt, exactAbsTol, exactRelTol);
}

void addBistaticComposite(six::ErrorStatistics* errorStats)
{
    errorStats->bistaticCompositeSCP.reset(new six::BistaticCompositeSCP());
    errorStats->bistaticCompositeSCP->rAvg = 5;
    errorStats->bistaticCompositeSCP->rAvgRdotAvg = 0.1;
    errorStats->bistaticCompositeSCP->rdotAvg = 1e-3;
}

template<size_t M>
math::linear::MatrixMxN<M,M> random_covariance_matrix(std::mt19937& rng)
{
    math::linear::MatrixMxN<M,M> mat;
    for (size_t ii = 0; ii < M; ii++)
    {
        for (size_t jj = ii; jj < M; jj++)
        {
            auto val = ((rng() % 1024) - 512.) / 32.;
            if (ii == jj)
                mat(ii, jj) = abs(val);
            else
            {
                mat(jj,ii) = mat(ii, jj) = val * 0.1;
            }
        }
    }
    return mat;
}

void addBistaticComponents(six::ErrorStatistics* errorStats)
{
    errorStats->bistaticComponents.reset(new six::BistaticComponents());

    std::mt19937 rng(1357);

    errorStats->bistaticComponents->posVelError.txFrame = six::FrameType::ECF;
    errorStats->bistaticComponents->posVelError.rcvFrame = six::FrameType::ECF;

    errorStats->bistaticComponents->posVelError.txPVCov = random_covariance_matrix<6>(rng);
    errorStats->bistaticComponents->posVelError.rcvPVCov = random_covariance_matrix<6>(rng);
    errorStats->bistaticComponents->posVelError.txRcvPVXCov = random_covariance_matrix<6>(rng);

    errorStats->bistaticComponents->atmosphericError.txSCP = 1.7e-6;
    errorStats->bistaticComponents->atmosphericError.rcvSCP = 3.1e-6;
    errorStats->bistaticComponents->atmosphericError.txRcvCC = 0.1;

    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(0, 0) = 1e-13;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(0, 1) = -1e-14;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(1, 0) = -1e-14;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(1, 1) = 2e-13;

    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(0, 2) = 4e-15;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(0, 3) = 3e-15;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(1, 2) = 3e-15;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(1, 3) = 2e-15;

    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(2, 2) = 3e-13;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(2, 3) = -2e-14;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(3, 2) = -2e-14;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(3, 3) = 4e-13;

    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(2, 0) = 4e-15;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(2, 1) = 3e-15;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(3, 0) = 3e-15;
    errorStats->bistaticComponents->radarSensor.txRcvTimeFreq(3, 1) = 2e-15;
}

void addBistaticApo(six::ErrorStatistics* errorStats)
{
    errorStats->bistaticAdjustableParameterOffsets.reset(new six::BistaticAdjustableParameterOffsets());
    auto& apos = value(errorStats->bistaticAdjustableParameterOffsets);

    apos->txPlatform.apcPosSCPCOA = {10., 11., 12.};
    apos->txPlatform.apcVel = {0.11, 0.12, 0.13};
    apos->txPlatform.timeSCPCOA = 15e-9;
    apos->txPlatform.clockFreqSF = 1e-9;

    apos->rcvPlatform.apcPosSCPCOA = {20., 21., 22.};
    apos->rcvPlatform.apcVel = {0.21, 0.22, 0.23};
    apos->rcvPlatform.timeSCPCOA = 14e-9;
    apos->rcvPlatform.clockFreqSF = 2e-9;
}

void addBistaticApoComponents(six::ErrorStatistics* errorStats)
{
    errorStats->bistaticAdjustableParameterOffsets->apoError.reset(new math::linear::MatrixMxN<16,16>());
    auto& apoError = *errorStats->bistaticAdjustableParameterOffsets->apoError.get();
    for (size_t i1 = 0; i1 < 6; i1++)
    {
        apoError(i1, i1) = i1 / 10. + 1.;
        apoError(i1 + 8, i1 + 8) = i1 / 5. + 2.;
        for (size_t i2 = i1 + 1; i2 < 6; i2++)
        {
            double val = ((double)i1 - (double)i2) / 100. + 1.;
            apoError(i2, i1) = apoError(i1, i2) = val;
            apoError(i2 + 8, i1 + 8) = apoError(i1 + 8, i2 + 8) = val + 2.;
        }
    }

    apoError(6, 6) = 1e-15;
    apoError(7, 7) = 2e-15;
    apoError(14, 14) = 3e-15;
    apoError(15, 15) = 4e-15;
}

void addBistaticApoComposite(six::ErrorStatistics* errorStats)
{
    errorStats->bistaticAdjustableParameterOffsets->bistaticCompositeSCP.reset(new six::BistaticCompositeSCP());
    auto& compositeSCP = errorStats->bistaticAdjustableParameterOffsets->bistaticCompositeSCP;
    compositeSCP->rAvg = 15.;
    compositeSCP->rAvgRdotAvg = 0.02;
    compositeSCP->rdotAvg = 1e-4;
}

TEST_CASE(testBistaticNoApo)
{
    const std::string sicdName = "example-sicd-1.5.xml";
    auto complexData = getComplexData(sicdName);

    std::unique_ptr<scene::SceneGeometry> geom(six::sicd::Utilities::getSceneGeometry(complexData.get()));
    const auto refPt = geom->getReferencePosition();

    std::unique_ptr<scene::ProjectionModel> proj;

    constexpr double absTol = 1e-3;
    constexpr double relTol = 1e-3;

    constexpr double exactAbsTol = 1e-6;
    constexpr double exactRelTol = 1e-6;

    /********** No APO, no error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());

    proj = buildProjectionModel(complexData);
    MatrixMxN<2, 2> c_ilpt_rgaz_uniform = proj->uniformModeledError(refPt) + proj->uniformUnmodeledError(refPt);

    // Uniform model will never return all-zero results
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 1), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 1), 0.);

    /********** No APO, composite SCP only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticComposite(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite1", 0, proj.get(), refPt, absTol, relTol);

    /********** No APO, composite with ignored unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticComposite(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite2", 0, proj.get(), refPt, absTol, relTol);

    /********** No APO, component only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticComponents(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component1", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** No APO, component with unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component2", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** No APO, all error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());

    // Should ignore composite and be an exact match
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_all", 0, proj.get(), refPt, exactAbsTol, exactRelTol);
}

TEST_CASE(testBistaticWithApo)
{
    const std::string sicdName = "example-sicd-1.5.xml";
    auto complexData = getComplexData(sicdName);

    std::unique_ptr<scene::SceneGeometry> geom(six::sicd::Utilities::getSceneGeometry(complexData.get()));
    const auto refPt = geom->getReferencePosition();

    std::unique_ptr<scene::ProjectionModel> proj;

    constexpr double absTol = 1e-3;
    constexpr double relTol = 1e-3;

    constexpr double exactAbsTol = 1e-6;
    constexpr double exactRelTol = 1e-6;

    /********** With APO, no error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());

    proj = buildProjectionModel(complexData);
    MatrixMxN<2, 2> c_ilpt_rgaz_uniform = proj->uniformModeledError(refPt) + proj->uniformUnmodeledError(refPt);

    // Uniform model will never return all-zero results
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(0, 1), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 0), 0.);
    TEST_ASSERT_NOT_EQ(c_ilpt_rgaz_uniform(1, 1), 0.);

    /********** With APO, composite SCP only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite1", 0, proj.get(), refPt, absTol, relTol);

    /********** With APO, composite with ignored unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_composite2", 0, proj.get(), refPt, absTol, relTol);

    /********** With APO, component only **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComponents(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component1", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, component with unmodeled **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_component2", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, all non-APO error sources **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());

    // Should ignore composite and be an exact match
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_all", 0, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, with APO component **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());
    addBistaticApoComponents(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_apo_component", 1, proj.get(), refPt, exactAbsTol, exactRelTol);

    /********** With APO, with APO composite **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());
    addBistaticApoComposite(complexData->errorStatistics.get());

    // Will not be an exact match because sensor covariance matrix is
    // initialized to small non-zero values
    proj = buildProjectionModel(complexData);
    compareResults(testName + "_apo_composite", 1, proj.get(), refPt, absTol, relTol);

    /********** With APO, APO component with ignored APO composite **********/
    complexData->errorStatistics.reset(new six::ErrorStatistics());
    addBistaticApo(complexData->errorStatistics.get());
    addBistaticComponents(complexData->errorStatistics.get());
    addUnmodeled(complexData->errorStatistics.get());
    addBistaticComposite(complexData->errorStatistics.get());
    addBistaticApoComponents(complexData->errorStatistics.get());
    addBistaticApoComposite(complexData->errorStatistics.get());

    proj = buildProjectionModel(complexData);
    compareResults(testName + "_apo_all", 1, proj.get(), refPt, exactAbsTol, exactRelTol);
}


TEST_MAIN(
    TEST_CHECK(testMonostaticNoApo);
    TEST_CHECK(testMonostaticWithApo);
    TEST_CHECK(testBistaticNoApo);
    TEST_CHECK(testBistaticWithApo);
    )
