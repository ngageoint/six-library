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

#ifndef __SIX_CSM_SIDD_SENSOR_MODEL_H__
#define __SIX_CSM_SIDD_SENSOR_MODEL_H__

#include <memory>
#include <vector>

#include "NitfIsd.h"

#include <six/csm/SIXSensorModel.h>
#include <scene/SceneGeometry.h>
#include <six/sidd/DerivedData.h>
#include <scene/ProjectionModel.h>

namespace six
{
namespace CSM
{
/**
 * @class SIDDSensorModel
 *
 * @brief This class implements the CSM 3.0 SensorModel API for SIDD data
 *
 */
class SIDDSensorModel : public SIXSensorModel
{
public:
    static const csm::Version VERSION;
    static const char NAME[];

    /**
     * Create sensor model given an ISD.  Only NITF2.1 and FILENAME formats are
     * supported.
     *
     * \param isd      The image support data stored in an ISD struct
     * \param dataDir  The plugin's data directory.  If this is an empty
     *     string, the SIX_SCHEMA_PATH environment variable must be set.
     */
    SIDDSensorModel(const csm::Isd& isd, const std::string& dataDir);

    /**
     * Create sensor model given sensor model state string representation.
     *
     * \param sensorModelState  The sensor model state represented as a string
     * \param dataDir           The plugin's data directory.  If this is an
     *     empty string, the SIX_SCHEMA_PATH environment variable must be set.
     */
    SIDDSensorModel(const std::string& sensorModelState,
                    const std::string& dataDir);

    static bool containsDerivedDES(const csm::Nitf21Isd& isd,
                                   bool rigorousProjectionModel);

public: // Model methods
    /*
     * Returns the version of the sensor model
     *
     * \return The version of the sensor model
     */
    csm::Version getVersion() const override;

    /**
     * Returns a string indicating the name of the sensor model.
     *
     * \return Name of the sensor model
     */
    std::string getModelName() const override;

    /**
     * Returns a character string that identifies the sensor, the model type,
     * its mode of acquisition and processing path
     *
     * \return String that contains the pedigree information
     */
    std::string getPedigree() const override;

    /**
     * Returns imageId, a unique identifier associated with the given
     * sensor model
     *
     * \return String that contains the image identifier
     */
    std::string getImageIdentifier() const override;

    /**
     * Sets a unique identifier for the image to which the sensor model pertains
     *
     * \param[in]  imageId   String that contains the image identifier
     * \param[out] warnings  Unused
     */
    void setImageIdentifier(const std::string& imageId,
                            csm::WarningList* warnings) override;

    /**
     * Returns which sensor was used to acquire the image.  This is meant to
     * uniquely identify the sensor used to make the image.
     *
     * \return String that contains the sensor identifier
     */
    std::string getSensorIdentifier() const override;

    /**
     * Returns which platform was used to acquire the image.  This is meant to
     * uniquely identify the platform used to collect the image.
     *
     * \return String that contains the platform identifier
     */
    std::string getPlatformIdentifier() const override;

    /**
     * Returns an identifier that uniquely identifies a collection activity by a
     * sensor platform.
     *
     * \return String that contains the collection identifier
     */
    std::string getCollectionIdentifier() const override;

    /*
     * Returns a description of the sensor mode
     *
     * \return A description of the sensor mode
     */
    std::string getSensorMode() const override;

public: // RasterGM methods
    /**
    * Returns the starting coordinate for the imaging operation.
    * In case you have a chipped image, this will return the pixel
    * offset to the chip.
    * \return starting coordinate for the imaging operation
    */
   csm::ImageCoord getImageStart() const override;

    /**
     * Returns the number of lines and samples in full image space pixels for
     * the imaging operation.
     *
     * \return The size of the entire SICD
     */
    csm::ImageVector getImageSize() const override;

    /**
     * Returns ErrorStatistics, if any.
     */
    const six::ErrorStatistics* getErrorStatisticsBlock() const override;

protected:
    SIDDSensorModel();

    void initializeFromISD(const csm::Isd& isd);

    six::DateTime getReferenceDateAndTimeImpl() const override;

    std::string getXmlString() const override
    {
        return mXmlString;
    }

    void replaceModelStateImpl(const std::string& sensorModelState);

private:
    types::RowCol<double> fromPixel(const csm::ImageCoord& pos) const override;

    types::RowCol<double> toPixel(const types::RowCol<double>& pos) const override;

    const six::sidd::MeasurableProjection* getProjection() const;

    void initializeFromFile(const std::string& pathname, size_t imageIndex);

    void initializeFromNitfISD(const csm::Nitf21Isd& isd, size_t imageIndex);

    virtual void reinitialize(SIXSensorModelState& modelState);

    types::RowCol<double> getSampleSpacing() const override;

    size_t extractDesIndexFromIID1(const std::string& iid1);

protected:
    std::unique_ptr<six::sidd::DerivedData> mData;

private:
    std::string mXmlString;
};
}
}

#endif
