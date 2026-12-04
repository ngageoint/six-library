/* =========================================================================
 * This file is part of the CSM SICD Plugin
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
 *
 * The CSM SICD Plugin is free software; you can redistribute it and/or modify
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

#define SIX_CSM_LIBRARY

#include <six/ErrorStatistics.h>
#include <six/NITFReadControl.h>
#include <six/csm/SICDSensorModel.h>
#include <six/csm/SIDDPolySensorModel.h>
#include <six/csm/SIDDSensorModel.h>
#include <six/csm/SIXPlugin.h>
#include <str/Manip.h>

#include <memory>

#include "Error.h"

namespace six
{
namespace CSM
{
const char SIXPlugin::PLUGIN_NAME[] = "SIX";
const char SIXPlugin::MANUFACTURER[] = "CACI";
const char SIXPlugin::RELEASE_DATE[] = SIX_RELEASE_DATE;
const size_t SIXPlugin::SICD_MODEL_INDEX;
const size_t SIXPlugin::SIDD_MODEL_INDEX;
const size_t SIXPlugin::SIDD_POLY_MODEL_INDEX;

const SIXPlugin SIXPlugin::mPlugin;

SIXPlugin::SIXPlugin()
{
}

std::string SIXPlugin::getPluginName() const
{
    return PLUGIN_NAME;
}

std::string SIXPlugin::getManufacturer() const
{
    return MANUFACTURER;
}

std::string SIXPlugin::getReleaseDate() const
{
    return RELEASE_DATE;
}

csm::Version SIXPlugin::getCsmVersion() const
{
    return ::CURRENT_CSM_VERSION;
}

size_t SIXPlugin::getNumModels() const
{
    return 3;
}

std::string SIXPlugin::getModelName(size_t modelIndex) const
{
    switch (modelIndex)
    {
    case SICD_MODEL_INDEX:
        return SICDSensorModel::NAME;
    case SIDD_MODEL_INDEX:
        return SIDDSensorModel::NAME;
    case SIDD_POLY_MODEL_INDEX:
        return SIDDPolySensorModel::NAME;
    default:
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE, "Model index is " + std::to_string(modelIndex), "SIXPlugin::getModelName");
    }
}

std::string SIXPlugin::getModelFamily(size_t modelIndex) const
{
    switch (modelIndex)
    {
    case SICD_MODEL_INDEX:
        return SICDSensorModel::FAMILY;
    case SIDD_MODEL_INDEX:
        return SIDDSensorModel::FAMILY;
    case SIDD_POLY_MODEL_INDEX:
        return SIDDPolySensorModel::FAMILY;
    default:
        throw csm::Error(csm::Error::INDEX_OUT_OF_RANGE, "Model index is " + std::to_string(modelIndex), "SIXPlugin::getModelFamily");
    }
}

csm::Version SIXPlugin::getModelVersion(const std::string& modelName) const
{
    csm::Version version(SIX_VERSION_MAJOR, SIX_VERSION_MINOR, SIX_VERSION_PATCH);
    if (modelName == SICDSensorModel::NAME)
    {
        return version;
    }
    else if (modelName == SIDDSensorModel::NAME)
    {
        return version;
    }
    else if (modelName == SIDDPolySensorModel::NAME)
    {
        return version;
    }
    else
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_SUPPORTED,
                           "Model name is " + modelName,
                           "SIXPlugin::getModelVersion");
    }
}

bool SIXPlugin::canModelBeConstructedFromState(const std::string& modelName,
                                               const std::string& modelState,
                                               csm::WarningList* ) const
{
    // Assuming that if the model state starts with the model name, we're good
    // The only way to tell for sure would be to really construct a model which
    // would defeat the purpose of this method (since it's going to be called
    // each time prior to really constructing a model, so we'd end up doubling
    // the time it takes).
    return ((modelName == SICDSensorModel::NAME ||
             modelName == SIDDSensorModel::NAME ||
             modelName == SIDDPolySensorModel::NAME) &&
            str::startsWith(modelState, modelName + " "));
}

bool SIXPlugin::canModelBeConstructedFromISD(const csm::Isd& imageSupportData,
                                              const std::string& modelName,
                                              csm::WarningList* ) const
{
    // Determine the data type that corresponds to this model
    six::DataType modelDataType;
    if (modelName == SICDSensorModel::NAME)
    {
        modelDataType = six::DataType::COMPLEX;
    }
    else if (modelName == SIDDSensorModel::NAME)
    {
        modelDataType = six::DataType::DERIVED;
    }
    else if (modelName == SIDDPolySensorModel::NAME)
    {
        modelDataType = six::DataType::DERIVED;
    }
    else
    {
        return false;
    }

    // Same as above - don't want to do a totally robust check here or we'll
    // double the sensor model construction time.
    const std::string& format(imageSupportData.format());
    if (format == "NITF2.1")
    {
        // NOTE: Used dynamic_cast here previously but using it with IAI's
        //       version of vts, it threw an exception.  Did older versions of
        //       vts not use the /GR flag (they've since reported it worked
        //       fine when our plugin used dynamic_cast)?
        const csm::Nitf21Isd& nitfIsd =
                (const csm::Nitf21Isd&)imageSupportData;

        if (modelDataType == six::DataType::COMPLEX &&
            SICDSensorModel::containsComplexDES(nitfIsd))
        {
            return true;
        }
        if (modelName == SIDDSensorModel::NAME &&
            SIDDSensorModel::containsDerivedDES(nitfIsd, true))
        {
            return true;
        }
        if (modelName == SIDDPolySensorModel::NAME &&
            SIDDPolySensorModel::containsDerivedDES(nitfIsd, false))
        {
            return true;
        }
        return false;
    }
    else if (format == "FILENAME")
    {
        const auto extension = std::filesystem::path(imageSupportData.filename()).extension().string();
        if (str::eq(extension, ".xml"))
        {
            io::FileInputStream xmlStream(imageSupportData.filename());
            char buf[1024];
            sys::SSize_T count = xmlStream.read(buf, 1023);
            if (count == -1)
            {
                return false;
            }
            buf[count] = 0;

            // This may not be the most robust check but this is not an advertised capability
            if (modelDataType == six::DataType::COMPLEX && str::contains(buf, "<SICD"))
            {
                return true;
            }
            if (modelName == SIDDSensorModel::NAME && str::contains(buf, "<SIDD"))
            {
                return true;
            }
            if (modelName == SIDDPolySensorModel::NAME && str::contains(buf, "<SIDD"))
            {
                return true;
            }
            return false;
        }

        six::NITFReadControl readControl;
        try
        {
            const six::DataType fileDataType =
                    readControl.getDataType(imageSupportData.filename());

            return (fileDataType == modelDataType);
        }
        catch (const except::Exception& )
        {
            return false;
        }
    }
    else
    {
        return false;
    }
}

SIX_CSM_EXPORT_API csm::Model* SIXPlugin::constructModelFromState(
   const std::string& modelState,
   csm::WarningList* warnings) const
{
    const std::string sensorModelName =
            getModelNameFromModelState(modelState, warnings);

    // Based on the name, construct the appropriate sensor model
    try
    {
        if (sensorModelName == SICDSensorModel::NAME)
        {
            return new SICDSensorModel(modelState, getDataDirectory());
        }
        else if (sensorModelName == SIDDSensorModel::NAME)
        {
            return new SIDDSensorModel(modelState, getDataDirectory());
        }
        else if (sensorModelName == SIDDPolySensorModel::NAME)
        {
            return new SIDDPolySensorModel(modelState, getDataDirectory());
        }
    }
    catch (const except::Exception& ex)
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                           ex.toString(),
                           "SIXPlugin::constructModelFromState");
    }

    // Must be an invalid sensor model name
    throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                       "Invalid sensor model state: " + sensorModelName,
                       "SIXPlugin::constructModelFromState");
}

SIX_CSM_EXPORT_API csm::Model* SIXPlugin::constructModelFromISD(
       const csm::Isd& imageSupportData,
       const std::string& modelName,
       csm::WarningList* ) const
{
    if (modelName == SICDSensorModel::NAME)
    {
        return new SICDSensorModel(imageSupportData, getDataDirectory());
    }
    else if (modelName == SIDDSensorModel::NAME)
    {
        return new SIDDSensorModel(imageSupportData, getDataDirectory());
    }
    else if (modelName == SIDDPolySensorModel::NAME)
    {
        return new SIDDPolySensorModel(imageSupportData, getDataDirectory());
    }
    else
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                           "Invalid model name " + modelName,
                           "SIXPlugin::constructModelFromISD");
    }
}

std::string SIXPlugin::getModelNameFromModelState(
        const std::string& modelState,
        csm::WarningList* ) const
{
    if (str::startsWith(modelState, SICDSensorModel::NAME))
    {
        return SICDSensorModel::NAME;
    }
    else if (str::startsWith(modelState, SIDDSensorModel::NAME))
    {
        return SIDDSensorModel::NAME;
    }
    else if (str::startsWith(modelState, SIDDPolySensorModel::NAME))
    {
        return SIDDPolySensorModel::NAME;
    }
    else
    {
        throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                           "Could not get sensor model name",
                           "SIXPlugin::getModelNameFromModelState");
    }
}

bool SIXPlugin::canISDBeConvertedToModelState(const csm::Isd& imageSupportData,
                                               const std::string& modelName,
                                               csm::WarningList* warnings) const
{
    return canModelBeConstructedFromISD(imageSupportData, modelName, warnings);
}

std::string SIXPlugin::convertISDToModelState(
       const csm::Isd& imageSupportData,
       const std::string& modelName,
       csm::WarningList* warnings) const
{
    std::unique_ptr<const csm::Model>
            model(constructModelFromISD(imageSupportData, modelName, warnings));
    return model->getModelState();
}
}
}
