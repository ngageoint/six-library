/* =========================================================================
 * This file is part of six-c++
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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
#include <stdexcept>
#include <memory>

#include <std/filesystem>

#include <sys/Path.h>
#include <str/Convert.h>
#include <except/Exception.h>
#include <logging/Setup.h>
#include <six/XMLControlFactory.h>
#include <six/NITFReadControl.h>
#include <six/sicd/ComplexXMLControl.h>
#include <six/sicd/Utilities.h>
#include <six/sidd/DerivedXMLControl.h>
#include <six/sidd/Utilities.h>
#include <scene/ECEFToLLATransform.h>

namespace fs = std::filesystem;


int main(int argc, char** argv)
{
    try
    {
        // Parse the command line
        const auto progname(fs::path(argv[0]).filename());
        if (argc != 4 && argc != 5)
        {
            std::cerr << "Usage: " << progname
                      << " <SICD/SIDD pathname> <row pixel> <col pixel>";
            return 1;
        }
        const std::string sixPathname(argv[1]);
        const types::RowCol<double> pixelLoc(str::toType<double>(argv[2]),
                                             str::toType<double>(argv[3]));

        // First, try to read in the file as a SICD, then try read as SIDD
        six::XMLControlRegistry* xmlRegistry = new six::XMLControlRegistry;
        xmlRegistry->addCreator<six::sicd::ComplexXMLControl>();
        xmlRegistry->addCreator<six::sidd::DerivedXMLControl>();

        six::NITFReadControl reader;
        reader.setLogger(logging::setupLogger(progname.string()));
        reader.setXMLControlRegistry(xmlRegistry);
        reader.load(sixPathname);
        // Check to see if it's a SICD
        auto container = reader.getContainer();
        std::unique_ptr<scene::ProjectionModel> projection;
        std::unique_ptr<scene::SceneGeometry> geom;
        types::RowCol<double> imagePt;
        math::linear::MatrixMxN<2, 2> C_ILPT_RRdot;

        if (container->getDataType() == six::DataType::COMPLEX)
        {
            const six::sicd::ComplexData* data =
                    reinterpret_cast<six::sicd::ComplexData*>(
                            container->getData(0));
            geom.reset(six::sicd::Utilities::getSceneGeometry(data));
            projection.reset(six::sicd::Utilities::getProjectionModel(
                    data, geom.get()));
            imagePt = data->pixelToImagePoint(pixelLoc);

            scene::Vector3 groundPt = projection->imageToScene(imagePt, 0);

            C_ILPT_RRdot = projection->computeCompositeErrorNoApo(geom->getReferencePosition());
            std::cout << "C_ILPT_RRdot Composite No APO:\n"
                      << "[ " << C_ILPT_RRdot(0, 0) << ", " << C_ILPT_RRdot(0, 1) << " ]\n"
                      << "[ " << C_ILPT_RRdot(1, 0) << ", " << C_ILPT_RRdot(1, 1) << " ]\n";

            C_ILPT_RRdot = projection->computeComponentErrorNoApo(geom->getReferencePosition());
            std::cout << "C_ILPT_RRdot Component No APO:\n"
                      << "[ " << C_ILPT_RRdot(0, 0) << ", " << C_ILPT_RRdot(0, 1) << " ]\n"
                      << "[ " << C_ILPT_RRdot(1, 0) << ", " << C_ILPT_RRdot(1, 1) << " ]\n";

            C_ILPT_RRdot = projection->computeComponentErrorApo(geom->getReferencePosition());
            std::cout << "C_ILPT_RRdot Component APO:\n"
                      << "[ " << C_ILPT_RRdot(0, 0) << ", " << C_ILPT_RRdot(0, 1) << " ]\n"
                      << "[ " << C_ILPT_RRdot(1, 0) << ", " << C_ILPT_RRdot(1, 1) << " ]\n";

            C_ILPT_RRdot = projection->computeCompositeErrorApo(geom->getReferencePosition());
            std::cout << "C_ILPT_RRdot Composite APO:\n"
                      << "[ " << C_ILPT_RRdot(0, 0) << ", " << C_ILPT_RRdot(0, 1) << " ]\n"
                      << "[ " << C_ILPT_RRdot(1, 0) << ", " << C_ILPT_RRdot(1, 1) << " ]\n";

            math::linear::MatrixMxN<2, 2> c_il_sel = 0.0;
            c_il_sel(0, 0) = math::square(0.5); // 0.25
            c_il_sel(1, 1) = math::square(0.6); // 0.36
            double var_hae = math::square(1.5); // 2.25

            // Compute image-to-scene error covariance in ECEF (3x3)
            math::linear::MatrixMxN<3, 3> c_i2s = projection->computeImageToSceneError(groundPt, C_ILPT_RRdot, c_il_sel, var_hae);

            std::cout << "C_I2S ECEF Covariance:\n"
                      << "[ " << c_i2s(0, 0) << ", " << c_i2s(0, 1) << ", " << c_i2s(0, 2) << " ]\n"
                      << "[ " << c_i2s(1, 0) << ", " << c_i2s(1, 1) << ", " << c_i2s(1, 2) << " ]\n"
                      << "[ " << c_i2s(2, 0) << ", " << c_i2s(2, 1) << ", " << c_i2s(2, 2) << " ]\n";

            // 12.6 Scene-to-Image Error Statistics
            math::linear::MatrixMxN<3, 3> c_pt_sel = 0.0;
            c_pt_sel(0, 0) = math::square(0.5); // 0.25
            c_pt_sel(1, 1) = math::square(0.6); // 0.36
            c_pt_sel(2, 2) = math::square(0.7); // 0.49

            // Compute scene-to-image error covariance in image coordinates (2x2)
            math::linear::MatrixMxN<2, 2> c_s2i = projection->computeSceneToImageError(groundPt, C_ILPT_RRdot, c_pt_sel);

            std::cout << "C_S2I Image Coordinates Covariance:\n"
                      << "[ " << c_s2i(0, 0) << ", " << c_s2i(0, 1) << " ]\n"
                      << "[ " << c_s2i(1, 0) << ", " << c_s2i(1, 1) << " ]\n";

        }
        else
        {
            std::cerr << sixPathname << " is not a SICD \n";
            return 1;
        }



        return 0;
    }
    catch (const except::Exception& ex)
    {
        std::cerr << ex.toString() << std::endl;
        return 1;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << std::endl;
        return 1;
    }
    catch (...)
    {
        std::cerr << "Unknown exception\n";
        return 1;
    }
}
