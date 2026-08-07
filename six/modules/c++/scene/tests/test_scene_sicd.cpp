/* =========================================================================
 * This file is part of scene-c++
 * =========================================================================
 *
 * (C) Copyright 2026 The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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

void showInfo(scene::SceneGeometry& sg)
{
    std::cout << "==============================================" << std::endl;
    std::cout << "S    C    E    N    E         I    N    F    O" << std::endl;
    std::cout << "==============================================" << std::endl;
    std::cout << "Grazing Angle: " << sg.getETPGrazingAngle() << std::endl;
    std::cout << "Tilt Angle: " << sg.getETPTiltAngle() << std::endl;
    std::cout << "Squint Angle: " << sg.getSquintAngle() << std::endl;
    std::cout << "Azimuth Angle: " << sg.getAzimuthAngle() << std::endl;
    std::cout << "North Angle: " << sg.getNorthAngle() << std::endl;
    std::cout << "Slope Angle: " << sg.getETPSlopeAngle() << std::endl;
    scene::AngleMagnitude am = sg.getLayover();
    std::cout << "Layover Angle, Mag: " << am.angle << ", " << am.magnitude << std::endl;
    std::cout << "Doppler Cone Angle: " << sg.getDopplerConeAngle() << std::endl;
    am = sg.getShadow();
    std::cout << "Shadow Angle, Mag: " << am.angle << ", " << am.magnitude << std::endl;

    scene::SideOfTrack sideOfTrack = sg.getSideOfTrack();

    std::cout << "Side of Track: " << sideOfTrack << std::endl;

    std::cout << "ecfXs: " << sg.getSlantPlaneX() << std::endl;
    std::cout << "ecfYs: " << sg.getSlantPlaneY() << std::endl;
    std::cout << "ecfZs: " << sg.getSlantPlaneZ() << std::endl;
    //std::cout << "ecfYs: " << ecfYs << std::endl;
    //std::cout << "ecfZs: " << ecfZs << std::endl;

    scene::Vector3 ecfZg = sg.getGroundPlaneNormal();
    std::cout << "ecfZg: " << ecfZg << std::endl;

    std::cout << "----------------------------------------------" << std::endl;
}

int main(int argc, char** argv)
{
    try
    {
        if (argc != 2)
            die_printf("Usage %s <SICD/SIDD pathname>\n", argv[0]);

        const std::string sixPathname(argv[1]);

        // First, try to read in the file as a SICD, then try read as SIDD
        six::XMLControlRegistry* xmlRegistry = new six::XMLControlRegistry;
        xmlRegistry->addCreator<six::sicd::ComplexXMLControl>();
        xmlRegistry->addCreator<six::sidd::DerivedXMLControl>();

        six::NITFReadControl reader;
        reader.setLogger(logging::setupLogger(""));
        reader.setXMLControlRegistry(xmlRegistry);
        reader.load(sixPathname);

        // Check to see if it's a SICD
        auto container = reader.getContainer();
        std::unique_ptr<scene::ProjectionModel> projection;
        std::unique_ptr<scene::SceneGeometry> geom;
        types::RowCol<double> imagePt;
        if (container->getDataType() == six::DataType::COMPLEX)
        {
            const six::sicd::ComplexData* data =
                    reinterpret_cast<six::sicd::ComplexData*>(
                            container->getData(0));
            //data->scpcoa.
            geom.reset(six::sicd::Utilities::getSceneGeometry(data));
        }
        else if (container->getDataType() == six::DataType::DERIVED)
        {
            const six::sidd::DerivedData* data =
                    reinterpret_cast<six::sidd::DerivedData*>(
                            container->getData(0));
            geom = six::sidd::Utilities::getSceneGeometry(data);
        }
        else
        {
            std::cerr << sixPathname << " is not a SICD or SIDD\n";
            return 1;
        }

        showInfo(*geom);
    }
    catch (const except::Exception& ex)
    {
        std::cout << "Exception: " << ex.getMessage() << std::endl;

    }
}

