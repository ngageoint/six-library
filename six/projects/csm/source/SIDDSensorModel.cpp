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
#include <six/csm/SIDDSensorModel.h>

#include <assert.h>

#include "Error.h"
#include <sys/OS.h>
#include <sys/Path.h>
#include <io/StringStream.h>
#include <logging/NullLogger.h>
#include <six/XMLControlFactory.h>
#include <six/NITFReadControl.h>
#include <six/sidd/DerivedXMLControl.h>
#include <six/sidd/Utilities.h>
#include <six/XmlLite.h>
#include <six/ErrorStatistics.h>

namespace six
{
namespace CSM
{
// The VERSION field should be kept in sync with that in SICDSensorModel.  The
// SICD version is used to determine the filename for cmake builds.
const csm::Version SIDDSensorModel::VERSION(1, 2, 0);
const char SIDDSensorModel::NAME[] = "SIDD_SENSOR_MODEL";

SIDDSensorModel::SIDDSensorModel()
{
    // protected version for use by SIDDPolySensorModel
}

SIDDSensorModel::SIDDSensorModel(const csm::Isd& isd,
                                 const std::string& dataDir)
{
    setSchemaDir(dataDir);
    initializeFromISD(isd);
}

void SIDDSensorModel::initializeFromISD(const csm::Isd& isd)
{
    // Support multi-segment SIDDs
    // In this case, the ISD should tell us which image it wants to use if it's
    // not the first one
    const std::string imageIndexStr(isd.param(IMAGE_INDEX_PARAM));
    size_t imageIndex;
    if (imageIndexStr.empty())
    {
        imageIndex = 0;
    }
    else if (!str::isNumeric(imageIndexStr))
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                "Unexpected " + std::string(IMAGE_INDEX_PARAM) +
                        " parameter: " + imageIndexStr,
                "SIDDSensorModel::SIDDSensorModel");
    }
    else
    {
        imageIndex = str::toType<size_t>(imageIndexStr);
    }

    // Based on the ISD format, initialize as appropriate
    const std::string& format(isd.format());
    if (format == "NITF2.1")
    {
        // NOTE: Used dynamic_cast here previously but using it with IAI's
        //       version of vts, it threw an exception.  Did older versions of
        //       vts not use the /GR flag (they've since reported it worked
        //       fine when our plugin used dynamic_cast)?
        initializeFromNitfISD((const csm::Nitf21Isd&)isd, imageIndex);
    }
    else if (format == "FILENAME")
    {
        // Note: this case has not been tested
        initializeFromFile(isd.filename(), imageIndex);
    }
    else
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                           "Unsupported ISD format " + format,
                           "SIDDSensorModel::constructModelFromISD");
    }
}

SIDDSensorModel::SIDDSensorModel(const std::string& sensorModelState,
                                 const std::string& dataDir)
{
    setSchemaDir(dataDir);
    replaceModelStateImpl(sensorModelState);
}

void SIDDSensorModel::initializeFromFile(const std::string& pathname,
                                         size_t imageIndex)
{
    try
    {
        // Create an XML registry to avoid adding XMLControlCreators to the
        // XMLControlFactory singleton - this way has more fine-grained control
        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();

        const auto extension = std::filesystem::path(pathname).extension().string();
        if (str::eq(extension, ".xml"))
        {
            logging::NullLogger log;
            mData = six::sidd::Utilities::parseDataFromFile(pathname, mSchemaDirs, log);
        }
        else
        {
            // create a reader and load the file
            six::NITFReadControl reader;
            reader.setXMLControlRegistry(&xmlRegistry);
            reader.load(pathname, mSchemaDirs);

            // SIDD files can store one or multiple products, each of which is
            // stored as one or more segments.  Multiple segments are created for a
            // product when a NITF field limit would otherwise be exceeded.  The
            // IID1 field of the NITF image segment subheader is used to identify
            // which XML DES is associated with which image segment.

            // imageIndex is the 0-based index of the NITF image segment to create a
            // model for.  We locate the correct image subheader, read its IID1
            // field, and decode it.  The IID1 field should be in the format
            // SIDDxxxyyy, where xxx is a 1-based counter of unique products, and
            // yyy is a 1-based counter of segments within a product.

            // The SIDD file only stores one copy of the XML DES for each product,
            // regardless of how many segments it may be broken into.  The SIDD XML
            // DES segments are stored in order, and are stored before any other
            // type of DES.  So the xxx component of the IID1 field gives the
            // 1-based index of the XML DES associated with the NITF image segment.

            const auto container = reader.getContainer();
            if (container->getDataType() != six::DataType::DERIVED)
            {
                throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                                "Not a SIDD.  Did not find a SIDD DES.",
                                "SIDDSensorModel::initializeFromFile");
            }

            const nitf::List images = reader.getRecord().getImages();
            size_t index = 0;
            std::string iid1;
            bool found = false;
            for (nitf::ImageSegment segment : images)
            {
                if (index == imageIndex)
                {
                    iid1 = segment.getSubheader().imageId();
                    found = true;
                    break;
                }
                index++;
            }
            if (!found)
            {
                throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                                "Requested IMAGE_INDEX " +
                                        std::to_string(imageIndex) +
                                        " but only have " + std::to_string(index) +
                                        " image subheaders",
                                "SIDDSensorModel::initializeFromFile");
            }
            size_t desIndex = extractDesIndexFromIID1(iid1);

            size_t numSIDD = 0;
            for (size_t idx = 0; idx < container->size(); idx++)
            {
                // The SIDD DESs appear first so stop counting if we encounter a
                // non-SIDD DES
                if (container->getData(desIndex)->getDataType() !=
                    six::DataType::DERIVED)
                {
                    break;
                }
                numSIDD++;
            }
            if (numSIDD < desIndex + 1)
            {
                throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                                "Found " + std::to_string(numSIDD) +
                                        " SIDD DES segments but need DES index " +
                                        std::to_string(desIndex),
                                "SIDDSensorModel::initializeFromFile");
            }

            six::Data* const data = container->getData(desIndex);

            // Cast it and grab a copy
            mData.reset(reinterpret_cast<six::sidd::DerivedData*>(data->clone()));
        }

        // get xml as string for sensor model state
        mXmlString = six::toXMLString_(mData.get(), &xmlRegistry);

        SIXSensorModelState empty;
        reinitialize(empty);
    }
    catch (const except::Throwable& ex)
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                           ex.getMessage(),
                           "SIDDSensorModel::initializeFromFile");
    }
}

void SIDDSensorModel::initializeFromNitfISD(const csm::Nitf21Isd& isd,
                                            size_t imageIndex)
{
    try
    {
        // See the discussion in initializeFromFile() of how imageIndex, image
        // segments, IID1, and desIndex work.
        const xml::lite::Document* siddXML = nullptr;
        six::MinidomParser domParser;

        const std::vector<csm::Image>& imageList(isd.images());
        if (imageIndex >= imageList.size())
        {
            throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                             "Requested IMAGE_INDEX " +
                                     std::to_string(imageIndex) +
                                     " but only have " +
                                     std::to_string(imageList.size()) +
                                     " image subheaders",
                             "SIDDSensorModel::initializeFromNitfISD");
        }
        const std::string& subheaderText = imageList.at(imageIndex).subHeader();
        if (subheaderText.size() < 12)
        {
            throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                             "Image subheader text is too short",
                             "SIDDSensorModel::initializeFromNitfISD");
        }
        std::string iid1 =
                str::trim(imageList.at(imageIndex).subHeader().substr(2, 10));
        size_t desIndex = extractDesIndexFromIID1(iid1);

        size_t numSIDD = 0;
        const std::vector<csm::Des>& desList(isd.fileDess());
        for (const auto& desListItem : desList)
        {
            DataType dataType = getDataType(desListItem);
            if (dataType != DataType::DERIVED)
            {
                continue;
            }

            const std::string& desData(desListItem.data());

            if (!desData.empty())
            {
                try
                {
                    io::StringStream stream;
                    stream.write(desData);

                    domParser.clear();
                    domParser.parse(stream);

                    if (getDocument(domParser).getRootElement()->getLocalName() == "SIDD")
                    {
                        if (numSIDD == desIndex)
                        {
                            siddXML = &domParser.getDocument();
                            break;
                        }
                        ++numSIDD;
                    }
                }
                catch (const except::Throwable&)
                {
                    // Couldn't parse DES as xml -- it's not a sidd so skip it
                }
            }
        }

        if (siddXML == nullptr)
        {
            throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                             "Found " + std::to_string(numSIDD) +
                                     " SIDD DES segments but need DES index " +
                                     std::to_string(desIndex),
                             "SIDDSensorModel::initializeFromNitfISD");
        }

        // get xml as string for sensor model state
        io::StringStream stringStream;
        siddXML->getRootElement()->print(stringStream);
        mXmlString = stringStream.stream().str();

        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();

        logging::NullLogger logger;
        std::unique_ptr<six::XMLControl> control(
                xmlRegistry.newXMLControl(six::DataType::DERIVED, &logger));

        mData.reset(reinterpret_cast<six::sidd::DerivedData*>(control->fromXML(
                siddXML, mSchemaDirs)));

        SIXSensorModelState empty;
        reinitialize(empty);
    }
    catch (const except::Throwable& ex)
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                         ex.getMessage(),
                         "SIDDSensorModel::initializeFromNitfISD");
    }
}

size_t SIDDSensorModel::extractDesIndexFromIID1(const std::string& iid1)
{
    if (!str::startsWith(iid1, "SIDD") || iid1.size() != 10 ||
        !str::isNumeric(iid1.substr(4, 3)))
    {
        throw csm::Error(
                csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                "Image segment header IID1 field is incorrectly formatted",
                "SIDDSensorModel::extractDesIndexFromIID1");
    }
    size_t oneBasedIndex = str::toType<size_t>(iid1.substr(4, 3));
    if (oneBasedIndex == 0)
    {
        throw csm::Error(csm::Error::SENSOR_MODEL_NOT_CONSTRUCTIBLE,
                         "Image segment header IID1 field must indicate a DES "
                         "index greater than 0",
                         "SIDDSensorModel::extractDesIndexFromIID1");
    }

    size_t desIndex = oneBasedIndex - 1;
    return desIndex;
}

bool SIDDSensorModel::containsDerivedDES(const csm::Nitf21Isd& isd,
                                         bool rigorousProjectionModel)
{
    six::MinidomParser domParser;

    const std::vector< csm::Des>& desList(isd.fileDess());
    for (const auto& desListItem : desList)
    {
        const std::string& desData(desListItem.data());

        if (!desData.empty())
        {
            try
            {
                io::StringStream stream;
                stream.write(desData);

                domParser.clear();
                domParser.parse(stream);

                auto* root = getDocument(domParser).getRootElement();
                if (root->getLocalName() == "SIDD")
                {
                    std::vector<xml::lite::Element*> children;
                    root->getElementsByTagName("PolynomialProjection",
                                               children,
                                               true);
                    if (children.size())
                    {
                        return !rigorousProjectionModel;
                    }
                    return rigorousProjectionModel;
                }
            }
            catch (const except::Throwable&)
            {
                // Couldn't parse DES as xml -- it's not a sidd so skip it
            }
        }
    }

    return false;
}

csm::Version SIDDSensorModel::getVersion() const
{
    return VERSION;
}

std::string SIDDSensorModel::getModelName() const
{
    return NAME;
}

std::string SIDDSensorModel::getPedigree() const
{
    return (mData->getSource() + "_" + getModelName() + "_SAR");
}

std::string SIDDSensorModel::getImageIdentifier() const
{
    return mData->getName();
}

void SIDDSensorModel::setImageIdentifier(const std::string& imageId,
                                         csm::WarningList* )

{
    mData->setName(imageId);
}

std::string SIDDSensorModel::getSensorIdentifier() const
{
    return mData->getSource();
}

std::string SIDDSensorModel::getPlatformIdentifier() const
{
    return mData->getSource();
}

std::string SIDDSensorModel::getCollectionIdentifier() const
{
    // TODO: If there's more than one collection, what should we use?
    return mData->exploitationFeatures->collections[0]->identifier;
}

std::string SIDDSensorModel::getSensorMode() const
{
    // TODO: If there's more than one collection, what should we use?
    switch (mData->exploitationFeatures->collections[0]->information.radarMode)
    {
    case six::RadarModeType::SPOTLIGHT:
        return CSM_SENSOR_MODE_SPOT;
    case six::RadarModeType::STRIPMAP:
    case six::RadarModeType::DYNAMIC_STRIPMAP:
        return CSM_SENSOR_MODE_STRIP;
    default:
        return CSM_SENSOR_MODE_FRAME;
    }
}

six::DateTime SIDDSensorModel::getReferenceDateAndTimeImpl() const
{
    // TODO: If there's more than one collection, what should we use?
    return mData->exploitationFeatures->collections[0]->information.
            collectionDateTime;
}

types::RowCol<double>
SIDDSensorModel::fromPixel(const csm::ImageCoord& pos) const
{
    const types::RowCol<double> fullScenePos(pos.line, pos.samp);

    const six::sidd::MeasurableProjection* projection(getProjection());
    const types::RowCol<double> ctrPt = projection->referencePoint.rowCol;

    return types::RowCol<double>(
            (fullScenePos.row - ctrPt.row) * projection->sampleSpacing.row,
            (fullScenePos.col - ctrPt.col) * projection->sampleSpacing.col);
}

types::RowCol<double>
SIDDSensorModel::toPixel(const types::RowCol<double>& pos) const
{
    const six::sidd::MeasurableProjection* const projection(getProjection());
    const types::RowCol<double> ctrPt = projection->referencePoint.rowCol;

    const types::RowCol<double> fullScenePos =
            pos / projection->sampleSpacing + ctrPt;

    return fullScenePos;
}

csm::ImageVector SIDDSensorModel::getImageSize() const
{
    return csm::ImageVector(mData->getNumRows(), mData->getNumCols());
}

/*
 * CSM works with full image coordinates.  So when working with
 * a chipped image, the start would be the offset from the full
 * top-left to the chip.
 *
 * See discussion https://github.com/ngageoint/six-library/issues/279
 */
csm::ImageCoord SIDDSensorModel::getImageStart() const
{
    types::RowCol<double> imageStart(0, 0);
    if (mData->downstreamReprocessing.get() &&
        mData->downstreamReprocessing->geometricChip.get())
    {
        imageStart = mData->downstreamReprocessing->geometricChip->
                getChipCoordinateFromFullImage(imageStart);
    }
    return csm::ImageCoord(imageStart.row, imageStart.col);
}

void SIDDSensorModel::replaceModelStateImpl(const std::string& sensorModelState)
{
    const size_t idx = sensorModelState.find(' ');
    if (idx == std::string::npos)
    {
        throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                           "Invalid sensor model state",
                           "SIDDSensorModel::replaceModelStateImpl");
    }

    const std::string sensorModelName = sensorModelState.substr(0, idx);
    if (sensorModelName != getModelName())
    {
        throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                           "Invalid sensor model state",
                           "SIDDSensorModel::replaceModelStateImpl");
    }

    const std::string stateString = sensorModelState.substr(idx + 1);

    SIXSensorModelState modelState(stateString, mXmlString);

    try
    {
        io::StringStream stream;
        stream.write(mXmlString);

        six::MinidomParser domParser;
        domParser.parse(stream);

        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();

        logging::NullLogger logger;
        std::unique_ptr<six::XMLControl> control(xmlRegistry.newXMLControl(
                six::DataType::DERIVED, &logger));

        // get xml as string for sensor model state

        mData.reset(reinterpret_cast<six::sidd::DerivedData*>(control->fromXML(
                &domParser.getDocument(), mSchemaDirs)));
        reinitialize(modelState);
    }
    catch (const except::Throwable& ex)
    {
        throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                           ex.getMessage(),
                           "SIDDSensorModel::replaceModelStateImpl");
    }
}

const six::sidd::MeasurableProjection* SIDDSensorModel::getProjection() const
{
    if (!mData->measurement->projection->isMeasurable())
    {
        throw csm::Error(csm::Error::UNKNOWN_ERROR,
                           "Image projection type is not measurable",
                           "SIDDSensorModel::getProjection");
    }

    const six::sidd::MeasurableProjection* const projection =
            reinterpret_cast<six::sidd::MeasurableProjection*>(
                    mData->measurement->projection.get());
    return projection;
}

const six::ErrorStatistics* SIDDSensorModel::getErrorStatisticsBlock() const
{
    return mData->errorStatistics.get();
}

void SIDDSensorModel::reinitialize(SIXSensorModelState& modelState)
{
    mGeometry = six::sidd::Utilities::getSceneGeometry(mData.get());

    mProjection = six::sidd::Utilities::getProjectionModel(mData.get());

    if (!modelState.getDatasetName().empty())
    {
        mData->setName(modelState.getDatasetName());
    }

    SIXSensorModel::reinitialize(modelState);
}

types::RowCol<double> SIDDSensorModel::getSampleSpacing() const
{
    return types::RowCol<double>(getProjection()->sampleSpacing);
}
}
}
