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

#pragma once
#ifndef SIX_six_SICommonXMLParser_h_INCLUDED_
#define SIX_six_SICommonXMLParser_h_INCLUDED_

#include <six/CollectionInformation.h>
#include <six/MatchInformation.h>
#include <six/XMLParser.h>
#include <six/Parameter.h>
#include <six/ParameterCollection.h>
#include <six/ErrorStatistics.h>
#include <six/Radiometric.h>
#include <six/GeoInfo.h>
#include <six/MatchInformation.h>
#include <six/Exports.h>

namespace six
{
struct SIX_SIX_API SICommonXMLParser : public XMLParser
{
    SICommonXMLParser(const std::string& defaultURI, bool addClassAttributes, const std::string& siCommonURI,
        logging::Logger* log = nullptr, bool ownLog = false);
    SICommonXMLParser(const std::string& defaultURI, bool addClassAttributes, const std::string& siCommonURI,
        std::unique_ptr<logging::Logger>&&);
    SICommonXMLParser(const std::string& defaultURI, bool addClassAttributes, const std::string& siCommonURI,
        logging::Logger&);
    SICommonXMLParser(const SICommonXMLParser&) = delete;
    SICommonXMLParser(SICommonXMLParser&&) = delete;
    SICommonXMLParser& operator=(const SICommonXMLParser&) = delete;
    SICommonXMLParser& operator=(SICommonXMLParser&&) = delete;
    virtual ~SICommonXMLParser() = default;

    std::string getSICommonURI() const
    {
        return mSICommonURI;
    }

    XMLElem createComplex(const std::string& name, six::zdouble c,
            XMLElem parent = nullptr) const;
    XMLElem createVector2D(const std::string& name, const std::string& uri,
            Vector2 p = 0.0, XMLElem parent = nullptr) const;
    XMLElem createVector2D(const std::string& name, Vector2 p = 0.0,
            XMLElem parent = nullptr) const;
    XMLElem createVector3D(const std::string& name, const std::string& uri,
            Vector3 p = 0.0, XMLElem parent = nullptr) const;
    XMLElem createVector3D(const std::string& name, Vector3 p = 0.0,
            XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const std::string& uri,
            const std::string& rowName, const std::string& colName,
            const RowColInt& value, XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const std::string& rowName,
            const std::string& colName, const RowColInt& value,
            XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const std::string& uri,
            const std::string& rowName, const std::string& colName,
            const RowColDouble& value, XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const std::string& rowName,
            const std::string& colName, const RowColDouble& value,
            XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const std::string& uri,
            const RowColInt& value, XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const RowColInt& value,
            XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const std::string& uri,
            const RowColDouble& value, XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string& name, const RowColDouble& value,
            XMLElem parent = nullptr) const;
    XMLElem createRowCol(const std::string&, const RowColLatLon& value,
            XMLElem parent = nullptr) const;
    XMLElem createRangeAzimuth(const std::string& name,
            const types::RgAz<double>& value, XMLElem parent = nullptr) const;
    XMLElem createLatLon(const std::string& name, const LatLon& value,
            XMLElem parent = nullptr) const;
    XMLElem createLatLon(const std::string& name, const std::string& uri,
            const LatLon& value, XMLElem parent = nullptr) const;
    XMLElem createLatLonAlt(const std::string& name, const LatLonAlt& value,
            XMLElem parent = nullptr) const;

    template<size_t M, size_t N>
    XMLElem createMatrix(const std::string& name, const std::string& uri,
            const math::linear::MatrixMxN<M,N>& matrix, XMLElem parent = nullptr) const
    {
        xml::lite::AttributeNode node;
        XMLElem matrixXML = newElement(name, uri, parent);
        setAttribute(matrixXML, "size1", M);
        setAttribute(matrixXML, "size2", N);

        for (size_t ii = 0; ii < M; ii++)
        {
            for (size_t jj = 0; jj < N; jj++)
            {
                XMLElem entryXML = createDouble("Entry", getSICommonURI(),
                                                matrix[ii][jj], matrixXML);
                setAttribute(entryXML, "index1", ii + 1);
                setAttribute(entryXML, "index2", jj + 1);
            }
        }

        return matrixXML;
    }

    XMLElem createPoly1D(const std::string& name, const std::string& uri,
            const Poly1D& poly1D, XMLElem parent = nullptr) const;
    XMLElem createPoly2D(const std::string& name, const std::string& uri,
            const Poly2D& poly2D, XMLElem parent = nullptr) const;
    XMLElem createPoly1D(const std::string& name, const Poly1D& poly1D,
            XMLElem parent = nullptr) const;
    XMLElem createPoly2D(const std::string& name, const Poly2D& poly2D,
            XMLElem parent = nullptr) const;
    XMLElem createPolyXYZ(const std::string& name, const PolyXYZ& polyXYZ,
            XMLElem parent = nullptr) const;
    XMLElem createParameter(const std::string& name, const std::string& uri,
            const Parameter& value, XMLElem parent = nullptr) const;
    void addParameters(const std::string& name, const std::string& uri,
            const ParameterCollection& props, XMLElem parent = nullptr) const;
    XMLElem createParameter(const std::string& name, const Parameter& value,
            XMLElem parent = nullptr) const;
    void addParameters(const std::string& name,
            const ParameterCollection& props, XMLElem parent = nullptr) const;
    void addDecorrType(const std::string& name, const std::string& uri,
            DecorrType dt, XMLElem p) const;
    void addDecorrType(const std::string& name, const std::string& uri,
        const std::optional<DecorrType>& dt, XMLElem p) const;

    // TODO: Can make this virtual if we ever need it
    //       This is the implementation for SICD 1.x / SIDD 2.0+
    XMLElem convertGeoInfoToXML(const GeoInfo& geoInfo,
            bool hasSIPrefix, XMLElem parent = nullptr) const;
    void parseGeoInfoFromXML(const xml::lite::Element* geoInfoXML, GeoInfo* geoInfo) const;

    void parseEarthModelType(const xml::lite::Element* element, EarthModelType& value) const;
    void parseEarthModelType(const xml::lite::Element& element, EarthModelType& value) const;

    XMLElem createEarthModelType(const std::string& name,
            const EarthModelType& value,
            XMLElem parent = nullptr) const;

    XMLElem createLatLonFootprint(const std::string& name,
                                  const std::string& cornerName,
                                  const LatLonCorners& corners,
                                  XMLElem parent) const;

    template<size_t M, size_t N>
    void parseMatrix(const xml::lite::Element* matrixXML,
                     math::linear::MatrixMxN<M,N>& matrix) const
    {
        const auto size1 = str::toType<int>(matrixXML->getAttributes().getValue("size1"));
        const auto size2 = str::toType<int>(matrixXML->getAttributes().getValue("size2"));

        if (size1 != M || size2 != N)
        {
            throw except::Exception(Ctxt("Matrix [" +
                matrixXML->getParent()->getLocalName() +
                "] does not match expected fixed size"));
        }

        // Zero-valued coefficients do not need to be specified.  Zeroize the
        // matrix to ensure these are set correctly.
        matrix.scale(0.0);

        std::vector<XMLElem> entriesXML;
        matrixXML->getElementsByTagName("Entry", entriesXML);
        for (const auto entry : entriesXML)
        {
            const auto index1 = str::toType<size_t>(entry->getAttributes().getValue("index1"));
            const auto index2 = str::toType<size_t>(entry->getAttributes().getValue("index2"));
            if (index1 <= 0 || index1 > M || index2 <= 0 || index2 > N)
            {
                throw except::Exception(Ctxt("Matrix entry index out of bounds"));
            }
            parseDouble(entry, matrix[gsl::narrow<size_t>(index1 - 1)][index2 - 1]);
        }
    }

    void parsePoly1D(const xml::lite::Element* polyXML, Poly1D& poly1D) const;
    void parsePoly2D(const xml::lite::Element* polyXML, Poly2D& poly2D) const;
    bool parseOptionalPoly2D(const xml::lite::Element*, const std::string&, Poly2D&) const;
    void parsePolyXYZ(const xml::lite::Element* polyXML, PolyXYZ& polyXYZ) const;

    void parseVector2D(const xml::lite::Element* vecXML, Vector2& vec) const;
    void parseVector3D(const xml::lite::Element* vecXML, Vector3& vec) const;
    void parseLatLonAlt(const xml::lite::Element* llaXML, LatLonAlt& lla) const;
    void parseLatLon(const xml::lite::Element* parent, LatLon& ll) const;
    void parseLatLon(const xml::lite::Element& parent, LatLon& ll) const;
    void parseLatLons(const xml::lite::Element* pointsXML, const std::string& pointName,
            std::vector<LatLon>& llVec) const;
    void parseRangeAzimuth(const xml::lite::Element* parent, types::RgAz<double>& value) const;

    void parseRowColDouble(const xml::lite::Element* parent, const std::string& rowName,
            const std::string& colName, RowColDouble& rc) const;
    void parseRowColDouble(const xml::lite::Element* parent, RowColDouble& rc) const;

    void parseRowColInt(const xml::lite::Element* parent, const std::string& rowName,
            const std::string& colName, RowColInt& rc) const;
    void parseRowColInt(const xml::lite::Element* parent, RowColInt& rc) const;
    void parseRowColInts(const xml::lite::Element* pointsXML, const std::string& pointName,
            std::vector<RowColInt>& rcVec) const;
    void parseParameter(const xml::lite::Element* element, Parameter& param) const;

    void parseRowColLatLon(const xml::lite::Element* parent, RowColLatLon& rc) const;

    void parseParameters(const xml::lite::Element* paramXML, const std::string& paramName,
            ParameterCollection& props) const;

    void parseDecorrType(const xml::lite::Element* decorrXML, DecorrType& decorrType) const;
    void parseOptionalDecorrType(const xml::lite::Element* parent, const std::string& tag, DecorrType& decorrType) const;
    void parseOptionalDecorrType(const xml::lite::Element* parent, const std::string& tag, std::optional<DecorrType>& decorrType) const;

    void parseFootprint(const xml::lite::Element* footprint,
            const std::string& cornerName, LatLonCorners& corners) const;
    void parseFootprint(const xml::lite::Element&, const std::string& cornerName, LatLonCorners&) const;

    void parseFootprint(const xml::lite::Element* footprint,
            const std::string& cornerName, LatLonAltCorners& corners) const;

    XMLElem convertErrorStatisticsToXML(
        const ErrorStatistics* errorStatistics,
        XMLElem parent = nullptr) const;

    void parseErrorStatisticsFromXML(
        const xml::lite::Element* errorStatsXML,
        ErrorStatistics* errorStatistics) const;
    void parseErrorStatisticsFromXML(const xml::lite::Element& errorStatsXML, ErrorStatistics&) const;

    XMLElem convertCollectionInformationToXML(
        const CollectionInformation *obj,
        XMLElem parent = nullptr) const;

    void parseCollectionInformationFromXML(
        const xml::lite::Element* collectionInfoXML,
        CollectionInformation *obj) const;

    virtual XMLElem convertRadiometryToXML(
        const Radiometric *obj,
        XMLElem parent = nullptr) const = 0;

    virtual void parseRadiometryFromXML(
        const xml::lite::Element* radiometricXML,
        Radiometric *obj) const = 0;

    virtual XMLElem convertMatchInformationToXML(
        const MatchInformation& matchInfo,
        XMLElem parent) const = 0;

    virtual void parseMatchInformationFromXML(
        const xml::lite::Element* matchInfoXML,
        MatchInformation* info) const = 0;

protected:
    virtual XMLElem convertCompositeSCPToXML(
        const ErrorStatistics* errorStatistics,
        XMLElem parent = nullptr) const = 0;

    virtual void parseCompositeSCPFromXML(
        const xml::lite::Element* errorStatsXML,
        ErrorStatistics* errorStatistics) const = 0;

private:
    // TODO: Can we combine this with parsePoly1D()?
    void parsePoly(const xml::lite::Element* polyXML, size_t xyzIdx, PolyXYZ& polyXYZ) const;

    XMLElem createFromElement(const six::XsElement<double>&, xml::lite::Element&) const;

    template<typename T>
    XMLElem newFromElement(const XsElement_minOccurs0<T>& element, xml::lite::Element& parent) const;

private:
    const std::string mSICommonURI;
};
}

#endif // SIX_six_SICommonXMLParser_h_INCLUDED_
