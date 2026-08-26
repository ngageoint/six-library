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

#define  TEST_ASSERT_EQ_MATRIX(X1, X2, tol) \
{ \
    for (size_t i1 = 0; i1 < X1.rows(); i1++) \
    { \
        for (size_t i2 = 0; i2 < X1.cols(); i2++) \
        { \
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
    const std::string sicdName = "example-sicd-1.5.xml";

    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //   normal x             normal y           normal z          input row           input col           ecef x             ecef y            ecef z
        -0.079643894139308, -0.13746725638809, -0.98729914592663,  -130.87870921576,  -87.955996939319,   6378273.0124999,   97.355633811957,  -24.527294603863,
         0.37472303407218,   0.69546667347505, -0.61311398110081,   142.73541951971,   84.602241960468,   6377668.4327548,  -48.383161604279,  -341.26087922694,
        -0.53118023180865,   0.80359691826972, -0.26847635702818,  -52.267415711084,  -80.249314624135,   6378231.3430148,   77.401878972928,   45.019855981272,
         0.87311862424296,  -0.47633321431809,   0.1037811974178,   47.188201721851,  -150.36759091022,   6378188.5207313,   129.22133363676,   159.65033709559,
        0.084019423164199,  -0.57168376044708, -0.81616077740372,   82.922901127018,   212.06537532957,   6378215.5475236,  -239.35448693506,   175.74305794187,
         0.13547455397634,  -0.46127475137021,  0.87685360749287,  -120.84205697781,   215.46295287999,   6378229.2757554,   -196.7885533826,  -117.77862000427,
        -0.30307274429337,  -0.72323000426274,  0.62055239311488,   80.273977488179,  -193.96899091483,   6378186.8364746,   164.56713341323,   216.13640880522,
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
    const std::string sicdName = "example-sicd-1.5.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //     hae              input row          input col            ecef x            ecef y              ecef z
         -47.381656708293,  -130.87870921576,  -87.955996939319,   6378089.6127283,   124.08474609933,  -236.32979452489,
          72.396384498238,   142.73541951971,   84.602241960468,   6378209.3887676,  -127.22041119081,   283.61497465007,
         -21.211062398496,  -52.267415711084,  -80.249314624135,   6378115.7876248,   94.237777568958,   -88.39452475072,
         -60.858024189319,   47.188201721851,  -150.36759091022,   6378076.1402434,   145.59386324834,   29.927668172081,
         -33.842761896861,   82.922901127018,   212.06537532957,   6378103.1531726,  -222.99711765138,   46.029840376942,
          80.551675401754,  -120.84205697781,   215.46295287999,   6378217.5473311,  -195.08078558593,  -131.32085705034,
         -94.198116641343,   80.273977488179,  -193.96899091483,   6378042.7989879,   185.55272673665,   49.880161272649,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToConstHAE(testName, sicdName, scp, testData);
}


void runSceneToImage(const std::string& testName, const std::string& sicdName, const scene::Vector3& /*scp*/, const double testData[])
{
    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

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
    const scene::Vector3 scp({6378137., 0., 0.});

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

    runSceneToImage(testName, sicdName, scp, testData);
}

TEST_CASE(testBistaticSceneToImage)
{
    const std::string sicdName = "example-sicd-1.5.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    // Table built using a python script that uses sarkit
    const double testData[] = {
        //    ecef x              ecef y            ecef z           input row          input col
          6377940.9664335,  -137.21086966586,   63.286126350415,   206.17617263461,   119.35190136572,
          6377977.2987712,  -238.31923625604,   53.054461670207,   184.69996714187,   221.94741262719,
          6377936.5939409,   -27.56935844398,   131.26215794172,   239.37601599814,  0.55321243606481,
          6377935.6784789,   44.380694770345,   133.54308562014,   232.58104042217,  -70.862031025064,
          6378252.6468581,   67.673583675469,  -32.607229243995,  -116.93448919963,  -58.063271865213,
          6378303.3825817,  -3.3962684920837,   11.540981152979,  -118.24576890488,   7.0531665249607,
          6378312.2324453,   75.533874439807,  -146.09769929403,  -235.76563134676,  -46.507668164728,
        std::numeric_limits<double>::quiet_NaN()
    };

    runSceneToImage(testName, sicdName, scp, testData);
}


TEST_CASE(testMonostaticPartials)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    auto s2ip = proj->sceneToImagePartials(scp);
    auto i2sp = proj->imageToScenePartials({0., 0.}, 0.);
    auto sl2ip = proj->slantToImagePartials({0., 0.});
    auto i2shp = proj->imageToSceneHeightPartial({0., 0.}, 0.);

    constexpr double tol = 0.001;

    // Values calculated in a python script that uses sarkit
    const math::linear::MatrixMxN<2,3> s2ip_expected({-0.500041, -0.557153, -0.662981, 0.0618181, 0.741288, -0.66857});
    const math::linear::MatrixMxN<3,2> i2sp_expected({0, 0, -0.773848, 0.767378, -0.858017, -0.644886});
    const math::linear::MatrixMxN<2,2> sp2ip_expected({-1, 0.000649439, 2.36453e-05, -1.00016});
    const math::linear::MatrixMxN<3,1> i2shp_expected({1, -0.434394, -0.389178});

    TEST_ASSERT_EQ_MATRIX(s2ip, s2ip_expected, tol);
    TEST_ASSERT_EQ_MATRIX(i2sp, i2sp_expected, tol);
    //TEST_ASSERT_EQ_MATRIX(sl2ip, sp2ip_expected, tol);  // TODO: currently inverses of each other
    TEST_ASSERT_EQ_MATRIX(i2shp, i2shp_expected, tol);
}

TEST_CASE(testBistaticPartials)
{
    const std::string sicdName = "example-sicd-1.5.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    auto s2ip = proj->sceneToImagePartials(scp);
    auto i2sp = proj->imageToScenePartials({0., 0.}, 0.);
    auto sl2ip = proj->slantToImagePartials({0., 0.});
    auto i2shp = proj->imageToSceneHeightPartial({0., 0.}, 0.);

    constexpr double tol = 0.001;

    // Values calculated in a python script that uses sarkit
    const math::linear::MatrixMxN<2,3> s2ip_expected({-0.757737, -0.124445, 0.640601, 0.0328415, -0.987681, -0.153062});
    const math::linear::MatrixMxN<3,2> i2sp_expected({0, 0, -0.234846, -0.982882, 1.51541, -0.190938});
    const math::linear::MatrixMxN<2,2> sp2ip_expected({-1.00001, -1.19762e-10, 2.51704e-05, -1.00001});
    const math::linear::MatrixMxN<3,1> i2shp_expected({1, -0.145672, 1.15455});

    TEST_ASSERT_EQ_MATRIX(s2ip, s2ip_expected, tol);
    TEST_ASSERT_EQ_MATRIX(i2sp, i2sp_expected, tol);
    //TEST_ASSERT_EQ_MATRIX(sl2ip, sp2ip_expected, tol);  // TODO: not currently implemented in six
    TEST_ASSERT_EQ_MATRIX(i2shp, i2shp_expected, tol);
}


TEST_CASE(testMonostaticSensitivity)
{
    const std::string sicdName = "example-sicd-1.3.0.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    scene::Vector3 gpn = scp;
    gpn.normalize();

    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    auto spsm = proj->computeSlantPlaneSensitivityMatrices();
    auto ilsm = proj->computeImageLocationSensitivityMatrices(scp, gpn);

    auto projMono = dynamic_cast<scene::monostatic::ProjectionModel*>(proj.get());
    auto pvsm = projMono->computePVTSensitivityMatrices(scp);

    // Values calculated in a python script that uses sarkit
    const math::linear::MatrixMxN<2,3> M_SPXY_PT({0.50000024588668, 0.55667026200228, 0.6634138779944, -0.061796546920854, -0.74115819214831, 0.6684801575216});
    const math::linear::MatrixMxN<2,2> M_SPXY_GPXY({0.86602526182165, 0, 0.035678276393903, 0.99745087467114});
    const math::linear::MatrixMxN<2,2> M_GPXY_SPXY({1.154700727663, 0, -0.041303018283867, 1.0025556399755});
    const math::linear::MatrixMxN<3,2> M_PT_GPXY({-0, 0, 0.64278755660239, -0.76604448766187, 0.76604448766187, 0.64278755660239});
    const math::linear::MatrixMxN<3,1> MIL_PT_HAE({1, -0.4343936800155, -0.38917817486853});
    const math::linear::MatrixMxN<2,2> M_RRdot_SPXY({-1, -0, 1.742107424518e-19, -0.0056619541511473});
    const math::linear::MatrixMxN<2,2> M_SPXY_RRdot({-1, -0, -3.0768660042311e-17, -176.61746692127});
    const math::linear::MatrixMxN<2,3> M_IL_PT({-0.50004133526519, -0.55715266367729, -0.66298100978333, 0.061818134444811, 0.74128846989257, -0.66857010168357});
    const math::linear::MatrixMxN<2,2> M_GPXY_IL({-1.1546985369298, -0.00074978772087622, 0.041279237975887, -1.0023704407229});
    const math::linear::MatrixMxN<2,2> M_SPXY_IL({-0.99999810276975, -0.00064933510728249, -2.3641527412014e-05, -0.99984202397711});
    const math::linear::MatrixMxN<2,2> M_IL_SPXY({-1.0000019125876, 0.0006494389449744, 2.3645308020228e-05, -1.0001580163394});
    const math::linear::MatrixMxN<2,2> M_RRdot_IL({0.99999810276975, 0.00064933510728249, 1.3385724426974e-07, 0.0056610596981488});
    const math::linear::MatrixMxN<2,2> M_IL_RRdot({1.0000019125876, -0.1147022613814, -2.3645308020197e-05, 176.64537536687});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_ARP({-0.50000024588668, -0.55667026200228, -0.6634138779944, 0.0003498892153651, 0.004196403702691, -0.0037849040028391});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_VARP({-0, -0, -0, -0.50000024588668, -0.55667026200228, -0.6634138779944});
    const math::linear::MatrixMxN<2,1> M_RRdot_CLK_SF({-1315959.057564});

    constexpr double tol = 0.001;

    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_PT, M_SPXY_PT, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_GPXY, M_SPXY_GPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_GPXY_SPXY, M_GPXY_SPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_GPXY, M_PT_GPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_HAE, MIL_PT_HAE, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_RRdot_SPXY, M_RRdot_SPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_RRdot, M_SPXY_RRdot, tol);

    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_PT, M_IL_PT, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_GPXY_IL, M_GPXY_IL, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_SPXY_IL, M_SPXY_IL, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_SPXY, M_IL_SPXY, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_RRdot_IL, M_RRdot_IL, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_RRdot, M_IL_RRdot, tol);

    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_ARP, M_RRdot_delta_ARP, tol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_VARP, M_RRdot_delta_VARP, tol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_clk_SF, M_RRdot_CLK_SF, tol);
}

TEST_CASE(testBistaticSensitivity)
{
    const std::string sicdName = "example-sicd-1.5.xml";
    const scene::Vector3 scp({6378137., 0., 0.});

    scene::Vector3 gpn = scp;
    gpn.normalize();

    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    auto spsm = proj->computeSlantPlaneSensitivityMatrices();
    auto ilsm = proj->computeImageLocationSensitivityMatrices(scp, gpn);

    auto projBist = dynamic_cast<scene::bistatic::ProjectionModel*>(proj.get());
    auto pvsm = projBist->computePVTSensitivityMatrices(scp);

    // Values calculated in a python script that uses sarkit
    const math::linear::MatrixMxN<2,3> M_SPXY_PT({0.75772850950122, 0.12444371421126, -0.64059446444874, -0.032822079964235, 0.98767404764502, 0.15304472116123});
    const math::linear::MatrixMxN<2,2> M_SPXY_GPXY({0.65256992413769, 0, 0.038111204347784, 0.99873432261537});
    const math::linear::MatrixMxN<2,2> M_GPXY_SPXY({1.5324028322657, 0, -0.058475728891208, 1.001267281354});
    const math::linear::MatrixMxN<3,2> M_PT_GPXY({0, -0, 0.19069790011499, 0.98164877165498, -0.98164877165498, 0.19069790011499});
    const math::linear::MatrixMxN<3,1> MIL_PT_HAE({1, -0.1456717798134, 1.1545534861934});
    const math::linear::MatrixMxN<2,2> M_RRdot_SPXY({-0.97207962129161, -0, -0.00030869324504787, -0.010908484724174});
    const math::linear::MatrixMxN<2,2> M_SPXY_RRdot({-1.0287223166671, -0, 0.029111250390386, -91.671760586866});
    const math::linear::MatrixMxN<2,3> M_IL_PT({-0.75773652738308, -0.12444503112768, 0.64060124286516, 0.032841501281521, -0.98768141595825, -0.15306247232896});
    const math::linear::MatrixMxN<2,2> M_GPXY_IL({-1.532386617354, 1.8351909141937e-10, 0.058449908329507, -1.0012566363386});
    const math::linear::MatrixMxN<2,2> M_SPXY_IL({-0.99998941863628, 1.1975903956535e-10, -2.5169911385449e-05, -0.99998936845074});
    const math::linear::MatrixMxN<2,2> M_IL_SPXY({-1.0000105814757, -1.1976158004386e-10, 2.517044532108e-05, -1.0000106316623});
    const math::linear::MatrixMxN<2,2> M_RRdot_IL({0.97206933536357, -1.1641532182693e-10, 0.00030896454424623, 0.010908368750045});
    const math::linear::MatrixMxN<2,2> M_IL_RRdot({1.0287332020638, 1.0978754893285e-08, -0.029137453290191, 91.672735210066});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_Rcv({-0.38302054884795, 0.05579767891188, 0.31651521004252, 0.00098913968439251, -0.0060671439788449, 0.002266536816195});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_VRcv({-0.0007337589499505, 0.00010689255814395, 0.00060635354646821, -0.38301865393632, 0.055786055981444, 0.31651955208547});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_Xmt({-0.35355189370984, -0.17676687749448, 0.30619361436032, -0.00086500619895025, -0.0047452982163201, -0.0037382756351074});
    const math::linear::MatrixMxN<2,3> M_RRdot_delta_VXmt({0.0007271671007414, 0.00036356489698303, -0.00062976306104205, -0.35355011461019, -0.17675711761253, 0.30620130305073});
    const math::linear::MatrixMxN<2,2> M_RRdot_RTF({149896229, -287158.74363242, 0, -149896229});
    const math::linear::MatrixMxN<2,2> M_RRdot_XTF({-149896228.98635, -308298.74819863, -88.601328227288, 149896229});

    constexpr double tol = 0.001;

    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_PT, M_SPXY_PT, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_GPXY, M_SPXY_GPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_GPXY_SPXY, M_GPXY_SPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_GPXY, M_PT_GPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_PT_HAE, MIL_PT_HAE, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_RRdot_SPXY, M_RRdot_SPXY, tol);
    TEST_ASSERT_EQ_MATRIX(spsm.m_SPXY_RRdot, M_SPXY_RRdot, tol);

    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_PT, M_IL_PT, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_GPXY_IL, M_GPXY_IL, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_SPXY_IL, M_SPXY_IL, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_SPXY, M_IL_SPXY, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_RRdot_IL, M_RRdot_IL, tol);
    TEST_ASSERT_EQ_MATRIX(ilsm.m_IL_RRdot, M_IL_RRdot, tol);

    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_Rcv, M_RRdot_delta_Rcv, tol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_VRcv, M_RRdot_delta_VRcv, tol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_delta_Xmt, M_RRdot_delta_Xmt, tol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_RTF, M_RRdot_RTF, tol);
    TEST_ASSERT_EQ_MATRIX(pvsm.m_RRdot_XTF, M_RRdot_XTF, tol);
}


void runSceneToImageWithAPOs(const std::string& testName, const std::string& sicdName, int numAPOs, const double testData[])
{
    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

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
    const std::string sicdName = "example-sicd-1.5.xml";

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

TEST_MAIN(
    TEST_CHECK(testMonostaticImageToScene);
    TEST_CHECK(testBistaticImageToScene);

    TEST_CHECK(testMonostaticImageToConstHAE);
    TEST_CHECK(testBistaticImageToConstHAE);

    TEST_CHECK(testMonostaticSceneToImage);
    TEST_CHECK(testBistaticSceneToImage);

    TEST_CHECK(testMonostaticPartials);
    TEST_CHECK(testBistaticPartials);

    TEST_CHECK(testMonostaticSensitivity);
    TEST_CHECK(testBistaticSensitivity);

    TEST_CHECK(testMonostaticSceneToImageWithAPOs);
    TEST_CHECK(testBistaticSceneToImageWithAPOs);
    )
