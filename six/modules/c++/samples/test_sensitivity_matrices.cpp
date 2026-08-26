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
                      << " <SICD/SIDD pathname> <row pixel> <col pixel>"
                         " [height (m)]\n\n";
            return 1;
        }
        const std::string sixPathname(argv[1]);
        const types::RowCol<double> pixelLoc(str::toType<double>(argv[2]),
                                             str::toType<double>(argv[3]));
//        const bool haveHeight(argc == 5);
//        const double height(haveHeight ? str::toType<double>(argv[4]) : 0.0);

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
        scene::Vector3 groundPlaneNormal;
        types::RowCol<double> imagePt;
        if (container->getDataType() == six::DataType::COMPLEX)
        {
            const six::sicd::ComplexData* data =
                    reinterpret_cast<six::sicd::ComplexData*>(
                            container->getData(0));
            geom.reset(six::sicd::Utilities::getSceneGeometry(data));
            projection.reset(six::sicd::Utilities::getProjectionModel(
                    data, geom.get()));
            imagePt = data->pixelToImagePoint(pixelLoc);
            groundPlaneNormal = six::sicd::Utilities::getGroundPlaneNormal(*data);
        }
        else if (container->getDataType() == six::DataType::DERIVED)
        {
            const six::sidd::DerivedData* data =
                    reinterpret_cast<six::sidd::DerivedData*>(
                            container->getData(0));
            geom = six::sidd::Utilities::getSceneGeometry(data);
            projection = six::sidd::Utilities::getProjectionModel(data);
            imagePt = data->pixelToImagePoint(pixelLoc);
            groundPlaneNormal = geom->getReferencePosition().unit();
        }
        else
        {
            std::cerr << sixPathname << " is not a SICD or SIDD\n";
            return 1;
        }

        std::cout << "Converted imagePt : " << imagePt.row << ", "
            << imagePt.col << std::endl;

        scene::Vector3 pt0(std::vector<double>{6378137.0, 0.0, 0.0});
        scene::Vector3 u_gpn0(std::vector<double>{1.0, 0.0, 0.0});

        const scene::ImageLocationSensitivityMatrices sensmat =
                projection->computeImageLocationSensitivityMatrices(pt0,
                                                                    u_gpn0);

        std::cout << "m_IL_PT: " << sensmat.m_IL_PT << std::endl;
        std::cout << "m_SPXY_IL: " << sensmat.m_SPXY_IL << std::endl;
        std::cout << "m_IL_SPXY: " << sensmat.m_IL_SPXY << std::endl;
        std::cout << "m_GPXY_IL: " << sensmat.m_GPXY_IL << std::endl;
        std::cout << "m_RRdot_IL: " << sensmat.m_RRdot_IL << std::endl;
        std::cout << "m_IL_RRdot_IL: " << sensmat.m_IL_RRdot << std::endl;

            std::cout << "----- PVTSensitivityMatrices ------\n" << std::endl;

        auto* bistatic_proj = dynamic_cast<scene::bistatic::ProjectionModel*>(projection.get());
        if (bistatic_proj) {
            const scene::bistatic::PVTSensitivityMatrices pvtsensmat = bistatic_proj->computePVTSensitivityMatrices(pt0);
            std::cout << "m_RRdot_delta_Xmt:\n" << pvtsensmat.m_RRdot_delta_Xmt << std::endl;
            std::cout << "m_RRdot_delta_VXmt:\n" << pvtsensmat.m_RRdot_delta_VXmt << std::endl;
            std::cout << "m_RRdot_XTF:\n" << pvtsensmat.m_RRdot_XTF << std::endl;
            std::cout << "m_RRdot_delta_Rcv:\n" << pvtsensmat.m_RRdot_delta_Rcv << std::endl;
            std::cout << "m_RRdot_delta_VRcv:\n" << pvtsensmat.m_RRdot_delta_VRcv << std::endl;
            std::cout << "m_RRdot_RTF:\n" << pvtsensmat.m_RRdot_RTF << std::endl;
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
