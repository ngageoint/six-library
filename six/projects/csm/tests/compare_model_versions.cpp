/* =========================================================================
 * This file is part of the CSM SIX Plugin
 * =========================================================================
 *
 * (C) Copyright 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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
#include <except/Exception.h>
#include <scene/ECEFToLLATransform.h>
#include <six/Utilities.h>
#include <six/sidd/DerivedXMLControl.h>
#include <six/sicd/ComplexXMLControl.h>
#include <six/sidd/Utilities.h>
#include <sys/DLL.h>

#include <iostream>
#include <nitf/coda-oss.hpp>
#include <sstream>
#include <std/filesystem>

// CSM includes
#include <NitfIsd.h>
#include <Plugin.h>
#include <RasterGM.h>

#include "utilities.h"

namespace fs = std::filesystem;

namespace
{

void ensureDirectory(fs::path dirname)
{
    if (!fs::exists(dirname))
    {
        fs::create_directory(dirname);
    }
}

void displayWarnings(const std::string& function,
                     csm::WarningList& warnings)
{
    if (warnings.size())
    {
        std::cerr << function << " returned warnings:" << std::endl;
        for (auto it = warnings.begin(); it != warnings.end(); it++)
        {
            std::cerr << "    id=" << it->getWarning() << " in function "
                        << it->getFunction() << ": " << it->getMessage()
                        << std::endl;
        }
        warnings.clear();
    }
}

void testCase(csm::RasterGM& model, std::ofstream& ofile, const csm::ImageCoordCovar& imagePt, const double& height, const double& heightVariance)
{
    const size_t w = 16;
    using std::setw;

    csm::WarningList warnings;
    csm::EcefCoordCovar groundPt = model.imageToGround(imagePt, height, heightVariance, 1e-3, nullptr, &warnings);

    ofile << "Projection input:  "
          << setw(w) << imagePt.line << " " << setw(w) << imagePt.samp << " "
          << setw(w) << height << " " << setw(w) << heightVariance
          << std::endl;

    ofile << "Projection output: "
          << setw(w) << groundPt.x << " " << setw(w) << groundPt.y << " " << setw(w) << groundPt.z << " "
          << setw(w) << groundPt.covariance[0] << " " << setw(w) << groundPt.covariance[1] << " " << setw(w) << groundPt.covariance[2] << " "
          << setw(w) << groundPt.covariance[4] << " " << setw(w) << groundPt.covariance[5] << " "
          << setw(w) << groundPt.covariance[8]
          << std::endl;

    ofile << std::endl;
}

void exerciseModel(csm::RasterGM& model, const fs::path& outputFilename)
{
    std::ofstream ofile(outputFilename);
    ofile << std::fixed << std::setprecision(6);

    testCase(model, ofile, csm::ImageCoordCovar(  0.,   0.,   0.,   0.,   0.),   0.,   0.);
    testCase(model, ofile, csm::ImageCoordCovar(  0.,   0.,   0.,   0.,   0.), 100.,   0.);
    testCase(model, ofile, csm::ImageCoordCovar(  0.,   0.,   0.,   0.,   0.), 100.,   2.);
    testCase(model, ofile, csm::ImageCoordCovar(  0.,   0.,  10.,   6.,  13.),   0.,   0.);
    testCase(model, ofile, csm::ImageCoordCovar(  0.,   0.,  10.,   6.,  13.), -85.,  10.);

    testCase(model, ofile, csm::ImageCoordCovar(980., 560.,   0.,   0.,   0.),   0.,   0.);
    testCase(model, ofile, csm::ImageCoordCovar(980., 560.,  10.,   6.,  13.), -85.,  10.);
}

}

int main(int argc, char** argv)
{
    try
    {
        // Parse the command line
        if (argc != 6)
        {
            std::cerr << "Usage: " << fs::path(argv[0]).filename().string()
                      << " <plugin version override> <plugin filename> <plugin data directory> <test storage directory> <measurable file path>\n\n";
            return 1;
        }
        sys::OS os;

        csm::Version versionOverride(argv[1]);
        const std::string dllPathname(argv[2]);
        const std::string confDir(argv[3]);
        const fs::path storageDir(argv[4]);
        const std::string imagePathname(argv[5]);

        sys::DLL dll(dllPathname);
        csm::Plugin::setDataDirectory(confDir);

        // Make sure we found it
        csm::PluginList pluginList = csm::Plugin::getList();

        if (pluginList.size() != 1)
        {
            throw except::Exception(Ctxt("Expected 1 plugin but found " +
                                         str::toString(pluginList.size())));
        }

        const csm::Plugin& plugin = **pluginList.begin();

        if (plugin.getPluginName() != "SIX")
        {
            throw except::Exception(Ctxt("Unexpected plugin name '" +
                                         plugin.getPluginName() + "'"));
        }

        // Read in the SIDD XML
        six::XMLControlRegistry xmlRegistry;
        six::NITFReadControl reader;

        xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();
        xmlRegistry.addCreator<six::sicd::ComplexXMLControl>();

        reader.setXMLControlRegistry(&xmlRegistry);
        reader.load(imagePathname, std::vector<std::string>(1, confDir));
        auto container(reader.getContainer());

        std::unique_ptr<csm::Nitf21Isd> nitfIsd =
                constructIsd(imagePathname, reader, xmlRegistry);

        std::unique_ptr<csm::RasterGM> model;

        csm::WarningList warnings;

        // Construct the model
        std::cout << std::endl
                  << "Constructing model for " << imagePathname << std::endl;
        for (size_t modelIdx = 0; modelIdx < plugin.getNumModels(); modelIdx++)
        {
            std::string modelName = plugin.getModelName(modelIdx);
            std::cout << "Model: " << modelName;
            if (plugin.canModelBeConstructedFromISD(*nitfIsd,
                                                    modelName,
                                                    &warnings))
            {
                std::cout << " possibly constructible: ";
                displayWarnings("canModelBeConstructedFromISD()", warnings);
                try
                {
                    model.reset(reinterpret_cast<csm::RasterGM*>(
                            plugin.constructModelFromISD(*nitfIsd,
                                                          modelName,
                                                          &warnings)));
                    std::cout << "success" << std::endl;
                }
                catch (const csm::Error& ex)
                {
                    std::cout << "failed" << std::endl;
                    std::cout << ex.what() << std::endl;
                }
                displayWarnings("constructModelFromISD()", warnings);
            }
            else
            {
                std::cout << " not constructible" << std::endl;
                displayWarnings("canModelBeConstructedFromISD()", warnings);
            }
        }

        if (!model)
        {
            throw except::Exception("Unable to construct a model");
        }

        ensureDirectory(storageDir);
        ensureDirectory(storageDir / model->getModelName());
        ensureDirectory(storageDir / model->getModelName() / versionOverride.version());

        auto filename = fs::path(imagePathname).filename();
        fs::path outputRoot = storageDir /
                              model->getModelName() /
                              versionOverride.version() /
                              filename;
        ensureDirectory(outputRoot);

        std::ofstream ofile(outputRoot / "original.state");
        ofile << model->getModelState();
        ofile.close();

        exerciseModel(*model, outputRoot / "original.proj");

        // Look for previous versions that we should be able to load
        auto candidates = sys::Path::list((storageDir / model->getModelName()).string());
        for (auto& candidate : candidates)
        {
            if (candidate == "." || candidate == "..")
                continue;

            csm::Version candVer(candidate);
            if (versionOverride < candVer)
            {
                std::cout << "Found version " << candVer.version() <<
                             " which is newer than version under test " <<
                             versionOverride << std::endl;
                continue;
            }

            if (versionOverride == candVer)
                continue;

            auto prevOutputRoot = storageDir / model->getModelName() / fs::path(candidate) / filename;
            if (fs::exists(prevOutputRoot))
            {
                std::cout << "Testing against state files from version " <<
                             candVer.version() << std::endl;

                std::ifstream ifile(prevOutputRoot / "original.state");
                constexpr size_t maxLength = 1024 * 1024;
                std::string state(maxLength, '\0');
                ifile.read(&state[0], maxLength - 1);
                ifile.close();

                std::unique_ptr<csm::RasterGM> oldModel;
                try
                {
                    oldModel.reset(reinterpret_cast<csm::RasterGM*>(plugin.constructModelFromState(state, &warnings)));
                    displayWarnings("constructModelFromState", warnings);
                }
                catch (const csm::Error& e)
                {
                    std::ofstream ofile(outputRoot / ("original_from_" + candVer.version() + "_state.proj"));
                    ofile << "Construction failed with error:" << std::endl << e.getMessage() << std::endl;
                    ofile.close();
                    continue;
                }

                exerciseModel(*oldModel, outputRoot / ("original_from_" + candVer.version() + "_state.proj"));
            }
        }

        for (size_t ii = 0; ii < model->getNumParameters(); ii++)
        {
            double cov = model->getParameterCovariance(ii, ii);
            model->setParameterValue(ii, 0.1 * cov);
            model->setParameterCovariance(ii, ii, 1.5 * cov);
        }
        ofile = std::ofstream(outputRoot / "modified.state");
        ofile << model->getModelState();
        ofile.close();
        exerciseModel(*model, outputRoot / "modified.proj");

        for (auto& candidate : candidates)
        {
            if (candidate == "." || candidate == "..")
                continue;

            csm::Version candVer(candidate);
            if (versionOverride < candVer)
            {
                std::cout << "Found version " << candVer.version() <<
                             " which is newer than version under test " <<
                             versionOverride << std::endl;
                continue;
            }

            if (versionOverride == candVer)
                continue;

            auto prevOutputRoot = storageDir / model->getModelName() / fs::path(candidate) / filename;
            if (fs::exists(prevOutputRoot))
            {
                std::cout << "Testing against state files from version " <<
                             candVer.version() << std::endl;

                std::ifstream ifile(prevOutputRoot / "modified.state");
                constexpr size_t maxLength = 1024 * 1024;
                std::string state(maxLength, '\0');
                ifile.read(&state[0], maxLength - 1);
                ifile.close();

                std::unique_ptr<csm::RasterGM> oldModel;
                try
                {
                    oldModel.reset(reinterpret_cast<csm::RasterGM*>(plugin.constructModelFromState(state, &warnings)));
                    displayWarnings("constructModelFromState", warnings);
                }
                catch (const csm::Error& e)
                {
                    std::ofstream ofile(outputRoot / ("modified_from_" + candVer.version() + "_state.proj"));
                    ofile << "Construction failed with error:" << std::endl << e.getMessage() << std::endl;
                    ofile.close();
                    continue;
                }

                exerciseModel(*oldModel, outputRoot / ("modified_from_" + candVer.version() + "_state.proj"));
            }
        }
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << std::endl;
    }
    catch (const except::Exception& ex)
    {
        std::cerr << ex.toString() << std::endl;
    }
    catch (...)
    {
        std::cerr << "Unknown exception\n";
    }

    return 1;
}
