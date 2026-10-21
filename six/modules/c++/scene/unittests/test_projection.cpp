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

#define  TEST_ASSERT_EQ_MATRIX(X1, X2, absTol, relTol) \
{ \
    for (size_t i1 = 0; i1 < X1.rows(); i1++) \
    { \
        for (size_t i2 = 0; i2 < X1.cols(); i2++) \
        { \
            double tol = std::max(absTol, std::abs(X2[i1][i2]) * relTol); \
            TEST_ASSERT_ALMOST_EQ_EPS(X1[i1][i2], X2[i1][i2], tol); \
        } \
    } \
}

void buildProjectionModel(const std::string& sicdName,
                          std::unique_ptr<scene::ProjectionModel>& projection,
                          std::unique_ptr<scene::SceneGeometry>& geom)
{
    static const auto modulePath = std::filesystem::path("croppedNitfs") / "SICD";
    const auto sicdPathname = six::testing::getModuleFile(modulePath, sicdName);

    std::vector<std::string> schemaPaths;

    const auto complexData = six::sicd::Utilities::getComplexData(sicdPathname.string(), schemaPaths);

    geom.reset(six::sicd::Utilities::getSceneGeometry(complexData.get()));

    projection.reset(six::sicd::Utilities::getProjectionModel(complexData.get(), geom.get()));
}

std::unique_ptr<scene::ProjectionModel> buildProjectionModel(const std::string& sicdName)
{
    static const auto modulePath = std::filesystem::path("croppedNitfs") / "SICD";
    const auto sicdPathname = six::testing::getModuleFile(modulePath, sicdName);

    std::vector<std::string> schemaPaths;

    const auto complexData = six::sicd::Utilities::getComplexData(sicdPathname.string(), schemaPaths);

    auto geom = std::unique_ptr<scene::SceneGeometry>(six::sicd::Utilities::getSceneGeometry(complexData.get()));

    return std::unique_ptr<scene::ProjectionModel>(six::sicd::Utilities::getProjectionModel(complexData.get(), geom.get()));
}


void runImageToScene(const std::string& testName, const std::string& sicdName, const scene::Vector3& scp, const double testData[])
{
    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    constexpr double tol = 1e-6;

    constexpr size_t nPerCase = 8;

    auto refPt = geom->getReferencePosition();

    TEST_ASSERT_ALMOST_EQ(refPt[0], scp[0]);
    TEST_ASSERT_ALMOST_EQ(refPt[1], scp[1]);
    TEST_ASSERT_ALMOST_EQ(refPt[2], scp[2]);

    for (size_t idx = 0; !std::isnan(testData[idx]); idx += nPerCase)
    {
        scene::Vector3 groundPlaneNormal(&testData[idx]);
        types::RowCol<double> imagePt(testData[idx+3], testData[idx+4]);
        scene::Vector3 expected(&testData[idx+5]);

        const scene::Vector3 groundPt =
            proj->imageToScene(imagePt, refPt, groundPlaneNormal);

        if (debugPrint)
        {
            const double err = (groundPt - expected).norm();
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: (" << groundPt - expected << ") => " << err << " m,";
            std::cout << std::endl;
        }
        TEST_ASSERT_ALMOST_EQ_EPS(groundPt[0], expected[0], tol);
        TEST_ASSERT_ALMOST_EQ_EPS(groundPt[1], expected[1], tol);
        TEST_ASSERT_ALMOST_EQ_EPS(groundPt[2], expected[2], tol);
    }
}

TEST_CASE(testMonostaticImageToScene)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //   normal x             normal y           normal z          input row           input col           ecef x             ecef y            ecef z
        -0.079643894139308, -0.13746725638809, -0.98729914592663,  -130.87870921576,  -87.955996939319,   6378607.5857599,  -170.45476415205,  -14.228041963288,
         0.37472303407218,   0.69546667347505, -0.61311398110081,   142.73541951971,   84.602241960468,   6377889.6372135,   62.071103177499,  -80.774785369867,
        -0.53118023180865,   0.80359691826972, -0.26847635702818,  -52.267415711084,  -80.249314624135,   7913702.6880896,    1507428.123844,   1473881.9501927,
         0.87311862424296,  -0.47633321431809,   0.1037811974178,   47.188201721851,  -150.36759091022,   6378061.7037763,  -119.33173609525,   85.765687922714,
        0.084019423164199,  -0.57168376044708, -0.81616077740372,   82.922901127018,   212.06537532957,   6377962.8919907,   174.50332339156,   -140.1551922187,
         0.13547455397634,  -0.46127475137021,  0.87685360749287,  -120.84205697781,   215.46295287999,   6426148.1711288,  -19677.284641133,  -17769.130949449,
        -0.30307274429337,  -0.72323000426274,  0.62055239311488,   80.273977488179,  -193.96899091483,   5831352.0389552,   1196850.0290521,   1127837.4569115,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToScene(testName, sicdName, scp, testData);
}

TEST_CASE(testBistaticImageToScene)
{
    const std::string sicdName = "example-sicd-1.5-errs.xml";

    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //   normal x             normal y           normal z          input row           input col           ecef x             ecef y            ecef z
        -0.079643894139308, -0.13746725638809, -0.98729914592663,  -130.87870921576,  -87.955996939319,   6378517.1267915,  -850.72454687077,   87.786960839917,
         0.37472303407218,   0.69546667347505, -0.61311398110081,   142.73541951971,   84.602241960468,   6376457.7897881,  -784.63066771296,   -1916.321046404,
        -0.53118023180865,   0.80359691826972, -0.26847635702818,  -52.267415711084,  -80.249314624135,   6377513.6335804,  -730.95970418223,  -954.56094995427,
         0.87311862424296,  -0.47633321431809,   0.1037811974178,   47.188201721851,  -150.36759091022,   6377795.7845286,  -726.42723510315,  -463.47352009048,
        0.084019423164199,  -0.57168376044708, -0.81616077740372,   82.922901127018,   212.06537532957,   6379069.2747061,  -1275.3043262045,   989.26581417618,
         0.13547455397634,  -0.46127475137021,  0.87685360749287,  -120.84205697781,   215.46295287999,   6378005.2882359,  -1076.9808296508,  -546.20345727055,
        -0.30307274429337,  -0.72323000426274,  0.62055239311488,   80.273977488179,  -193.96899091483,   6377120.3526878,  -592.91485224903,  -1187.5417937116,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToScene(testName, sicdName, scp, testData);
}


void runImageToConstHAE(const std::string& testName, const std::string& sicdName, const scene::Vector3& scp, const double testData[])
{
    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    constexpr double heightTol = 0.001;  // 1 mm
    constexpr double tol = 1e-6;

    constexpr size_t nPerCase = 6;

    auto refPt = geom->getReferencePosition();

    TEST_ASSERT_ALMOST_EQ(refPt[0], scp[0]);
    TEST_ASSERT_ALMOST_EQ(refPt[1], scp[1]);
    TEST_ASSERT_ALMOST_EQ(refPt[2], scp[2]);

    for (size_t idx = 0; !std::isnan(testData[idx]); idx += nPerCase)
    {
        const double& hae = testData[idx];
        types::RowCol<double> imagePt(testData[idx+1], testData[idx+2]);
        scene::Vector3 expected(&testData[idx+3]);

        const scene::Vector3 groundPt = proj->imageToScene(imagePt, hae, proj->getBlankParameters(), heightTol);

        if (debugPrint)
        {
            const double err = (groundPt - expected).norm();
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: (" << groundPt - expected << ") => " << err << " m,";
            std::cout << std::endl;
        }
        TEST_ASSERT_ALMOST_EQ_EPS(groundPt[0], expected[0], tol);
        TEST_ASSERT_ALMOST_EQ_EPS(groundPt[1], expected[1], tol);
        TEST_ASSERT_ALMOST_EQ_EPS(groundPt[2], expected[2], tol);
    }
}

TEST_CASE(testMonostaticImageToConstHAE)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //     hae              input row          input col            ecef x            ecef y              ecef z
         -47.381656708293,  -130.87870921576,  -87.955996939319,   6378089.6153394,   54.312262143555,   187.43274430062,
          72.396384498238,   142.73541951971,   84.602241960468,   6378209.3925994,  -76.932459914338,  -205.14019152822,
         -21.211062398496,  -52.267415711084,  -80.249314624135,   6378115.7880592,  -11.971369870666,   104.82252138585,
         -60.858024189319,   47.188201721851,  -150.36759091022,   6378076.1402324,  -125.59465107433,   80.139640292043,
         -33.842761896861,   82.922901127018,   212.06537532957,   6378103.1532387,   113.45166543338,  -194.65557928384,
          80.551675401754,  -120.84205697781,   215.46295287999,   6378217.5473962,   223.92973093473,  -66.428663191309,
         -94.198116641343,   80.273977488179,  -193.96899091483,   6378042.7989308,  -170.23687657959,   92.865292526275,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToConstHAE(testName, sicdName, scp, testData);
}

TEST_CASE(testBistaticImageToConstHAE)
{
    const std::string sicdName = "example-sicd-1.5-errs.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //     hae              input row          input col            ecef x            ecef y              ecef z
         -47.381656708293,  -130.87870921576,  -87.955996939319,   6378089.5565784,  -788.72007028425,  -405.82643216924,
          72.396384498238,   142.73541951971,   84.602241960468,   6378209.3106003,  -1039.8034360368,    114.1052064867,
         -21.211062398496,  -52.267415711084,  -80.249314624135,   6378115.7311692,  -818.51349858764,  -257.86431405583,
         -60.858024189319,   47.188201721851,  -150.36759091022,   6378076.0943052,  -767.14410627158,    -139.470237895,
         -33.842761896861,   82.922901127018,   212.06537532957,   6378103.0549266,  -1135.6571813141,  -123.63825622018,
          80.551675401754,  -120.84205697781,   215.46295287999,   6378217.4483266,  -1107.7651480737,  -301.01187702474,
         -94.198116641343,   80.273977488179,  -193.96899091483,   6378042.7593008,  -727.19565964128,  -119.48479640137,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToConstHAE(testName, sicdName, scp, testData);
}


void runSceneToImage(const std::string& testName, const std::string& sicdName, const double testData[])
{
    auto proj = buildProjectionModel(sicdName);

    constexpr double tol = 1e-6;

    constexpr size_t nPerCase = 5;

    for (size_t idx = 0; !std::isnan(testData[idx]); idx += nPerCase)
    {
        const scene::Vector3 scenePt(&testData[idx]);
        types::RowCol<double> expected(testData[idx+3], testData[idx+4]);

        const types::RowCol<double> imagePt = proj->sceneToImage(scenePt);

        if (debugPrint)
        {
            auto err = imagePt - expected;
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: (" << err.row << " " << err.col << ") => " << err.normL2() << " m" << std::endl;
        }
        TEST_ASSERT_ALMOST_EQ_EPS(imagePt.row, expected.row, tol);
        TEST_ASSERT_ALMOST_EQ_EPS(imagePt.col, expected.col, tol);
    }
}

TEST_CASE(testMonostaticSceneToImage)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //    ecef x              ecef y            ecef z           input row          input col
          6377940.9664335,  -137.21086966586,   63.286126350415,   132.43055035016,  -155.94242096624,
          6377977.2987712,  -238.31923625604,   53.054461670207,   177.34038884837,  -221.75684023267,
          6377936.5939409,   -27.56935844398,   131.26215794172,   28.491087570532,  -120.43932510843,
          6377935.6784789,   44.380694770345,   133.54308562014,  -12.616039220552,  -68.751022726087,
          6378252.6468581,   67.673583675469,  -32.607229243995,  -73.858366480487,   79.155125520212,
          6378303.3825817,  -3.3962684920837,   11.540981152979,  -88.949872370076,  0.05431324923618,
          6378312.2324453,   75.533874439807,  -146.09769929403,    -32.7194190371,   164.62589345069,
        std::numeric_limits<double>::quiet_NaN()
    };

    runSceneToImage(testName, sicdName, testData);
}

TEST_CASE(testBistaticSceneToImage)
{
    const std::string sicdName = "example-sicd-1.5-errs.xml";

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //    ecef x              ecef y            ecef z           input row          input col
          6377940.9664335,  -137.21086966586,   63.286126350415,   201.31287192294,  -807.77692562494,
          6377977.2987712,  -238.31923625604,   53.054461670207,   179.72374122084,  -705.20275489268,
          6377936.5939409,   -27.56935844398,   131.26215794172,   234.64241925652,  -926.52277068177,
          6377935.6784789,   44.380694770345,   133.54308562014,   227.92661698072,  -997.95310451348,
          6378252.6468581,   67.673583675469,  -32.607229243995,  -121.59259093366,  -985.66264656757,
          6378303.3825817,  -3.3962684920837,   11.540981152979,  -122.97660523004,  -920.52815522383,
          6378312.2324453,   75.533874439807,  -146.09769929403,  -240.43207756026,   -974.2967396262,
        std::numeric_limits<double>::quiet_NaN()
    };

    runSceneToImage(testName, sicdName, testData);
}


TEST_CASE(testMonostaticPartials)
{
    auto proj = buildProjectionModel("example-sicd-1.3.0.xml");
    const scene::Vector3 scp({6378137., 0., 0.});

    auto spsm = proj->computeSlantPlaneSensitivityMatrices(scp);
    auto ilsm = proj->computeImageLocationSensitivityMatrices(scp);

    //auto projMono = dynamic_cast<scene::monostatic::ProjectionModel*>(proj.get());
    //auto pvsm = projMono->computePVTSensitivityMatrices(scp);

    auto s2ip = proj->sceneToImagePartials(scp);
    auto i2sp = proj->imageToScenePartials({0., 0.}, 0.);
    auto sl2ip = proj->slantToImagePartials({0., 0.});
    auto i2shp = proj->imageToSceneHeightPartial({0., 0.}, 0.);
    //auto s2isp = projMono->sceneToImageSensorPartials(scp);

    constexpr double absTol = 0.001;
    constexpr double relTol = 0.001;

    // Calculate the approximate partials using the sensitivity matrices
    const math::linear::MatrixMxN<2,3> s2ip_expected = ilsm.m_IL_PT;
    const math::linear::MatrixMxN<3,2> i2sp_expected = spsm.m_PT_GPXY * spsm.m_GPXY_SPXY * ilsm.m_SPXY_IL;
    const math::linear::MatrixMxN<2,2> sp2ip_expected = ilsm.m_SPXY_IL * ilsm.m_IL_SPXY;
    const math::linear::MatrixMxN<3,1> i2shp_expected = spsm.m_PT_HAE;
    //math::linear::MatrixMxN<2,7> s2isp_expected;
    //s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_delta_ARP, 0, 0);
    //s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_delta_VARP, 0, 3);
    //s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * math::linear::MatrixMxN<2,1>({1., 0.}), 0, 6);

    TEST_ASSERT_EQ_MATRIX(s2ip, s2ip_expected, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(i2sp, i2sp_expected, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(sl2ip, sp2ip_expected, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(i2shp, i2shp_expected, absTol, relTol);
    //TEST_ASSERT_EQ_MATRIX(s2isp, s2isp_expected, absTol, relTol);
}

TEST_CASE(testBistaticPartials)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    const scene::Vector3 scp({6378137., 0., 0.});

    auto spsm = proj->computeSlantPlaneSensitivityMatrices(scp);
    auto ilsm = proj->computeImageLocationSensitivityMatrices(scp);

    //auto projBistat = dynamic_cast<scene::bistatic::ProjectionModel*>(proj.get());
    //auto pvsm = projBistat->computePVTSensitivityMatrices(scp);

    auto s2ip = proj->sceneToImagePartials(scp);
    auto i2sp = proj->imageToScenePartials({0., 0.}, 0.);
    //auto sl2ip = proj->slantToImagePartials({0., 0.}); // not implemented
    auto i2shp = proj->imageToSceneHeightPartial({0., 0.}, 0.);
    //auto s2isp = projBistat->sceneToImageSensorPartials(scp); // not implemented

    constexpr double absTol = 0.002;
    constexpr double relTol = 0.002;

    const math::linear::MatrixMxN<2,3> s2ip_expected = ilsm.m_IL_PT;
    const math::linear::MatrixMxN<3,2> i2sp_expected = spsm.m_PT_GPXY * spsm.m_GPXY_SPXY * ilsm.m_SPXY_IL;
    //const math::linear::MatrixMxN<2,2> sp2ip_expected = ilsm.m_SPXY_IL * ilsm.m_IL_SPXY;
    const math::linear::MatrixMxN<3,1> i2shp_expected = spsm.m_PT_HAE;
    /*math::linear::MatrixMxN<2,7> s2isp_expected;
    s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_delta_Xmt, 0, 0);
    s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_delta_VXmt, 0, 3);
    s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_XTF, 0, 6);
    s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_delta_Rcv, 0, 8);
    s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_delta_VRcv, 0, 11);
    s2isp_expected.addInPlace(ilsm.m_SPXY_IL * ilsm.m_IL_RRdot * pvsm.m_RRdot_RTF, 0, 14);*/

    TEST_ASSERT_EQ_MATRIX(s2ip, s2ip_expected, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(i2sp, i2sp_expected, absTol, relTol);
    //TEST_ASSERT_EQ_MATRIX(sl2ip, sp2ip_expected, absTol, relTol); // not implemented
    TEST_ASSERT_EQ_MATRIX(i2shp, i2shp_expected, absTol, relTol);
    //TEST_ASSERT_EQ_MATRIX(s2isp, s2isp_expected, absTol, relTol); // not implemented
}


TEST_CASE(testMonostaticSensitivity)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    // Test sensitivity at a point away from the SCP to check for bugs or
    // assumptions in the implementation
    const scene::Vector3 pt0({6380660., 3251., -9028.});

    scene::Vector3 gpn = scp;
    gpn.normalize();

    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    auto spsm = proj->computeSlantPlaneSensitivityMatrices(pt0, gpn);
    auto ilsm = proj->computeImageLocationSensitivityMatrices(pt0, gpn);

    auto projMono = dynamic_cast<scene::monostatic::ProjectionModel*>(proj.get());
    auto pvsm = projMono->computePVTSensitivityMatrices(pt0);

    // Values calculated in a python script that uses sarkit
    const math::linear::MatrixMxN<2,3> M_SPXY_PT({0.49012088114828, 0.49407512561265, 0.71810256378408, -0.11267200606561, -0.78101624888545, 0.61426267836004});
    const math::linear::MatrixMxN<2,2> M_SPXY_GPXY({0.87165447389572, 0, 0.063354120867193, 0.99161044489169});
    const math::linear::MatrixMxN<2,2> M_GPXY_SPXY({1.1472435809693, 0, -0.073297542262956, 1.0084605352349});
    const math::linear::MatrixMxN<3,2> M_PT_GPXY({-0, 0, 0.56682451637569, -0.82383855677885, 0.82383855677885, 0.56682451637569});
    const math::linear::MatrixMxN<3,1> MIL_PT_HAE({0.99999885569848, -0.44192313416666, -0.37846556464795});
    const math::linear::MatrixMxN<2,2> M_RRdot_SPXY({-1.0000000000044, -0, 1.0278019933341e-13, -0.0055415865683618});
    const math::linear::MatrixMxN<2,2> M_SPXY_RRdot({-0.99999999999562, -0, -1.8547070963351e-11, -180.45373606707});
    const math::linear::MatrixMxN<2,3> M_IL_PT({-0.496794321769, -0.55221525298643, -0.66784691016003, 0.07054969685104, 0.72243382981945, -0.65715517979099});
    const math::linear::MatrixMxN<2,2> M_GPXY_IL({-1.144664145756, -0.090356350662278, 0.15602297651708, -1.021104298942});
    const math::linear::MatrixMxN<2,2> M_SPXY_IL({-0.99775162375626, -0.078759517299666, 0.082194822514858, -1.0182621353157});
    const math::linear::MatrixMxN<2,2> M_IL_SPXY({-0.99590766962057, 0.07703046653113, -0.080390354611655, -0.97584743654165});
    const math::linear::MatrixMxN<2,2> M_RRdot_IL({0.99775162376063, 0.078759517300011, -0.00045548972453976, 0.0056427877721287});
    const math::linear::MatrixMxN<2,2> M_IL_RRdot({0.99590766961478, -13.900435476532, 0.080390354629402, 176.09531575542});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_ARP({-0.49012088115043, -0.49407512561482, -0.71810256378723, 0.00062438167549392, 0.0043280691545467, -0.0034039898077721});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_VARP({-6.7536884144917, -6.808176472549, -9.8951935165114, -0.48151712756599, -0.43443589857848, -0.76500831176074});
    const math::linear::MatrixMxN<2,1> M_RRdot_CLK_SF({-1332054.8764008, 0});

    constexpr double absTol = 1e-9;
    constexpr double relTol = 1e-7;

    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_PT, M_SPXY_PT, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_GPXY, M_SPXY_GPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_GPXY_SPXY, M_GPXY_SPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_GPXY, M_PT_GPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_HAE, MIL_PT_HAE, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_RRdot_SPXY, M_RRdot_SPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_RRdot, M_SPXY_RRdot, absTol, relTol);

    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_PT, M_IL_PT, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_GPXY_IL, M_GPXY_IL, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_SPXY_IL, M_SPXY_IL, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_SPXY, M_IL_SPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_RRdot_IL, M_RRdot_IL, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_RRdot, M_IL_RRdot, absTol, relTol);

    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_ARP, M_RRdot_delta_ARP, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_VARP, M_RRdot_delta_VARP, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_clk_SF, M_RRdot_CLK_SF, absTol, relTol);
}

TEST_CASE(testBistaticSensitivity)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    const scene::Vector3 scp({6378137., 0., 0.});

    // Test sensitivity at a point away from the SCP to check for bugs or
    // assumptions in the implementation
    const scene::Vector3 pt0({6380660., 3251., -9028.});

    scene::Vector3 gpn = scp;
    gpn.normalize();

    auto spsm = proj->computeSlantPlaneSensitivityMatrices(pt0, gpn);
    auto ilsm = proj->computeImageLocationSensitivityMatrices(pt0, gpn);

    auto projBist = dynamic_cast<scene::bistatic::ProjectionModel*>(proj.get());
    auto pvsm = projBist->computePVTSensitivityMatrices(pt0);

    // Values calculated in a python script that uses sarkit
    const math::linear::MatrixMxN<2,3> M_SPXY_PT({0.76401432144195, 0.12063454046771, -0.63382128733401, -0.030524747298795, 0.98802341846522, 0.15125463419894});
    const math::linear::MatrixMxN<2,2> M_SPXY_GPXY({0.64519928443202, 0, 0.036145954680044, 0.99888022793657});
    const math::linear::MatrixMxN<2,2> M_GPXY_SPXY({1.5499087245274, 0, -0.056085733752784, 1.0011210273585});
    const math::linear::MatrixMxN<3,2> M_PT_GPXY({0, -0, 0.18697252675025, 0.98236514303014, -0.98236514303014, 0.18697252675025});
    const math::linear::MatrixMxN<3,1> MIL_PT_HAE({0.99999885569848, -0.14928909892174, 1.1769942730573});
    const math::linear::MatrixMxN<2,2> M_RRdot_SPXY({-0.97128225711144, -0, -0.00032059034464483, -0.011039733018592});
    const math::linear::MatrixMxN<2,2> M_SPXY_RRdot({-1.0295668356735, -0, 0.029898294290957, -90.581900695963});
    const math::linear::MatrixMxN<2,3> M_IL_PT({-0.76339570398501, -0.12053686358049, 0.63330808631985, 0.030060558026084, -1.0000530471347, -0.15238607868714});
    const math::linear::MatrixMxN<2,2> M_GPXY_IL({-1.5511646925438, 1.8576795946508e-10, 0.057209009121943, -0.98920846288363});
    const math::linear::MatrixMxN<2,2> M_SPXY_IL({-1.0008103496655, 1.1985735451726e-10, 0.0010766193937801, -0.98810077487527});
    const math::linear::MatrixMxN<2,2> M_IL_SPXY({-0.99919030646954, -1.2120252289839e-10, -0.0010887023766963, -1.0120425218029});
    const math::linear::MatrixMxN<2,2> M_RRdot_IL({0.97206933536357, -1.1641532182693e-10, 0.0003089645442534, 0.010908368750048});
    const math::linear::MatrixMxN<2,2> M_IL_RRdot({1.0287332020638, 1.0978754893282e-08, -0.029137453290859, 91.672735210039});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_Rcv({-0.38568942471845, 0.059377010223512, 0.31259884567489, 0.00095603405813099, -0.0061450305570257, 0.0023467961518421});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_VRcv({-0.00073887176063956, 0.00011374954373557, 0.00059885090094525, -0.38568759322781, 0.059365238084439, 0.31260334147201});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_Xmt({-0.35638412987716, -0.17654719897459, 0.30302052489217, -0.00086398461211698, -0.004801158467851, -0.0038134099462734});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_VXmt({0.00073299229641719, 0.00036311307365737, -0.00062323681606925, -0.35638235287866, -0.17653732420218, 0.30302836811491});
    const math::linear::MatrixMxN<2,2> M_RRdot_RTF({149896229, -287158.74363242, 0, -149896229});
    const math::linear::MatrixMxN<2,2> M_RRdot_XTF({-149896207.15477, -308298.74819863, -90.069078522674, 149896229});

    constexpr double absTol = 1e-9;
    constexpr double relTol = 1e-7;

    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_PT, M_SPXY_PT, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_GPXY, M_SPXY_GPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_GPXY_SPXY, M_GPXY_SPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_GPXY, M_PT_GPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_HAE, MIL_PT_HAE, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_RRdot_SPXY, M_RRdot_SPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_RRdot, M_SPXY_RRdot, absTol, relTol);

    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_PT, M_IL_PT, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_GPXY_IL, M_GPXY_IL, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_SPXY_IL, M_SPXY_IL, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_SPXY, M_IL_SPXY, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_RRdot_IL, M_RRdot_IL, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_RRdot, M_IL_RRdot, absTol, relTol);

    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_Rcv, M_RRdot_delta_Rcv, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_VRcv, M_RRdot_delta_VRcv, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_Xmt, M_RRdot_delta_Xmt, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_RTF, M_RRdot_RTF, absTol, relTol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_XTF, M_RRdot_XTF, absTol, relTol);
}


void runSceneToImageWithAPOs(const std::string& testName, const std::string& sicdName, int numAPOs, const double testData[])
{
    auto proj = buildProjectionModel(sicdName);

    // sarkit does not apply both the metadata-specified and user-specified APOs
    // together.  Reset APOs so we test only with the ones specified in the
    // testData table.
    std::fill_n(proj->getAdjustableParams().mParams, scene::AdjustableParams::BISTATIC_NUM_PARAMS, 0.);

    constexpr double tol = 1e-6;

    const size_t nPerCase = 3 + numAPOs + 2;

    for (size_t idx = 0; !std::isnan(testData[idx]); idx += nPerCase)
    {
        scene::AdjustableParams apos = proj->getBlankParameters();
        TEST_ASSERT_EQ(apos.getNumParams(), numAPOs);

        const scene::Vector3 scenePt(&testData[idx]);
        std::copy(&testData[idx+3], &testData[idx+3+numAPOs], apos.mParams);
        types::RowCol<double> expected(testData[idx+3+numAPOs], testData[idx+3+numAPOs+1]);

        const types::RowCol<double> imagePt = proj->sceneToImage(scenePt, apos);

        if (debugPrint)
        {
            auto err = imagePt - expected;
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: (" << err.row << " " << err.col << ") => " << err.normL2() << " m" << std::endl;
        }
        TEST_ASSERT_ALMOST_EQ_EPS(imagePt.row, expected.row, tol);
        TEST_ASSERT_ALMOST_EQ_EPS(imagePt.col, expected.col, tol);
    }
}

TEST_CASE(testMonostaticSceneToImageWithAPOs)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //    ecef x             ecef y            ecef z              dARPX              dARPY               dARPZ            dVARPX           dVARPY               dVARYZ             rangeBias         image row         image col
          6378177.3598501,   174.05635305473,  -234.13357414012,   228.81588801511,  -57.506047190583,    203.1581922067,                 0,                -0,                 0,                -0,   255.51480314173,   451.78412609984,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0, 0.027942529445183,  -0.1476323498712,  0.65385161848422,                -0,     38.2760292083,   354.83608401244,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,  -109.63475529315,   147.91922122132,   288.91189014056,
          6378177.3598501,   174.05635305473,  -234.13357414012,   228.81588801511,  -57.506047190583,    203.1581922067, 0.027942529445183,  -0.1476323498712,  0.65385161848422,  -109.63475529315,   365.11633709407,   520.89356200952,
          6378229.0684783,  -74.670380119194,  -62.926266725638,   -114.3876365455,  -86.833411961185,  -183.31620817601,                 0,                -0,                -0,                 0,    -189.859804087,  -58.764566959066,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,  0.51651833676627, -0.01679471346271,  -1.6751790211696,                 0,   37.290083760818,  -157.89617143476,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,   147.02534615885,  -109.74067654734,  -7.5747096569291,
          6378229.0684783,  -74.670380119194,  -62.926266725638,   -114.3876365455,  -86.833411961185,  -183.31620817601,  0.51651833676627, -0.01679471346271,  -1.6751790211696,   147.02534615885,  -336.87577977192,  -207.82207190497,
          6378158.4874727,   67.549209679485,   81.503708439129,  -123.95217923866,  -87.103714184531,   222.75803768562,                 0,                 0,                -0,                 0,  -65.078107537447,   218.20952456016,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,   1.1643427379837,   2.3792155875178, -0.65440200869645,                 0,  -102.39400762282,   251.09773759056,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,   275.69766433116,  -378.11538126828,  -3.1789466655255,
          6378158.4874727,   67.549209679485,   81.503708439129,  -123.95217923866,  -87.103714184531,   222.75803768562,   1.1643427379837,   2.3792155875178, -0.65440200869645,   275.69766433116,  -340.67067192791,   463.62103913028,
          6378149.9879263,  -216.18663242222,  -72.882550874119,  -113.44809394795,  -28.317061414315,   52.737988522804,                 0,                -0,                 0,                 0,   124.72168136396,   -47.48697981824,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,  0.26142089513561, -0.24284433368671,   1.5034317730197,                 0,   162.21160746359,   65.453738907842,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,   418.63196881293,  -256.41907549542,  -109.51248893254,
          6378149.9879263,  -216.18663242222,  -72.882550874119,  -113.44809394795,  -28.317061414315,   52.737988522804,  0.26142089513561, -0.24284433368671,   1.5034317730197,   418.63196881293,  -293.91225517216,   128.27391509946,
          6378216.5743757,   140.39114813738,  -30.694825535791,   174.53822235358,    174.6036819718,   83.943030407854,                -0,                -0,                 0,                 0,   142.58096324307,   45.380665472362,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,  -2.0976384126696,  -1.2585038772567,  0.28488450219879,                 0,  -97.573096607529,  -147.87955958235,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,   452.26404650268,  -549.83003307004,   127.62887452422,
          6378216.5743757,   140.39114813738,  -30.694825535791,   174.53822235358,    174.6036819718,   83.943030407854,  -2.0976384126696,  -1.2585038772567,  0.28488450219879,   452.26404650268,  -309.68356276047,  -229.93025007472,
          6377995.3834628,  -189.91740421794,   162.10648824379,   76.739687020527,   113.16369519166,  -133.07824409693,                -0,                -0,                -0,                 0,   82.151928058522,  -434.93740200967,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,   -2.191708384214,  -1.1114012033863, -0.92234346293703,                 0,   69.010747051608,  -669.27010266519,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,   346.95763730934,  -277.93302500744,  -255.25101772978,
          6377995.3834628,  -189.91740421794,   162.10648824379,   76.739687020527,   113.16369519166,  -133.07824409693,   -2.191708384214,  -1.1114012033863, -0.92234346293703,   346.95763730934,  -264.70148066867,  -838.18849068692,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,  -157.40823136265,   177.79918679469,  -211.13344425527,                 0,                 0,                -0,                 0,  -4.7942910669501,   -216.8418489365,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,   1.7061147444169,  0.31768205864452,  -1.2165088532694,                 0,    114.9877641924,    84.74256636986,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,   469.81088346241,  -354.82496287591,   45.567323889768,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,  -157.40823136265,   177.79918679469,  -211.13344425527,   1.7061147444169,  0.31768205864452,  -1.2165088532694,   469.81088346241,  -474.59674522954,  -173.41803916266,
        std::numeric_limits<double>::quiet_NaN()
    };

    runSceneToImageWithAPOs(testName, sicdName, 7, testData);
}

TEST_CASE(testBistaticSceneToImageWithAPOs)
{
    const std::string sicdName = "example-sicd-1.5-errs.xml";

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //    ecef x             ecef y            ecef z           tx dARPX           tx dARPY            tx dARPZ         tx dVARPX        tx dVARPY            tx dVARYZ          tx time bias         tx clock sf         rx dARPX           rx dARPY            rx dARPZ         rx dVARPX        rx dVARPY            rx dVARYZ          rx time bias         rx clock sf       image col           image row
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,                    0,                    0,                -0,                 0,                 0,                -0,                 0,                -0,                    0,                    0,  -202.18795643812,   -134.7928389683,
          6378177.3598501,   174.05635305473,  -234.13357414012,   228.81588801511,  -57.506047190583,    203.1581922067,                 0,                -0,                 0,                    0,                    0,                -0,                 0,                 0,                -0,                 0,                -0,                    0,                    0,  -193.33156545827,  -72.255136949473,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0, 0.027942529445183,  -0.1476323498712,  0.65385161848422,                    0,                    0,                -0,                 0,                 0,                -0,                 0,                -0,                    0,                    0,  -202.18749865326,  -154.62753619624,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,  8.4565365176834e-05,                    0,                -0,                 0,                 0,                -0,                 0,                -0,                    0,                    0,   12838.006572127,  -503.78225243217,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,                    0,  8.4565365176834e-08,                -0,                 0,                 0,                -0,                 0,                -0,                    0,                    0,  -202.16113614854,  -1296.8397811898,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,                    0,                    0,  -17.553704616782,   23.540340750082,   44.142164136416,                -0,                 0,                -0,                    0,                    0,   -224.8286076372,  -128.64773938742,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,                    0,                    0,                -0,                 0,                 0, -0.89749821934137,   2.0187101293323,  -1.3147412451981,                    0,                    0,  -202.18803687841,  -138.53187485204,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,                    0,                    0,                -0,                 0,                 0,                -0,                 0,                -0,  3.4178027810111e-05,                    0,  -5472.5268818867,   14.636815161029,
          6378177.3598501,   174.05635305473,  -234.13357414012,                 0,                -0,                 0,                 0,                -0,                 0,                    0,                    0,                -0,                 0,                 0,                -0,                 0,                -0,                    0,  3.4178027810111e-08,  -202.17785989721,   334.86071811792,
          6378177.3598501,   174.05635305473,  -234.13357414012,   228.81588801511,  -57.506047190583,    203.1581922067, 0.027942529445183,  -0.1476323498712,  0.65385161848422,  8.4565365176834e-05,  8.4565365176834e-08,  -17.553704616782,   23.540340750082,   44.142164136416, -0.89749821934137,   2.0187101293323,  -1.3147412451981,  3.4178027810111e-05,  3.4178027810111e-08,   7553.9207217646,  -1001.6250932546,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,  -100.77515354977,   86.419737248884,
          6378229.0684783,  -74.670380119194,  -62.926266725638,   -114.3876365455,  -86.833411961185,  -183.31620817601,                 0,                -0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,  -100.40997855512,  -23.267652698914,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,  0.51651833676627, -0.01679471346271,  -1.6751790211696,                    0,                    0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,  -100.77661884728,   149.90775124456,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,  3.4704618815913e-05,                    0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,   5250.7654085418,  -65.009154669868,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,                    0,  3.4704618815913e-08,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,  -100.76414682373,  -390.47051330331,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,                    0,                    0,   67.027485071091,   72.412342781915,   55.551652973366,                -0,                -0,                -0,                    0,                    0,  -96.600255900917,   108.95825349708,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,                    0,                    0,                 0,                 0,                 0,  -1.5887816136086,  -1.5923502518832,  -1.0450724877539,                    0,                    0,  -100.77552598143,   69.094641764602,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                -0,                -0,  6.0776190971641e-06,                    0,  -1037.9594833267,   112.99167034702,
          6378229.0684783,  -74.670380119194,  -62.926266725638,                -0,                -0,                -0,                 0,                -0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,  6.0776190971641e-09,  -100.77335816256,   169.93466455078,
          6378229.0684783,  -74.670380119194,  -62.926266725638,   -114.3876365455,  -86.833411961185,  -183.31620817601,  0.51651833676627, -0.01679471346271,  -1.6751790211696,  3.4704618815913e-05,  3.4704618815913e-08,   67.027485071091,   72.412342781915,   55.551652973366,  -1.5887816136086,  -1.5923502518832,  -1.0450724877539,  6.0776190971641e-06,  6.0776190971641e-09,    4318.132097293,  -472.80218226236,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                 0,                 0,                    0,                    0,   27.532596882873,  -78.484395680383,
          6378158.4874727,   67.549209679485,   81.503708439129,  -123.95217923866,  -87.103714184531,   222.75803768562,                 0,                 0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                 0,                 0,                    0,                    0,  -103.55900761184,  -46.166714135976,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,   1.1643427379837,   2.3792155875178, -0.65440200869645,                    0,                    0,                 0,                 0,                 0,                -0,                 0,                 0,                    0,                    0,   27.530412344924,    16.16318301496,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,  5.9757532746627e-05,                    0,                 0,                 0,                 0,                -0,                 0,                 0,                    0,                    0,   9242.2961884398,  -339.22833690979,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,                    0,  5.9757532746627e-08,                 0,                 0,                 0,                -0,                 0,                 0,                    0,                    0,   27.551549260391,  -899.63688263368,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,                    0,                    0,   75.221780283064,   231.27670158626,   99.496144999574,                -0,                 0,                 0,                    0,                    0,   11.508497307947,   23.104583387541,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,                    0,                    0,                 0,                 0,                 0, -0.73287140702622,  0.17134463681356,   1.7815777101318,                    0,                    0,   27.530913409087,  -156.79353966148,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                 0,                 0,  5.5663733121541e-05,                    0,  -8555.9567257298,   164.88272448082,
          6378158.4874727,   67.549209679485,   81.503708439129,                -0,                -0,                 0,                 0,                 0,                -0,                    0,                    0,                 0,                 0,                 0,                -0,                 0,                 0,                    0,  5.5663733121541e-08,    27.54904049245,   686.41256811351,
          6378158.4874727,   67.549209679485,   81.503708439129,  -123.95217923866,  -87.103714184531,   222.75803768562,   1.1643427379837,   2.3792155875178, -0.65440200869645,  5.9757532746627e-05,  5.9757532746627e-08,   75.221780283064,   231.27670158626,   99.496144999574, -0.73287140702622,  0.17134463681356,   1.7815777101318,  5.5663733121541e-05,  5.5663733121541e-08,   511.72278676456,   -1.860649538804,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,                   -0,                   -0,                -0,                -0,                 0,                 0,                -0,                -0,                    0,                    0,  -29.584656086836,    225.1148697802,
          6378149.9879263,  -216.18663242222,  -72.882550874119,  -113.44809394795,  -28.317061414315,   52.737988522804,                 0,                -0,                 0,                   -0,                   -0,                -0,                -0,                 0,                 0,                -0,                -0,                    0,                    0,  -92.606044668321,   223.68193989585,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,  0.26142089513561, -0.24284433368671,   1.5034317730197,                   -0,                   -0,                -0,                -0,                 0,                 0,                -0,                -0,                    0,                    0,  -29.583786943332,   187.45630614705,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0, -6.3145396040525e-05,                   -0,                -0,                -0,                 0,                 0,                -0,                -0,                    0,                    0,  -9766.7655126085,    500.6412566009,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,                   -0, -6.3145396040525e-08,                -0,                -0,                 0,                 0,                -0,                -0,                    0,                    0,  -29.604682977734,   1092.8214665621,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,                   -0,                   -0,  -43.710425365293,  -162.28187994537,    96.32278963739,                 0,                -0,                -0,                    0,                    0,  -68.872121676122,   119.90585530556,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,                   -0,                   -0,                -0,                -0,                 0,   1.0621473178284, -0.68353330210822, -0.23550267592244,                    0,                    0,  -29.583632430824,   272.73075653598,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,                   -0,                   -0,                -0,                -0,                 0,                 0,                -0,                -0,  1.1800150813627e-06,                    0,  -211.54598336139,   230.27400804324,
          6378149.9879263,  -216.18663242222,  -72.882550874119,                -0,                -0,                 0,                 0,                -0,                 0,                   -0,                   -0,                -0,                -0,                 0,                 0,                -0,                -0,                    0,  1.1800150813627e-09,    -29.5843075041,   241.32991594114,
          6378149.9879263,  -216.18663242222,  -72.882550874119,  -113.44809394795,  -28.317061414315,   52.737988522804,  0.26142089513561, -0.24284433368671,   1.5034317730197, -6.3145396040525e-05, -6.3145396040525e-08,  -43.710425365293,  -162.28187994537,    96.32278963739,   1.0621473178284, -0.68353330210822, -0.23550267592244,  1.1800150813627e-06,  1.1800150813627e-09,  -10051.053451011,    1293.043699445,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,                    0,                    0,                 0,                 0,                 0,                 0,                 0,                -0,                    0,                    0,  -97.415556122541,  -131.37197619487,
          6378216.5743757,   140.39114813738,  -30.694825535791,   174.53822235358,    174.6036819718,   83.943030407854,                -0,                -0,                 0,                    0,                    0,                 0,                 0,                 0,                 0,                 0,                -0,                    0,                    0,   -28.61960362214,  -14.746313508583,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,  -2.0976384126696,  -1.2585038772567,  0.28488450219879,                    0,                    0,                 0,                 0,                 0,                 0,                 0,                -0,                    0,                    0,  -97.413331864621,  -227.74104812313,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,  4.3459141435209e-05,                    0,                 0,                 0,                 0,                 0,                 0,                -0,                    0,                    0,   6604.0946279899,  -321.00004271771,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,                    0,  4.3459141435209e-08,                 0,                 0,                 0,                 0,                 0,                -0,                    0,                    0,  -97.401772869836,  -728.56166947073,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,                    0,                    0,   92.694888595512,   169.24202318572,   95.684907205532,                 0,                 0,                -0,                    0,                    0,  -101.76695087432,  -65.396123989791,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,                    0,                    0,                 0,                 0,                 0,   1.3145728585055,  0.32459557975826,  -1.2228851211538,                    0,                    0,  -97.413836836068,  -51.396736549005,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,                    0,                    0,                 0,                 0,                 0,                 0,                 0,                -0,   1.337119696093e-05,                    0,  -2159.2881686561,  -72.911819827435,
          6378216.5743757,   140.39114813738,  -30.694825535791,                 0,                 0,                 0,                -0,                -0,                 0,                    0,                    0,                 0,                 0,                 0,                 0,                 0,                -0,                    0,   1.337119696093e-08,  -97.411606143116,   52.366839310422,
          6378216.5743757,   140.39114813738,  -30.694825535791,   174.53822235358,    174.6036819718,   83.943030407854,  -2.0976384126696,  -1.2585038772567,  0.28488450219879,  4.3459141435209e-05,  4.3459141435209e-08,   92.694888595512,   169.24202318572,   95.684907205532,   1.3145728585055,  0.32459557975826,  -1.2228851211538,   1.337119696093e-05,   1.337119696093e-08,   4606.6882833029,  -509.79806905314,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,                   -0,                   -0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,   234.81339443205,    158.0521247723,
          6377995.3834628,  -189.91740421794,   162.10648824379,   76.739687020527,   113.16369519166,  -133.07824409693,                -0,                -0,                -0,                   -0,                   -0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,   325.22950987363,   165.18238758225,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,   -2.191708384214,  -1.1114012033863, -0.92234346293703,                   -0,                   -0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,   234.81485209894,   94.898016743954,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0, -4.1157026208454e-05,                   -0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,  -6111.7048082144,   337.63531823653,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,                   -0, -4.1157026208454e-08,                 0,                 0,                 0,                -0,                -0,                -0,                    0,                    0,   234.80034127725,   723.60756665696,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,                   -0,                   -0,   153.93813002321,   194.77807307531,   16.645615932174,                -0,                -0,                -0,                    0,                    0,    278.9286757252,   247.64441339712,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,                   -0,                   -0,                 0,                 0,                 0, -0.23110088349072,  -1.7986496706778,  -0.2228008500467,                    0,                    0,   234.81355612102,   165.57138247802,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,                   -0,                   -0,                 0,                 0,                 0,                -0,                -0,                -0,  8.6198179829814e-05,                    0,  -13057.165186401,   534.91857999321,
          6377995.3834628,  -189.91740421794,   162.10648824379,                 0,                 0,                -0,                -0,                -0,                -0,                   -0,                   -0,                 0,                 0,                 0,                -0,                -0,                -0,                    0,  8.6198179829814e-08,   234.83885820499,   1342.5347371508,
          6377995.3834628,  -189.91740421794,   162.10648824379,   76.739687020527,   113.16369519166,  -133.07824409693,   -2.191708384214,  -1.1114012033863, -0.92234346293703, -4.1157026208454e-05, -4.1157026208454e-08,   153.93813002321,   194.77807307531,   16.645615932174, -0.23110088349072,  -1.7986496706778,  -0.2228008500467,  8.6198179829814e-05,  8.6198179829814e-08,  -19269.137843324,   2505.6004673797,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,                    0,                    0,                -0,                -0,                -0,                -0,                 0,                -0,                   -0,                   -0,   29.169731910956,    14.98165868074,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,  -157.40823136265,   177.79918679469,  -211.13344425527,                 0,                 0,                -0,                    0,                    0,                -0,                -0,                -0,                -0,                 0,                -0,                   -0,                   -0,   70.764822839938,   6.3093694777457,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,   1.7061147444169,  0.31768205864452,  -1.2165088532694,                    0,                    0,                -0,                -0,                -0,                -0,                 0,                -0,                   -0,                   -0,   29.167548651083,   109.57603507085,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,  5.7575769125104e-05,                    0,                -0,                -0,                -0,                -0,                 0,                -0,                   -0,                   -0,   8907.4998862414,  -236.24243461273,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,                    0,  5.7575769125104e-08,                -0,                -0,                -0,                -0,                 0,                -0,                   -0,                   -0,   29.187992363542,  -776.19033144736,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,                    0,                    0,  -91.115152555781,   -75.33453681093,  -99.262920977263,                -0,                 0,                -0,                   -0,                   -0,   29.906896412234,   1.9492779776124,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,                    0,                    0,                -0,                -0,                -0, -0.15243536605727,  0.23200370471397,  -1.4541764294504,                   -0,                   -0,    29.17049813919,   50.624470733575,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,                    0,                    0,                -0,                -0,                -0,                -0,                 0,                -0, -4.9201204789661e-06,                   -0,   787.86483285298,   -6.529575311787,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,                -0,                 0,                -0,                 0,                 0,                -0,                    0,                    0,                -0,                -0,                -0,                -0,                 0,                -0,                   -0, -4.9201204789661e-09,   29.168278461234,  -52.627630757285,
          6378026.9560028,  -5.5426738766482,  -85.732805588844,  -157.40823136265,   177.79918679469,  -211.13344425527,   1.7061147444169,  0.31768205864452,  -1.2165088532694,  5.7575769125104e-05,  5.7575769125104e-08,  -91.115152555781,   -75.33453681093,  -99.262920977263, -0.15243536605727,  0.23200370471397,  -1.4541764294504, -4.9201204789661e-06, -4.9201204789661e-09,   9708.5426879525,  -1008.0004178734,
        std::numeric_limits<double>::quiet_NaN()
    };

    runSceneToImageWithAPOs(testName, sicdName, 16, testData);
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
                mat(jj,ii) = mat(ii, jj) = val;
            }
        }
    }
    return mat;
}

void invalidate_error_parameters(scene::Errors& errs)
{
    errs = scene::Errors();

    // Invalidate monostatic parameters
    errs.mFrameType = scene::FrameType::NOT_SET;
    errs.mSensorErrorCovar = nan("");
    errs.mIonoErrorCovar = nan("");
    errs.mTropoErrorCovar = nan("");
    errs.mApoErrorCovar = nan("");
    errs.mCompositeApoErrorCovar = nan("");
    errs.mVarClkSF = nan("");
    errs.mPositionCorrCoefZero = nan("");
    errs.mPositionDecorrRate = nan("");
    errs.mRangeCorrCoefZero = nan("");
    errs.mRangeDecorrRate = nan("");

    // Invalidate bistatic APO parameters
    errs.mBistaticApoErrorCovar = nan("");
    errs.mBistaticCompositeApoErrorCovar = nan("");

    // Invalidate bistatic component parameters
    errs.mBistaticSensorErrorCovar = nan("");
    errs.mBistaticAtmosphericErrorCovar = nan("");
    errs.mUnmodeledErrorCovar = nan("");
}


TEST_CASE(testMonostaticComponentErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.3.0.xml");
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    // Outputs of this generator must match the python generator outputs in the
    // script being used to generate the testData array below
    std::mt19937 rng(1357);

    errs.mSensorErrorCovar = random_covariance_matrix<7>(rng);
    errs.mVarClkSF = random_covariance_matrix<1>(rng)(0, 0) * 1e-12;
    errs.mTropoErrorCovar = random_covariance_matrix<1>(rng);

    // sarkit only uses IonoRangeVertical and ignores the Rate and CC terms
    //errs.mIonoErrorCovar = random_covariance_matrix<2>(rng);
    errs.mIonoErrorCovar = math::linear::MatrixMxN<2, 2>({random_covariance_matrix<1>(rng)(0, 0), 0., 0., 0.});
    errs.mUnmodeledErrorCovar = random_covariance_matrix<2>(rng);

    scene::FrameType frameTypes[3] = {scene::FrameType::ECF, scene::FrameType::RIC_ECF, scene::FrameType::RIC_ECI};

    double testData[] = {
          55.330458302345,    670.1842297176,    670.1842297176,   -379091.5980176,
          59.922458746301,   1165.0397958176,   1165.0397958176,   578379.50090508,
          60.959036667695,   1188.2304875294,   1188.2304875294,   583913.74645035,
    };

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    size_t idx = 0;
    for (size_t ti = 0; ti < 3; ti++)
    {
        errs.mFrameType = frameTypes[ti];

        auto sixResult = proj->computeComponentErrorNoApo(proj->imageGridToECEF({0., 0.}));
        math::linear::MatrixMxN<2,2> sarkitResult(&testData[idx]);

        TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);

        idx += 4;
    }
}

TEST_CASE(testMonostaticComponentApoErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.3.0.xml");
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    // Outputs of this generator must match the python generator outputs in the
    // script being used to generate the testData array below
    std::mt19937 rng(1357);

    errs.mApoErrorCovar = random_covariance_matrix<8>(rng);
    for (size_t ii = 0; ii < 8; ii++)
    {
        bool isTime1 = (ii == 6 || ii == 7);
        for (size_t jj = 0; jj < 8; jj++)
        {
            bool isTime2 = (jj == 6 || jj == 7);
            if (isTime1)
                errs.mApoErrorCovar(ii, jj) *= 1e-9;
            if (isTime2)
                errs.mApoErrorCovar(ii, jj) *= 1e-9;
        }
    }

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    auto sixResult = proj->computeComponentErrorApo(proj->imageGridToECEF({0., 0.}));
    math::linear::MatrixMxN<2,2> sarkitResult({
        5.9068025567003,   320.10103201673,   320.10103201673,   142851.17711873
    });

    TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);
}

TEST_CASE(testMonostaticCompositeErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.3.0.xml");
    const scene::Vector3 scp({6378137., 0., 0.});
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    errs.mCompositeErrorCovar = math::linear::MatrixMxN<2,2>({
                  6.40625,           14.1875,           14.1875,           5.78125
    });

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    auto sixResult = proj->computeCompositeErrorNoApo(scp);
    math::linear::MatrixMxN<2,2> sarkitResult({
        6.40625,           14.1875,           14.1875,           5.78125
    });

    TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);
}

TEST_CASE(testMonostaticCompositeApoErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.3.0.xml");
    const scene::Vector3 scp({6378137., 0., 0.});
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    errs.mCompositeApoErrorCovar = math::linear::MatrixMxN<2,2>({
                  6.40625,           14.1875,           14.1875,           5.78125
    });

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    auto sixResult = proj->computeCompositeErrorApo(scp);
    math::linear::MatrixMxN<2,2> sarkitResult({
        6.40625,           14.1875,           14.1875,           5.78125
    });

    TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);
}


TEST_CASE(testBistaticComponentErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    // Outputs of this generator must match the python generator outputs in the
    // script being used to generate the testData array below
    std::mt19937 rng(1357);

    auto pvCov = random_covariance_matrix<12>(rng);
    auto xrtfCov = random_covariance_matrix<4>(rng).scale(1e-17);
    auto atmCov = random_covariance_matrix<2>(rng).scale(1e-17);
    auto unmodeled = random_covariance_matrix<2>(rng);

    errs.mBistaticSensorErrorCovar = 0.;
    for (size_t i1 = 0; i1 < 6; i1++)
    {
        for (size_t i2 = 0; i2 < 6; i2++)
        {
            errs.mBistaticSensorErrorCovar(i1, i2) = pvCov(i1, i2);
            errs.mBistaticSensorErrorCovar(8 + i1, 8 + i2) = pvCov(6 + i1, 6 + i2);
            errs.mBistaticSensorErrorCovar(i1, 8 + i2) = pvCov(i1, 6 + i2);
            errs.mBistaticSensorErrorCovar(8 + i1, i2) = pvCov(6 + i1, i2);
        }
    }
    for (size_t i1 = 0; i1 < 2; i1++)
    {
        for (size_t i2 = 0; i2 < 2; i2++)
        {
            errs.mBistaticSensorErrorCovar(6 + i1, 6 + i2) = xrtfCov(i1, i2);
            errs.mBistaticSensorErrorCovar(14 + i1, 14 + i2) = xrtfCov(2 + i1, 2 + i2);
            errs.mBistaticSensorErrorCovar(6 + i1, 14 + i2) = xrtfCov(i1, 2 + i2);
            errs.mBistaticSensorErrorCovar(14 + i1, 6 + i2) = xrtfCov(2 + i1, i2);
        }
    }
    errs.mBistaticAtmosphericErrorCovar = atmCov;
    errs.mUnmodeledErrorCovar = unmodeled;

    scene::FrameType frameTypes[3] = {scene::FrameType::ECF, scene::FrameType::RIC_ECF, scene::FrameType::RIC_ECI};

    double testData[] = {
          17.787377698257,  -298.77008688505,  -298.77008688505,  -12661.618221199,
          16.667756562387,  -291.91193260119,  -291.91193260119,  -33.790803060599,
          16.743346981942,  -292.72489823451,  -292.72489823451,   -655.1992854918,
          16.432892456791,  -535.30231121625,  -535.30231121625,  -623.31608154537,
           14.27010202433,   -438.3447349504,   -438.3447349504,   7604.5560587749,
          14.408257250046,  -444.46721280389,  -444.46721280389,   7221.6962607353,
          16.475990079377,  -522.64095895016,  -522.64095895016,  -1748.6746224108,
          14.355093957186,  -430.71408081179,  -430.71408081179,   6862.5393860519,
          14.490500804995,  -436.54532512216,  -436.54532512216,   6458.0072977748,
    };

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    size_t idx = 0;
    for (size_t ti = 0; ti < 3; ti++)
    {
        errs.mTxFrameType = frameTypes[ti];
        for (size_t ri = 0; ri < 3; ri++)
        {
            errs.mRcvFrameType = frameTypes[ri];

            auto sixResult = proj->computeComponentErrorNoApo(proj->imageGridToECEF({0., 0.}));
            math::linear::MatrixMxN<2,2> sarkitResult(&testData[idx]);

            TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);

            idx += 4;
        }
    }
}

TEST_CASE(testBistaticComponentApoErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    // Outputs of this generator must match the python generator outputs in the
    // script being used to generate the testData array below
    std::mt19937 rng(1357);

    errs.mBistaticApoErrorCovar = random_covariance_matrix<16>(rng);
    for (size_t ii = 0; ii < 16; ii++)
    {
        bool isTime1 = (ii == 6 || ii == 7 || ii == 14 || ii == 15);
        for (size_t jj = 0; jj < 16; jj++)
        {
            bool isTime2 = (jj == 6 || jj == 7 || jj == 14 || jj == 15);
            if (isTime1)
                errs.mBistaticApoErrorCovar(ii, jj) *= 1e-9;
            if (isTime2)
                errs.mBistaticApoErrorCovar(ii, jj) *= 1e-9;
        }
    }

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    auto sixResult = proj->computeComponentErrorApo(proj->imageGridToECEF({0., 0.}));
    math::linear::MatrixMxN<2,2> sarkitResult({
        2.7495589000063,   427.84256819643,   427.84256819643,   184.38710447078
    });

    TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);
}

TEST_CASE(testBistaticCompositeErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    const scene::Vector3 scp({6378137., 0., 0.});
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    errs.mBistaticCompositeErrorCovar = math::linear::MatrixMxN<2,2>({
                  6.40625,           14.1875,           14.1875,           5.78125
    });

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    auto sixResult = proj->computeCompositeErrorNoApo(scp);
    math::linear::MatrixMxN<2,2> sarkitResult({
        6.7795396558074,   1337.7572998089,   1337.7572998089,   48508.239848682
    });

    TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);
}

TEST_CASE(testBistaticCompositeApoErrors)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    const scene::Vector3 scp({6378137., 0., 0.});
    auto& errs = proj->getErrors();

    // Invalidate all parameters to check that ones we do not explicitly set are
    // not being used in any calculation
    invalidate_error_parameters(errs);

    errs.mBistaticCompositeApoErrorCovar = math::linear::MatrixMxN<2,2>({
                  6.40625,           14.1875,           14.1875,           5.78125
    });

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    auto sixResult = proj->computeCompositeErrorApo(scp);
    math::linear::MatrixMxN<2,2> sarkitResult({
        6.7795396558074,   1337.7572998089,   1337.7572998089,   48508.239848682
    });

    TEST_ASSERT_EQ_MATRIX(sixResult, sarkitResult, absTol, relTol);
}


TEST_CASE(testMonostaticFinalError)
{
    auto proj = buildProjectionModel("example-sicd-1.3.0.xml");
    const scene::Vector3 scp({6378137., 0., 0.});
    auto& errs = proj->getErrors();

    // Invalidate all parameters because they should not be used below
    invalidate_error_parameters(errs);

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    math::linear::MatrixMxN<2, 2> c_ilpt_rgaz({12.3456, 3.4567, 3.4567, 78.1234});

    math::linear::MatrixMxN<2, 2> c_il_sel(0.);
    c_il_sel(0, 0) = math::square(0.5);
    c_il_sel(0, 1) = c_il_sel(1, 0) = math::square(0.1);
    c_il_sel(1, 1) = math::square(0.6);
    double var_hae = math::square(1.5);

    auto c_i2s = proj->computeImageToSceneError(scp, c_ilpt_rgaz, c_il_sel, var_hae);

    math::linear::MatrixMxN<3,3> c_i2s_expected({
                     2.25, -0.97738578003487,  -0.8756508934542, -0.97738578003487,   50.138281563051,  -30.655195410992,  -0.8756508934542,  -30.655195410992,   46.040542768561,
    });

    TEST_ASSERT_EQ_MATRIX(c_i2s, c_i2s_expected, absTol, relTol);

    math::linear::MatrixMxN<3, 3> c_pt_sel(0.);
    c_pt_sel(0, 0) = math::square(0.5);
    c_pt_sel(1, 1) = math::square(0.6);
    c_pt_sel(2, 2) = math::square(0.7);
    c_pt_sel(0, 1) = c_pt_sel(1, 0) = math::square(0.1);
    c_pt_sel(0, 2) = c_pt_sel(2, 0) = math::square(0.2);
    c_pt_sel(1, 2) = c_pt_sel(2, 1) = math::square(0.3);

    auto c_s2i = proj->computeSceneToImageError(scp, c_ilpt_rgaz, c_pt_sel);

    math::linear::MatrixMxN<2,2> c_s2i_expected({
          12.829410127258,   3.4639720629176,   3.4639720629176,   78.474131130637,
    });

    TEST_ASSERT_EQ_MATRIX(c_s2i, c_s2i_expected, absTol, relTol);
}

TEST_CASE(testBistaticFinalError)
{
    auto proj = buildProjectionModel("example-sicd-1.5-errs.xml");
    const scene::Vector3 scp({6378137., 0., 0.});
    auto& errs = proj->getErrors();

    // Invalidate all parameters because they should not be used below
    invalidate_error_parameters(errs);

    constexpr double absTol = 1e-6;
    constexpr double relTol = 1e-6;

    math::linear::MatrixMxN<2, 2> c_ilpt_rgaz({12.3456, 3.4567, 3.4567, 78.1234});

    math::linear::MatrixMxN<2, 2> c_il_sel(0.);
    c_il_sel(0, 0) = math::square(0.5);
    c_il_sel(0, 1) = c_il_sel(1, 0) = math::square(0.1);
    c_il_sel(1, 1) = math::square(0.6);
    double var_hae = math::square(1.5);

    auto c_i2s = proj->computeImageToSceneError(scp, c_ilpt_rgaz, c_il_sel, var_hae);

    math::linear::MatrixMxN<3,3> c_i2s_expected({
                     2.25, -0.32776150458015,   2.5977453439351, -0.32776150458015,   78.163665466418,   4.8603013155746,   2.5977453439351,   4.8603013155746,   32.780587021498,
    });

    TEST_ASSERT_EQ_MATRIX(c_i2s, c_i2s_expected, absTol, relTol);

    math::linear::MatrixMxN<3, 3> c_pt_sel(0.);
    c_pt_sel(0, 0) = math::square(0.5);
    c_pt_sel(1, 1) = math::square(0.6);
    c_pt_sel(2, 2) = math::square(0.7);
    c_pt_sel(0, 1) = c_pt_sel(1, 0) = math::square(0.1);
    c_pt_sel(0, 2) = c_pt_sel(2, 0) = math::square(0.2);
    c_pt_sel(1, 2) = c_pt_sel(2, 1) = math::square(0.3);

    auto c_s2i = proj->computeSceneToImageError(scp, c_ilpt_rgaz, c_pt_sel);

    math::linear::MatrixMxN<2,2> c_s2i_expected({
          12.644762711639,   3.4041384790063,   3.4041384790063,   78.513982803088,
    });

    TEST_ASSERT_EQ_MATRIX(c_s2i, c_s2i_expected, absTol, relTol);
}


TEST_CASE(testMonostaticFieldMapping)
{
    /* When reading a SICD file, the XML fields are mapped directly into a
     * six::ErrorStatistics structure.  As stored in XML, the metadata contains
     * a lot of standard deviations and correlation coefficients.  The
     * projection and error propagation functions use a six::Errors structure,
     * which contains the same information as covariance matrices.  The
     * six::getErrors function performs the mapping between structure types.
     *
     * This test checks the trickier parts of the error statistics mapping,
     * along with the Adjustable Parameter Offsets (APOs) mapping.  This test is
     * limited to values used in monostatic error propagation.
     */
    six::ErrorStatistics errorStats;

    errorStats.compositeSCP.reset(new six::CompositeSCP(six::CompositeSCP::RG_AZ));
    errorStats.compositeSCP->xErr = 5;
    errorStats.compositeSCP->xyErr = 0.1;
    errorStats.compositeSCP->yErr = 6;

    errorStats.components.reset(new six::Components());
    errorStats.components->posVelError.reset(new six::PosVelError());
    errorStats.components->posVelError->p1 = 1.;
    errorStats.components->posVelError->p2 = 2.;
    errorStats.components->posVelError->p3 = 3.;
    errorStats.components->posVelError->v1 = 0.1;
    errorStats.components->posVelError->v2 = 0.2;
    errorStats.components->posVelError->v3 = 0.3;
    errorStats.components->posVelError->corrCoefs.reset(new six::CorrCoefs());
    errorStats.components->posVelError->corrCoefs->p2v1 = 0.5;
    errorStats.components->radarSensor.reset(new six::RadarSensor());
    errorStats.components->radarSensor->rangeBias = 4;
    errorStats.components->tropoError.reset(new six::TropoError());
    errorStats.components->tropoError->tropoRangeVertical = 1.0;
    errorStats.components->ionoError.reset(new six::IonoError());
    errorStats.components->ionoError->ionoRangeVertical = 1.0;
    errorStats.components->ionoError->ionoRangeRateVertical = 0.1;
    errorStats.components->ionoError->ionoRgRgRateCC = 0.2;

    errorStats.unmodeled = six::Unmodeled();
    auto& unmodeled = six::value(errorStats.unmodeled);
    unmodeled.Xrow = 1.7;
    unmodeled.Ycol = 1.8;
    unmodeled.XrowYcol = -0.86;

    errorStats.adjustableParameterOffsets.reset(new six::AdjustableParameterOffsets());
    errorStats.adjustableParameterOffsets->arpPosSCPCOA = {11., 12., 13.};
    errorStats.adjustableParameterOffsets->arpVel = {1., 2., 3.};
    errorStats.adjustableParameterOffsets->rcvTimeSCPCOA = 1.001;
    errorStats.adjustableParameterOffsets->txTimeSCPCOA = 1.000;

    scene::Errors errors;
    const double grazeAngDeg = 30.;
    six::getErrors(&errorStats, grazeAngDeg, errors);

    // errorStats.compositeSCP as a covariance matrix
    TEST_ASSERT_ALMOST_EQ(errors.mCompositeErrorCovar(0, 0), 25.);
    TEST_ASSERT_ALMOST_EQ(errors.mCompositeErrorCovar(1, 0), 3.);
    TEST_ASSERT_ALMOST_EQ(errors.mCompositeErrorCovar(0, 1), 3.);
    TEST_ASSERT_ALMOST_EQ(errors.mCompositeErrorCovar(1, 1), 36.);

    // check the diagonal and only one cross term
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(0, 0), 1.);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(1, 1), 4.);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(2, 2), 9.);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(3, 3), 0.01);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(4, 4), 0.04);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(5, 5), 0.09);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(6, 6), 16.);
    TEST_ASSERT_ALMOST_EQ(errors.mSensorErrorCovar(1, 3), 0.1);

    // tropo covariance is calculated from tropoRangeVertical and the grazing
    // angle passed to six::getErrors
    TEST_ASSERT_ALMOST_EQ(errors.mTropoErrorCovar(0, 0), 4.);

    // iono covariance is calculated from tropoRangeVertical and the grazing
    // angle passed to six::getErrors.  Note that error propagation does not use
    // the range rate or cross terms currently.
    TEST_ASSERT_ALMOST_EQ(errors.mIonoErrorCovar(0, 0), 4.);
    TEST_ASSERT_ALMOST_EQ(errors.mIonoErrorCovar(0, 1), 0.08);
    TEST_ASSERT_ALMOST_EQ(errors.mIonoErrorCovar(1, 0), 0.08);
    TEST_ASSERT_ALMOST_EQ(errors.mIonoErrorCovar(1, 1), 0.04);

    // errorStats.unmodeled as a covariance matrix
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(0, 0), 2.89);
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(0, 1), -2.6316);
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(1, 0), -2.6316);
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(1, 1), 3.24);

    // mParams[6] is the range bias calculated from the rcvTimeSCPCOA and
    // txTimeSCPCOA parameters
    auto apos = six::sicd::Utilities::getAdjustableParams(&errorStats);
    TEST_ASSERT_EQ(apos->getNumParams(), 7);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[0], 11.);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[1], 12.);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[2], 13.);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[3], 1.);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[4], 2.);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[5], 3.);
    TEST_ASSERT_ALMOST_EQ(apos->mParams[6], 149896.229);
}

TEST_CASE(testBistaticFieldMapping)
{
    // Test the ErrorStatistics and APO field mappings for bistatic images
    six::ErrorStatistics errorStats;

    errorStats.bistaticCompositeSCP.reset(new six::BistaticCompositeSCP());
    errorStats.bistaticCompositeSCP->rAvg = 5;
    errorStats.bistaticCompositeSCP->rAvgRdotAvg = 0.1;
    errorStats.bistaticCompositeSCP->rdotAvg = 6;

    errorStats.bistaticComponents.reset(new six::BistaticComponents());
    for (size_t i1 = 0; i1 < 6; i1++)
    {
        for (size_t i2 = 0; i2 < 6; i2++)
        {
            double sum = i1 + i2;
            double diff = (int)i1 - (int)i2;
            errorStats.bistaticComponents->posVelError.txPVCov(i1, i2) = sum + abs(diff)*0.1;
            errorStats.bistaticComponents->posVelError.rcvPVCov(i1, i2) = 2*sum + abs(diff)*0.2;
            errorStats.bistaticComponents->posVelError.txRcvPVXCov(i1, i2) = diff;
        }
    }
    for (size_t i1 = 0; i1 < 4; i1++)
    {
        for (size_t i2 = 0; i2 < 4; i2++)
        {
            errorStats.bistaticComponents->radarSensor.txRcvTimeFreq(i1, i2) = (i1 + i2) / 1e9;
        }
    }
    errorStats.bistaticComponents->atmosphericError.rcvSCP = 1.0;
    errorStats.bistaticComponents->atmosphericError.txRcvCC = 0.1;
    errorStats.bistaticComponents->atmosphericError.txSCP = 2.0;

    errorStats.unmodeled = six::Unmodeled();
    auto& unmodeled = six::value(errorStats.unmodeled);
    unmodeled.Xrow = 1.7;
    unmodeled.Ycol = 1.8;
    unmodeled.XrowYcol = -0.86;

    errorStats.bistaticAdjustableParameterOffsets.reset(new six::BistaticAdjustableParameterOffsets());
    errorStats.bistaticAdjustableParameterOffsets->txPlatform.apcPosSCPCOA = {1., 2., 3.};
    errorStats.bistaticAdjustableParameterOffsets->txPlatform.apcVel = {4., 5., 6.};
    errorStats.bistaticAdjustableParameterOffsets->txPlatform.timeSCPCOA = 7;
    errorStats.bistaticAdjustableParameterOffsets->txPlatform.clockFreqSF = 8.;
    errorStats.bistaticAdjustableParameterOffsets->rcvPlatform.apcPosSCPCOA = {9., 10., 11.};
    errorStats.bistaticAdjustableParameterOffsets->rcvPlatform.apcVel = {12., 13., 14.};
    errorStats.bistaticAdjustableParameterOffsets->rcvPlatform.timeSCPCOA = 15;
    errorStats.bistaticAdjustableParameterOffsets->rcvPlatform.clockFreqSF = 16.;

    scene::Errors errors;
    const double grazeAngDeg = nan("");  // should not be used for bistatic
    six::getErrors(&errorStats, grazeAngDeg, errors);

    // check covariance matrix symmetry
    for (size_t i1 = 0; i1 < 16; i1++)
    {
        for (size_t i2 = i1 + 1; i2 < 16; i2++)
        {
            TEST_ASSERT_EQ(errors.mBistaticSensorErrorCovar(i1, i2), errors.mBistaticSensorErrorCovar(i2, i1));
        }
    }

    // errorStats.bistaticCompositeSCP as a covariance matrix
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticCompositeErrorCovar(0, 0), 25.);
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticCompositeErrorCovar(1, 0), 3.);
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticCompositeErrorCovar(0, 1), 3.);
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticCompositeErrorCovar(1, 1), 36.);

    // errorStats.atmosphericError as a covariance matrix
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticAtmosphericErrorCovar(0, 0), 1.);
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticAtmosphericErrorCovar(0, 1), 0.2);
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticAtmosphericErrorCovar(1, 0), 0.2);
    TEST_ASSERT_ALMOST_EQ(errors.mBistaticAtmosphericErrorCovar(1, 1), 4.);

    // errorStats.unmodeled as a covariance matrix
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(0, 0), 2.89);
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(0, 1), -2.6316);
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(1, 0), -2.6316);
    TEST_ASSERT_ALMOST_EQ(errors.mUnmodeledErrorCovar(1, 1), 3.24);

    // check the order of parameters
    auto apos = six::sicd::Utilities::getAdjustableParams(&errorStats);
    TEST_ASSERT_EQ(apos->getNumParams(), 16);
    for (size_t ii = 0; ii < 16; ii++)
    {
        TEST_ASSERT_ALMOST_EQ(apos->mParams[ii], ii + 1);
    }
}


TEST_MAIN(
    TEST_CHECK(testMonostaticImageToScene);
    TEST_CHECK(testBistaticImageToScene);

    TEST_CHECK(testMonostaticImageToConstHAE);
    TEST_CHECK(testBistaticImageToConstHAE);

    TEST_CHECK(testMonostaticSceneToImage);
    TEST_CHECK(testBistaticSceneToImage);

    TEST_CHECK(testMonostaticSensitivity);
    TEST_CHECK(testBistaticSensitivity);

    TEST_CHECK(testMonostaticPartials);
    TEST_CHECK(testBistaticPartials);

    TEST_CHECK(testMonostaticSceneToImageWithAPOs);
    TEST_CHECK(testBistaticSceneToImageWithAPOs);

    TEST_CHECK(testMonostaticComponentErrors);
    TEST_CHECK(testMonostaticComponentApoErrors);
    TEST_CHECK(testMonostaticCompositeErrors);
    TEST_CHECK(testMonostaticCompositeApoErrors);

    TEST_CHECK(testBistaticComponentErrors);
    TEST_CHECK(testBistaticComponentApoErrors);
    TEST_CHECK(testBistaticCompositeErrors);
    TEST_CHECK(testBistaticCompositeApoErrors);

    TEST_CHECK(testMonostaticFinalError);
    TEST_CHECK(testBistaticFinalError);

    TEST_CHECK(testMonostaticFieldMapping);
    TEST_CHECK(testBistaticFieldMapping);
    )
