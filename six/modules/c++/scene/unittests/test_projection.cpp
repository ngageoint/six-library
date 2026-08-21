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

    constexpr double tol = 0.010;   // 1 cm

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
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: " << (groundPt - expected).norm() << " m" << std::endl;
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
        // normal x      normal y       normal z     input row   input col    ecef x        ecef y     ecef z
        -0.0796438941, -0.1374672564, -0.9872991459, -130.8787,  -87.9560, 6378607.5858,    -170.4548,     -14.2280,
         0.3747230341,  0.6954666735, -0.6131139811,  142.7354,   84.6022, 6377889.6372,      62.0711,     -80.7748,
        -0.5311802318,  0.8035969183, -0.2684763570,  -52.2674,  -80.2493, 7913702.6881, 1507428.1238, 1473881.9502,
         0.8731186242, -0.4763332143,  0.1037811974,   47.1882, -150.3676, 6378061.7038,    -119.3317,      85.7657,
         0.0840194232, -0.5716837604, -0.8161607774,   82.9229,  212.0654, 6377962.8920,     174.5033,    -140.1552,
         0.1354745540, -0.4612747514,  0.8768536075, -120.8421,  215.4630, 6426148.1711,  -19677.2846,  -17769.1309,
        -0.3030727443, -0.7232300043,  0.6205523931,   80.2740, -193.9690, 5831352.0390, 1196850.0291, 1127837.4569,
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
        // normal x      normal y       normal z     input row   input col    ecef x        ecef y     ecef z
        -0.0796438941, -0.1374672564, -0.9872991459, -130.8787,  -87.9560, 6378273.0125,   97.3556,  -24.5273,
         0.3747230341,  0.6954666735, -0.6131139811,  142.7354,   84.6022, 6377668.4337,  -48.3825, -341.2595,
        -0.5311802318,  0.8035969183, -0.2684763570,  -52.2674,  -80.2493, 6378231.3430,   77.4019,   45.0198,
         0.8731186242, -0.4763332143,  0.1037811974,   47.1882, -150.3676, 6378188.5207,  129.2213,  159.6503,
         0.0840194232, -0.5716837604, -0.8161607774,   82.9229,  212.0654, 6378215.5475, -239.3545,  175.7430,
         0.1354745540, -0.4612747514,  0.8768536075, -120.8421,  215.4630, 6378229.2758, -196.7886, -117.7786,
        -0.3030727443, -0.7232300043,  0.6205523931,   80.2740, -193.9690, 6378186.8366,  164.5673,  216.1366,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToScene(testName, sicdName, scp, testData);
}


void runImageToConstHAE(const std::string& testName, const std::string& sicdName, const scene::Vector3& scp, const double testData[])
{
    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    constexpr double tol = 0.010;   // 1 cm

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

        const scene::Vector3 groundPt = proj->imageToScene(imagePt, hae);

        if (debugPrint)
        {
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: " << (groundPt - expected).norm() << " m" << std::endl;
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
        // hae          input row  input col    ecef x        ecef y     ecef z
        -47.3816567083, -130.8787,  -87.9560, 6378089.6153,   54.3123,  187.4327,
         72.3963844982,  142.7354,   84.6022, 6378209.3926,  -76.9325, -205.1402,
        -21.2110623985,  -52.2674,  -80.2493, 6378115.7881,  -11.9714,  104.8225,
        -60.8580241893,   47.1882, -150.3676, 6378076.1402, -125.5947,   80.1396,
        -33.8427618969,   82.9229,  212.0654, 6378103.1532,  113.4517, -194.6556,
         80.5516754018, -120.8421,  215.4630, 6378217.5474,  223.9297,  -66.4287,
        -94.1981166413,   80.2740, -193.9690, 6378042.7989, -170.2369,   92.8653,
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
        // hae          input row  input col    ecef x        ecef y     ecef z
        -47.3816567083, -130.8787,  -87.9560, 6378089.6127,  124.0847, -236.3298,
         72.3963844982,  142.7354,   84.6022, 6378209.3888, -127.2204,  283.6150,
        -21.2110623985,  -52.2674,  -80.2493, 6378115.7876,   94.2375,  -88.3946,
        -60.8580241893,   47.1882, -150.3676, 6378076.1402,  145.5939,   29.9277,
        -33.8427618969,   82.9229,  212.0654, 6378103.1532, -222.9968,   46.0299,
         80.5516754018, -120.8421,  215.4630, 6378217.5473, -195.0811, -131.3209,
        -94.1981166413,   80.2740, -193.9690, 6378042.7990,  185.5527,   49.8802,
        std::numeric_limits<double>::quiet_NaN()
    };

    runImageToConstHAE(testName, sicdName, scp, testData);
}


void runSceneToImage(const std::string& testName, const std::string& sicdName, const scene::Vector3& /*scp*/, const double testData[])
{
    std::unique_ptr<scene::ProjectionModel> proj;
    std::unique_ptr<scene::SceneGeometry> geom;
    buildProjectionModel(sicdName, proj, geom);

    constexpr double tol = 0.010;   // 1 cm

    constexpr size_t nPerCase = 5;

    for (size_t idx = 0; !std::isnan(testData[idx]); idx += nPerCase)
    {
        const scene::Vector3 scenePt(&testData[idx]);
        types::RowCol<double> expected(testData[idx+3], testData[idx+4]);

        const types::RowCol<double> imagePt = proj->sceneToImage(scenePt);

        if (debugPrint)
        {
            std::cout << "Point: " << idx/nPerCase;
            std::cout << " error: " << (imagePt - expected).normL2() << " m" << std::endl;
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
        // ecef x        ecef y     ecef z  input row  input col
        6377940.9664, -137.2109,   63.2861,  132.4306, -155.9422,
        6377977.2988, -238.3192,   53.0545,  177.3404, -221.7566,
        6377936.5939,  -27.5694,  131.2622,   28.4911, -120.4392,
        6377935.6785,   44.3807,  133.5431,  -12.6160,  -68.7510,
        6378252.6469,   67.6736,  -32.6072,  -73.8584,   79.1551,
        6378303.3826,   -3.3963,   11.5410,  -88.9499,    0.0543,
        6378312.2324,   75.5339, -146.0977,  -32.7194,  164.6258,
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
        // ecef x        ecef y     ecef z  input row  input col
        6377940.9664, -137.2109,   63.2861,  206.1767,  119.3512,
        6377977.2988, -238.3192,   53.0545,  184.7008,  221.9460,
        6377936.5939,  -27.5694,  131.2622,  239.3775,    0.5531,
        6377935.6785,   44.3807,  133.5431,  232.5824,  -70.8619,
        6378252.6469,   67.6736,  -32.6072, -116.9346,  -58.0629,
        6378303.3826,   -3.3963,   11.5410, -118.2445,    7.0535,
        6378312.2324,   75.5339, -146.0977, -235.7678,  -46.5074,
        std::numeric_limits<double>::quiet_NaN()
    };

    runSceneToImage(testName, sicdName, scp, testData);
}


TEST_CASE(testMonostaticSensitivity)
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

TEST_CASE(testBistaticSensitivity)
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
    //TEST_ASSERT_EQ_MATRIX(sl2ip, sp2ip_expected, tol);  // TODO: not currently implemented
    TEST_ASSERT_EQ_MATRIX(i2shp, i2shp_expected, tol);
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
    )
