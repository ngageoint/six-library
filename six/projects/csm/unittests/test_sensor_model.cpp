/* =========================================================================
 * This file is part of six-c++
 * =========================================================================
 *
 * (C) Copyright 2025 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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

#include <six/Utilities.h>
#include <six/csm/SIXPlugin.h>
#include <six/sicd/ComplexXMLControl.h>
#include <six/sidd/DerivedXMLControl.h>
#include <str/Encoding.h>

#include <std/filesystem>

#include "utilities.h"

// CSM includes
#include <NitfIsd.h>
#include <Plugin.h>
#include <RasterGM.h>

#include "TestCase.h"

const std::string siddModel = "SIDD_SENSOR_MODEL";
const std::string sicdModel = "SICD_SENSOR_MODEL";

constexpr size_t MONO_COMPOSITE_RG = scene::AdjustableParams::MONO_NUM_PARAMS + 0;
constexpr size_t MONO_COMPOSITE_AZ = scene::AdjustableParams::MONO_NUM_PARAMS + 1;

#define MODEL_TEST_CASE(X) \
    void X(std::string testName, std::string modelName, std::string fileName)

#define TEST_CHECK_MODEL(X, modelName, fileName) \
    try{ X(std::string(#X "_" #modelName), modelName, fileName); std::cerr << #X "_" #modelName << ": PASSED\n"; } CODA_OSS_TEST_CHECK_catch_(X)

namespace fs = std::filesystem;

namespace
{
class TestHarness
{
public:
    static TestHarness& getInstance()
    {
        if (!mInstance.get())
            mInstance = std::unique_ptr<TestHarness>(new TestHarness());

        return *mInstance.get();
    }

    std::vector<std::string> schemaPaths()
    {
        return mSchemaPaths;
    }

    const csm::Plugin& plugin()
    {
        return *mPlugin;
    }

    fs::path find(const std::string& modelName, std::string filename)
    {
        if (modelName == sicdModel)
        {
            return sys::test::findGITModuleFile("croppedNitfs", "SICD", filename);
        }
        return sys::test::findGITModuleFile("croppedNitfs", "SIDD", filename);
    }

    std::string fakeSiddXmlData(std::string siddVersion,
                                std::string productName)
    {
        // Fake sidd metadata that still should work through projection.  Note
        // that this data may not be internally consistent but it is fine for
        // limited testing purposes.

        std::string siddOpen = R"(<SIDD xmlns="urn:SIDD:)" + siddVersion +
                R"(" xmlns:si="urn:SICommon:1.0" xmlns:sfa="urn:SFA:1.2.0" xmlns:ism="urn:us:gov:ic:ism:13">)";
        std::string productCreation =
                R"(<ProductCreation><ProcessorInformation><Application>application</Application><ProcessingDateTime>2024-01-01T00:00:00.000000Z</ProcessingDateTime><Site>site</Site></ProcessorInformation><Classification ism:DESVersion="13" ism:ISMCATCESVersion="1" ism:resourceElement="true" ism:createDate="2024-01-01" ism:compliesWith="USGov" ism:classification="U" ism:ownerProducer="USA"/>)"
                R"(<ProductName>)" +
                productName +
                R"(</ProductName><ProductClass>Detected Image</ProductClass></ProductCreation>)";
        std::string display =
                R"(<Display><PixelType>MONO8I</PixelType><NumBands>1</NumBands>)"
                R"(<NonInteractiveProcessing band="1"><ProductGenerationOptions><DataRemapping><LUTName>PEDF</LUTName><Predefined><DatabaseName>PEDF</DatabaseName></Predefined></DataRemapping></ProductGenerationOptions><RRDS><DownsamplingMethod>MAX PIXEL</DownsamplingMethod></RRDS></NonInteractiveProcessing>)"
                R"(<InteractiveProcessing band="1">)"
                R"(<GeometricTransform><Scaling><AntiAlias><FilterName>Antialiasing</FilterName><FilterKernel><Predefined><DatabaseName>BILINEAR</DatabaseName></Predefined></FilterKernel><Operation>CONVOLUTION</Operation></AntiAlias><Interpolation><FilterName>Interpolation</FilterName><FilterBank><Predefined><DatabaseName>LAGRANGE</DatabaseName></Predefined></FilterBank><Operation>CORRELATION</Operation></Interpolation></Scaling><Orientation><ShadowDirection>DOWN</ShadowDirection></Orientation></GeometricTransform>)"
                R"(<SharpnessEnhancement><ModularTransferFunctionEnhancement><FilterName>MTFE</FilterName><FilterBank><Predefined><FilterFamily>0</FilterFamily><FilterMember>5</FilterMember></Predefined></FilterBank><Operation>CONVOLUTION</Operation></ModularTransferFunctionEnhancement></SharpnessEnhancement>)"
                R"(<DynamicRangeAdjustment><AlgorithmType>AUTO</AlgorithmType><BandStatsSource>1</BandStatsSource><DRAParameters><Pmin>0</Pmin><Pmax>0.995</Pmax><EminModifier>0</EminModifier><EmaxModifier>0</EmaxModifier></DRAParameters></DynamicRangeAdjustment>)"
                R"(</InteractiveProcessing>)"
                R"(</Display>)";
        std::string geoData =
                R"(<GeoData><EarthModel>WGS_84</EarthModel><ImageCorners>)"
                R"(<ICP index="1:FRFC"><si:Lat>0.01</si:Lat><si:Lon>-0.01</si:Lon></ICP>)"
                R"(<ICP index="2:FRLC"><si:Lat>0.01</si:Lat><si:Lon>0.01</si:Lon></ICP>)"
                R"(<ICP index="3:LRLC"><si:Lat>-0.01</si:Lat><si:Lon>0.01</si:Lon></ICP>)"
                R"(<ICP index="4:LRFC"><si:Lat>-0.01</si:Lat><si:Lon>-0.01</si:Lon></ICP>)"
                R"(</ImageCorners><ValidData size="4">)"
                R"(<Vertex index="1"><si:Lat>0.01</si:Lat><si:Lon>-0.01</si:Lon></Vertex>)"
                R"(<Vertex index="2"><si:Lat>0.01</si:Lat><si:Lon>0.01</si:Lon></Vertex>)"
                R"(<Vertex index="3"><si:Lat>-0.01</si:Lat><si:Lon>0.01</si:Lon></Vertex>)"
                R"(<Vertex index="4"><si:Lat>-0.01</si:Lat><si:Lon>-0.01</si:Lon></Vertex>)"
                R"(</ValidData></GeoData>)";
        std::string measurement =
                R"(<Measurement>)"
                R"(<PlaneProjection><ReferencePoint name="SCP"><si:ECEF><si:X>6378137</si:X><si:Y>0</si:Y><si:Z>0</si:Z></si:ECEF><si:Point><si:Row>500</si:Row><si:Col>500</si:Col></si:Point></ReferencePoint><SampleSpacing><si:Row>0.8</si:Row><si:Col>0.8</si:Col></SampleSpacing><TimeCOAPoly order1="0" order2="0"><si:Coef exponent1="0" exponent2="0">10</si:Coef></TimeCOAPoly><ProductPlane><RowUnitVector><si:X>0.9185676191359099</si:X><si:Y>0.015449014240503411</si:Y><si:Z>0.39496184250378258</si:Z></RowUnitVector><ColUnitVector><si:X>-0.31872818071659126</si:X><si:Y>0.61991268778351927</si:Y><si:Z>0.7170220403461145</si:Z></ColUnitVector></ProductPlane></PlaneProjection>)"
                R"(<PixelFootprint><si:Row>1000</si:Row><si:Col>1000</si:Col></PixelFootprint>)"
                R"(<ARPPoly><si:X order1="1"><si:Coef exponent1="0">6383137</si:Coef><si:Coef exponent1="1">0</si:Coef></si:X><si:Y order1="1"><si:Coef exponent1="0">-5000</si:Coef><si:Coef exponent1="1">0</si:Coef></si:Y><si:Z order1="1"><si:Coef exponent1="0">-2500</si:Coef><si:Coef exponent1="1">1000</si:Coef></si:Z></ARPPoly>)"
                R"(<ValidData size="4">)"
                R"(<Vertex index="1"><si:Row>0</si:Row><si:Col>0</si:Col></Vertex>)"
                R"(<Vertex index="2"><si:Row>0</si:Row><si:Col>1000</si:Col></Vertex>)"
                R"(<Vertex index="3"><si:Row>1000</si:Row><si:Col>1000</si:Col></Vertex>)"
                R"(<Vertex index="4"><si:Row>1000</si:Row><si:Col>0</si:Col></Vertex>)"
                R"(</ValidData></Measurement>)";
        std::string exploitationFeatures = R"(<ExploitationFeatures>)"
                                           R"(<Collection identifier=")" +
                productName +
                R"(">)"
                R"(<Information><SensorName>sensor name</SensorName><RadarMode><si:ModeType>SPOTLIGHT</si:ModeType></RadarMode><CollectionDateTime>2016-01-01T00:00:00.000000Z</CollectionDateTime><CollectionDuration>20</CollectionDuration>)"
                R"(<Polarization><TxPolarization>H</TxPolarization><RcvPolarization>H</RcvPolarization></Polarization>)"
                R"(</Information>)"
                R"(<Geometry><Azimuth>0</Azimuth><Slope>30</Slope><Squint>90</Squint><Graze>30</Graze><Tilt>0</Tilt><DopplerConeAngle>90</DopplerConeAngle></Geometry>)"
                R"(<Phenomenology><Shadow><si:Angle>90</si:Angle><si:Magnitude>2</si:Magnitude></Shadow><Layover><si:Angle>270</si:Angle><si:Magnitude>0.5</si:Magnitude></Layover><MultiPath>270</MultiPath><GroundTrack>0</GroundTrack></Phenomenology></Collection>)"
                R"(<Product>)"
                R"(<Resolution><si:Row>1.0</si:Row><si:Col>1.0</si:Col></Resolution><Ellipticity>1.0</Ellipticity>)"
                R"(<Polarization><TxPolarizationProc>H</TxPolarizationProc><RcvPolarizationProc>H</RcvPolarizationProc></Polarization><North>90</North>)"
                R"(</Product>)"
                R"(</ExploitationFeatures>)";
        std::string siddClose = R"(</SIDD>)";

        return siddOpen + productCreation + display + geoData + measurement +
                exploitationFeatures + siddClose;
    }

    std::unique_ptr<six::sidd::DerivedData> fakeDerivedData(
            std::string siddVersion)
    {
        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();

        std::string xml = fakeSiddXmlData(siddVersion, "iid1");

        logging::NullLogger logger;
        auto data = six::parseDataFromString(xmlRegistry,
                                             xml,
                                             six::DataType::DERIVED,
                                             schemaPaths(),
                                             logger);

        return std::unique_ptr<six::sidd::DerivedData>(
                reinterpret_cast<six::sidd::DerivedData*>(data.release()));
    }

    std::string desHdr()
    {
        // It only needs to pass inspection as a SIDD.  The version numbers
        // specified here are not used within the plugins.
        std::string desHeader =
                R"(DEXML_DATA_CONTENT         01UUS                                                                                      )"
                R"(                                                                              077399999XML     2024-09-17T16:29:59Z   )"
                R"(                                     SIDD Volume 1 Design & Implementation Description Document  3.0       2021-11-30T)"
                R"(00:00:00Zurn:SIDD:3.0.0                                                                                               )"
                R"(           +00.00000000+000.00000000+00.00000000+000.00000000+00.00000000+000.00000000+00.00000000+000.00000000+00.000)"
                R"(00000+000.00000000                                                                                                    )"
                R"(                                                                                                                      )"
                R"(                                                                                                                      )"
                R"(                             )";
        return desHeader;
    }

    csm::Nitf21Isd isdFromDerived(
            six::sidd::DerivedData* data)
    {
        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();

        csm::Des des;
        des.setSubHeader(desHdr());
        des.setData(str::to_native(
                six::toXMLString(data, &xmlRegistry)));

        csm::Nitf21Isd isd;
        isd.addFileDes(des);
        isd.addImage(csm::Image("IMSIDD001001", {}));

        return isd;
    }

    std::unique_ptr<csm::RasterGM> modelFromDerived(
            six::sidd::DerivedData* data)
    {
        csm::Nitf21Isd isd = isdFromDerived(data);
        std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
                mPlugin->constructModelFromISD(isd, "SIDD_SENSOR_MODEL")));
        return model;
    }

    std::string fakeSicdXmlData(std::string sicdVersion)
    {
        // Fake sicd metadata that still should work through projection

        std::string sicdOpen =
                R"(<SICD xmlns="urn:SICD:)" + sicdVersion + R"(">)";
        std::string collectionInfo =
                R"(<CollectionInfo><CollectorName>FAKE</CollectorName><CoreName>FAKE_FAKE</CoreName><CollectType>MONOSTATIC</CollectType><RadarMode><ModeType>SPOTLIGHT</ModeType></RadarMode><Classification>UNCLASSIFIED</Classification></CollectionInfo>)";
        std::string imageData =
                R"(<ImageData><PixelType>RE32F_IM32F</PixelType><NumRows>10000</NumRows><NumCols>10000</NumCols><FirstRow>0</FirstRow><FirstCol>0</FirstCol><FullImage><NumRows>10000</NumRows><NumCols>10000</NumCols></FullImage><SCPPixel><Row>5000</Row><Col>5000</Col></SCPPixel></ImageData>)";
        std::string geoData =
                R"(<GeoData><EarthModel>WGS_84</EarthModel><SCP><ECF><X>6378137</X><Y>0</Y><Z>0</Z></ECF><LLH><Lat>0</Lat><Lon>0</Lon><HAE>0</HAE></LLH></SCP><ImageCorners><ICP index="1:FRFC"><Lat>0.01</Lat><Lon>-0.01</Lon></ICP><ICP index="2:FRLC"><Lat>0.01</Lat><Lon>0.01</Lon></ICP><ICP index="3:LRLC"><Lat>-0.01</Lat><Lon>0.01</Lon></ICP><ICP index="4:LRFC"><Lat>-0.01</Lat><Lon>-0.01</Lon></ICP></ImageCorners></GeoData>)";
        std::string grid =
                R"(<Grid><ImagePlane>SLANT</ImagePlane><Type>RGZERO</Type><TimeCOAPoly order1="0" order2="0"><Coef exponent1="0" exponent2="0">2.5</Coef></TimeCOAPoly><Row><UVectECF><X>-0.70710678</X><Y>0.70710678</Y><Z>0</Z></UVectECF><SS>0.8</SS><ImpRespWid>1.0</ImpRespWid><Sgn>-1</Sgn><ImpRespBW>1</ImpRespBW><KCtr>63.3</KCtr><DeltaK1>-0.5</DeltaK1><DeltaK2>0.5</DeltaK2></Row><Col><UVectECF><X>0</X><Y>0</Y><Z>1</Z></UVectECF><SS>0.8</SS><ImpRespWid>1</ImpRespWid><Sgn>-1</Sgn><ImpRespBW>1</ImpRespBW><KCtr>0</KCtr><DeltaK1>-0.5</DeltaK1><DeltaK2>0.5</DeltaK2></Col></Grid>)";
        std::string timeline =
                R"(<Timeline><CollectStart>2000-01-01T00:00:00Z</CollectStart><CollectDuration>5</CollectDuration></Timeline>)";
        std::string position =
                R"(<Position><ARPPoly><X order1="1"><Coef exponent1="0">6383137</Coef><Coef exponent1="1">0</Coef></X><Y order1="1"><Coef exponent1="0">-5000</Coef><Coef exponent1="1">0</Coef></Y><Z order1="1"><Coef exponent1="0">-2500</Coef><Coef exponent1="1">1000</Coef></Z></ARPPoly></Position>)";
        std::string radarCollection =
                R"(<RadarCollection><TxFrequency><Min>9E9</Min><Max>10E9</Max></TxFrequency><TxPolarization>H</TxPolarization><RcvChannels size="1"><ChanParameters index="1"><TxRcvPolarization>H:H</TxRcvPolarization></ChanParameters></RcvChannels></RadarCollection>)";
        std::string imageFormation =
                R"(<ImageFormation><RcvChanProc><NumChanProc>1</NumChanProc><ChanIndex>1</ChanIndex></RcvChanProc><TxRcvPolarizationProc>H:H</TxRcvPolarizationProc><TStartProc>0</TStartProc><TEndProc>5</TEndProc><TxFrequencyProc><MinProc>9E9</MinProc><MaxProc>10E9</MaxProc></TxFrequencyProc><ImageFormAlgo>OTHER</ImageFormAlgo><STBeamComp>SV</STBeamComp><ImageBeamComp>NO</ImageBeamComp><AzAutofocus>NO</AzAutofocus><RgAutofocus>NO</RgAutofocus></ImageFormation>)";
        std::string scpCoa =
                R"(<SCPCOA><SCPTime>2.5</SCPTime><ARPPos><X>6383137</X><Y>-5000</Y><Z>0</Z></ARPPos><ARPVel><X>0</X><Y>0</Y><Z>1000</Z></ARPVel><ARPAcc><X>0</X><Y>0</Y><Z>0</Z></ARPAcc><SideOfTrack>R</SideOfTrack><SlantRange>7071</SlantRange><GroundRange>5000</GroundRange><DopplerConeAng>90</DopplerConeAng><GrazeAng>45</GrazeAng><IncidenceAng>45</IncidenceAng><TwistAng>0</TwistAng><SlopeAng>45</SlopeAng><AzimAng>90</AzimAng><LayoverAng>90</LayoverAng></SCPCOA>)";
        std::string rma =
                R"(<RMA><RMAlgoType>OMEGA_K</RMAlgoType><ImageType>INCA</ImageType><INCA><TimeCAPoly order1="1"><Coef exponent1="0">2.5</Coef><Coef exponent1="1">0.001</Coef></TimeCAPoly><R_CA_SCP>7071</R_CA_SCP><FreqZero>9.5E9</FreqZero><DRateSFPoly order1="0" order2="0"><Coef exponent1="0" exponent2="0">1</Coef></DRateSFPoly></INCA></RMA>)";
        std::string sicdClose = R"(</SICD>)";

        return sicdOpen + collectionInfo + imageData + geoData + grid +
                timeline + position + radarCollection + imageFormation +
                scpCoa + rma + sicdClose;
    }

    std::unique_ptr<six::sicd::ComplexData> fakeComplexData(
            std::string sicdVersion)
    {
        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sicd::ComplexXMLControl>();

        std::string xml = fakeSicdXmlData(sicdVersion);

        logging::NullLogger logger;
        auto data = six::parseDataFromString(xmlRegistry,
                                             xml,
                                             six::DataType::COMPLEX,
                                             mSchemaPaths,
                                             logger);

        return std::unique_ptr<six::sicd::ComplexData>(
                reinterpret_cast<six::sicd::ComplexData*>(data.release()));
    }

    std::unique_ptr<csm::RasterGM> modelFromComplex(
            six::sicd::ComplexData* data)
    {
        // It only needs to pass inspection as a SICD.  The version numbers
        // specified here are not used within the plugins.
        std::string desHeader =
                R"(DEXML_DATA_CONTENT         01UUS                                                                                      )"
                R"(                                                                              077399999XML     2000-01-01T00:00:00Z   )"
                R"(                                     SICD Volume 1 Design & Implementation Description Document  1.2       2016-04-12T)"
                R"(00:00:00Zurn:SICD:1.2.0                                                                                               )"
                R"(           +00.00000000+000.00000000+00.00000000+000.00000000+00.00000000+000.00000000+00.00000000+000.00000000+00.000)"
                R"(00000+000.00000000                                                                                                    )"
                R"(                                                                                                                      )"
                R"(                                                                                                                      )"
                R"(                             )";

        six::XMLControlRegistry xmlRegistry;
        xmlRegistry.addCreator<six::sicd::ComplexXMLControl>();

        csm::Des des;
        des.setSubHeader(desHeader);
        des.setData(str::to_native(
                six::toXMLString(data, &xmlRegistry)));

        csm::Nitf21Isd isd;
        isd.addFileDes(des);

        std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
                mPlugin->constructModelFromISD(isd, "SICD_SENSOR_MODEL")));
        return model;
    }

    std::unique_ptr<csm::RasterGM> modelFromData(six::Data* data)
    {
        auto* derivedData = dynamic_cast<six::sidd::DerivedData*>(data);
        if (derivedData)
        {
            return modelFromDerived(derivedData);
        }

        auto* complexData = dynamic_cast<six::sicd::ComplexData*>(data);
        if (complexData)
        {
            return modelFromComplex(complexData);
        }

        throw except::Exception("Unrecognized data type");
    }

private:
    TestHarness()
    {
        six::CSM::SIXPlugin::_publicInterface();

        static const auto sicdModulePath = std::filesystem::path("six") /
                "modules" / "c++" / "six.sicd" / "conf" / "schema";
        static const auto sicdRootSchemaDir =
                sys::test::findGITModuleFile(
                        "six",
                        sicdModulePath,
                        "SICD_schema_V1.0.0_2011_08_31.xsd")
                        .parent_path().string();

        static const auto siddModulePath = std::filesystem::path("six") /
                "modules" / "c++" / "six.sidd" / "conf" / "schema";
        static const auto siddRootSchemaDir =
                sys::test::findGITModuleFile("six",
                                             siddModulePath,
                                             "SICommonTypes_V1.0.xsd")
                        .parent_path().string();

        mSchemaPaths.push_back(sicdRootSchemaDir);
        mSchemaPaths.push_back(siddRootSchemaDir);

        // When sensor model unit testing is run from the, the SICD and SIDD
        // schemas are not stored in the same directory.  For this case, the
        // six-library CSM plugin can handle multiple paths separated by a
        // delimiter.  This is not standard CSM plugin behavior and should not
        // be used outside unit testing of this plugin.
        csm::Plugin::setDataDirectory(sicdRootSchemaDir +
                                      sys::Path::separator() +
                                      siddRootSchemaDir);

        // Make sure we found it
        csm::PluginList pluginList = csm::Plugin::getList();

        if (pluginList.size() != 1)
        {
            throw except::Exception(Ctxt("Expected 1 plugin but found " +
                                         str::toString(pluginList.size())));
        }

        mPlugin = *pluginList.begin();

        if (mPlugin->getPluginName() != "SIX")
        {
            throw except::Exception(Ctxt("Unexpected plugin name '" +
                                         mPlugin->getPluginName() + "'"));
        }
    }

private:
    const csm::Plugin* mPlugin;
    std::vector<std::string> mSchemaPaths;
    static std::unique_ptr<TestHarness> mInstance;
};

void matrixCondition(const math::linear::Matrix2D<double>& m,
                     double& cond,
                     bool& posDefinite)
{
    const math::linear::Eigenvalue<double> Veig(m);
    const math::linear::Vector<double> eigs = Veig.getRealEigenvalues();
    std::vector<double> eigsVec(eigs.get(), eigs.get() + eigs.size());
    std::sort(eigsVec.begin(), eigsVec.end());

    cond = std::abs(eigsVec[eigsVec.size() - 1] / eigsVec[0]);
    posDefinite = eigsVec[eigsVec.size() - 1] > 0;
}

bool isMonostatic(const std::unique_ptr<csm::RasterGM>& model)
{
    return (model->getNumParameters() == 9);
}
}

std::unique_ptr<TestHarness> TestHarness::mInstance;

TEST_CASE(testPluginParams)
{
    TestHarness& harness = TestHarness::getInstance();
    const csm::Plugin& plugin = harness.plugin();

    TEST_ASSERT_EQ(plugin.getPluginName(), "SIX");
    TEST_ASSERT_EQ(plugin.getManufacturer(), "CACI");
    TEST_ASSERT_EQ(plugin.getReleaseDate(), "20261210");
    TEST_ASSERT_EQ(plugin.getNumModels(), 3);

    TEST_ASSERT_EQ(plugin.getModelName(0), "SICD_SENSOR_MODEL");
    TEST_ASSERT_EQ(plugin.getModelFamily(0), "GeometricRaster");

    TEST_ASSERT_EQ(plugin.getModelName(1), "SIDD_SENSOR_MODEL");
    TEST_ASSERT_EQ(plugin.getModelFamily(1), "GeometricRaster");

    TEST_ASSERT_EQ(plugin.getModelName(2), "SIDD_POLY_SENSOR_MODEL");
    TEST_ASSERT_EQ(plugin.getModelFamily(2), "GeometricRaster");
}

TEST_CASE(testIID1FormatCheck)
{
    TestHarness& harness = TestHarness::getInstance();
    const csm::Plugin& plugin = harness.plugin();

    auto data = harness.fakeDerivedData("3.0.0");
    auto standardIsd = harness.isdFromDerived(data.get());
    csm::Des des = standardIsd.fileDess().at(0);

    csm::Nitf21Isd isd = csm::Nitf21Isd();
    isd.addImage(csm::Image("IMSIDD001001", {}));
    isd.addFileDes(des);
    std::unique_ptr<csm::Model> unused(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));

    std::vector<std::string> invalidIID1s = {
            "IM          ",
            "IMSIDD      ",
            "IMSIDD001   ",
            "IMSIDD000001",
    };

    for (std::string invalidIID1 : invalidIID1s)
    {
        isd = csm::Nitf21Isd();
        isd.addImage(csm::Image(invalidIID1, {}));
        isd.addFileDes(des);
        TEST_SPECIFIC_EXCEPTION(
                plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"),
                csm::Error);
    }
}

TEST_CASE(testImageIndexMapping)
{
    TestHarness& harness = TestHarness::getInstance();
    const csm::Plugin& plugin = harness.plugin();
    std::unique_ptr<csm::Model> model;

    csm::Des des1(harness.desHdr(), harness.fakeSiddXmlData("3.0.0", "iid1"));
    csm::Des des2(harness.desHdr(), harness.fakeSiddXmlData("3.0.0", "iid2"));

    // 1 image, 1 DES
    csm::Nitf21Isd isd = csm::Nitf21Isd();
    isd.addImage(csm::Image("IMSIDD001001", {}));
    isd.addFileDes(des1);

    isd.addParam("IMAGE_INDEX", "0");
    std::unique_ptr<csm::Model> unused(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "1");
    TEST_SPECIFIC_EXCEPTION(plugin.constructModelFromISD(isd,
                                                         "SIDD_SENSOR_MODEL"),
                            csm::Error);

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "text");
    TEST_SPECIFIC_EXCEPTION(plugin.constructModelFromISD(isd,
                                                         "SIDD_SENSOR_MODEL"),
                            csm::Error);

    // 2 images, 2 DES's
    isd = csm::Nitf21Isd();
    isd.addImage(csm::Image("IMSIDD001001", {}));
    isd.addImage(csm::Image("IMSIDD002001", {}));
    isd.addFileDes(des1);
    isd.addFileDes(des2);

    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid1");

    isd.addParam("IMAGE_INDEX", "1");
    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid2");

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "2");
    TEST_SPECIFIC_EXCEPTION(plugin.constructModelFromISD(isd,
                                                         "SIDD_SENSOR_MODEL"),
                            csm::Error);

    // 5 images, 2 DES's
    isd = csm::Nitf21Isd();
    isd.addImage(csm::Image("IMSIDD001001", {}));
    isd.addImage(csm::Image("IMSIDD001002", {}));
    isd.addImage(csm::Image("IMSIDD002001", {}));
    isd.addImage(csm::Image("IMSIDD002002", {}));
    isd.addImage(csm::Image("IMSIDD002003", {}));
    isd.addFileDes(des1);
    isd.addFileDes(des2);

    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid1");

    isd.addParam("IMAGE_INDEX", "1");
    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid1");

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "2");
    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid2");

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "3");
    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid2");

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "4");
    model.reset(plugin.constructModelFromISD(isd, "SIDD_SENSOR_MODEL"));
    TEST_ASSERT_EQ(model->getImageIdentifier(), "iid2");

    isd.clearAllParams();
    isd.addParam("IMAGE_INDEX", "5");
    TEST_SPECIFIC_EXCEPTION(plugin.constructModelFromISD(isd,
                                                         "SIDD_SENSOR_MODEL"),
                            csm::Error);
}

void testCommon(std::string& testName, csm::RasterGM& model)
{
    // TODO: add checks for getValidImageRange() if we can identify what the
    // return should look like
    /*std::pair<csm::ImageCoord, csm::ImageCoord> vir =
            model->getValidImageRange();*/

    csm::ImageCoord ul = model.getImageStart();
    csm::ImageVector size = model.getImageSize();
    //TEST_ASSERT_EQ(ul.line, 0);
    //TEST_ASSERT_EQ(ul.samp, 0);
    TEST_ASSERT_EQ(size.line, 5);
    TEST_ASSERT_EQ(size.line, 5);

    // TODO: add more testing using other csm model methods
    /*csm::EcefCoord refpt = model->getReferencePoint();
    csm::ImageCoord ic = model->groundToImage(refpt);*/
}

MODEL_TEST_CASE(testFromFilenameISD)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd(filename.string());

    TEST_ASSERT(plugin.canModelBeConstructedFromISD(isd, modelName));

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    testCommon(testName, *model);
}

MODEL_TEST_CASE(testFromNitf21ISD)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    six::XMLControlRegistry xmlRegistry;
    six::NITFReadControl reader;

    // Read in the XML
    xmlRegistry.addCreator<six::sicd::ComplexXMLControl>();
    xmlRegistry.addCreator<six::sidd::DerivedXMLControl>();

    reader.setXMLControlRegistry(&xmlRegistry);

    reader.load(filename.string(), harness.schemaPaths());

    auto isd = constructIsd(filename.string(), reader, xmlRegistry);

    TEST_ASSERT(plugin.canModelBeConstructedFromISD(*isd, modelName));

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(*isd, modelName)));

    testCommon(testName, *model);
}

void checkUnmodeled(std::string& testName, const std::vector<double>& ue, bool nonzero)
{
    // The unmodeled being checked is the CSM definition, which includes all
    // errors except point selection error and APO-related error.
    if (nonzero)
    {
        TEST_ASSERT_GREATER(ue[0], 0);
        TEST_ASSERT_GREATER(ue[3], 0);

        math::linear::MatrixMxN<2, 2> covar;

        covar(0, 0) = ue[0];
        covar(0, 1) = ue[1];
        covar(1, 0) = ue[2];
        covar(1, 1) = ue[3];

        double cond;
        bool posDefinite;
        matrixCondition(covar, cond, posDefinite);
        TEST_ASSERT(posDefinite);
    }
    else
    {
        TEST_ASSERT_GREATER_EQ(ue[0], 0);
        TEST_ASSERT_GREATER_EQ(ue[3], 0);
    }
    TEST_ASSERT_ALMOST_EQ(ue[1], ue[2]);
}

void checkCovarianceMatrix(std::string& testName, const csm::RasterGM& model)
{
    const size_t np = model.getNumParameters();
    for (int i = 0; i < np; i++)
        TEST_ASSERT_NOT_EQ(model.getParameterCovariance(i, i), 0.);

    math::linear::Matrix2D<double> covar(np, np);
    for (int i = 0; i < np; i++)
        for (int j = 0; j < np; j++)
            covar(i, j) = model.getParameterCovariance(i, j);

    double cond;
    bool posDefinite;
    matrixCondition(covar, cond, posDefinite);
    TEST_ASSERT(posDefinite);
}

six::ErrorStatistics* getErrorStatistics(six::Data* data)
{
    mem::ScopedCopyablePtr<six::ErrorStatistics>* errorStatistics;

    auto* derivedData = dynamic_cast<six::sidd::DerivedData*>(data);
    auto* complexData = dynamic_cast<six::sicd::ComplexData*>(data);

    if (derivedData)
    {
        errorStatistics = &derivedData->errorStatistics;
    }
    else if (complexData)
    {
        errorStatistics = &complexData->errorStatistics;
    }
    else
    {
        throw except::Exception("Unrecognized data type");
    }

    if (!errorStatistics->get())
        errorStatistics->reset(new six::ErrorStatistics());

    return errorStatistics->get();
}

void addCompositeSCP(six::Data* data)
{
    auto* errorStatistics = getErrorStatistics(data);

    errorStatistics->compositeSCP.reset(new six::CompositeSCP());
    errorStatistics->compositeSCP->xErr = 1.0;
    errorStatistics->compositeSCP->yErr = 1.0;
    errorStatistics->compositeSCP->xyErr = 0.2;
}

void addComponents(six::Data* data,
                   six::FrameType frameType,
                   bool includeOffDiagonals)
{
    auto* errorStatistics = getErrorStatistics(data);

    errorStatistics->components.reset(new six::Components);
    auto& components = errorStatistics->components;
    components->posVelError.reset(new six::PosVelError);
    components->posVelError->frame = frameType;
    components->posVelError->p1 = 1.1;
    components->posVelError->p2 = 1.2;
    components->posVelError->p3 = 1.3;
    components->posVelError->v1 = 0.11;
    components->posVelError->v2 = 0.12;
    components->posVelError->v3 = 0.13;

    if (includeOffDiagonals)
    {
        components->posVelError->corrCoefs.reset(new six::CorrCoefs());
        components->posVelError->corrCoefs->p1p2 = 0.12;
        components->posVelError->corrCoefs->p1p3 = 0.23;
        components->posVelError->corrCoefs->p1v1 = 0.34;
        components->posVelError->corrCoefs->p1v2 = 0.45;
        components->posVelError->corrCoefs->p1v3 = 0.56;
        components->posVelError->corrCoefs->p2p3 = 0.67;
        components->posVelError->corrCoefs->p2v1 = 0.78;
        components->posVelError->corrCoefs->p2v2 = 0.89;
        components->posVelError->corrCoefs->p2v3 = 0.13;
        components->posVelError->corrCoefs->p3v1 = 0.24;
        components->posVelError->corrCoefs->p3v2 = 0.35;
        components->posVelError->corrCoefs->p3v3 = 0.46;
        components->posVelError->corrCoefs->v1v2 = 0.57;
        components->posVelError->corrCoefs->v1v3 = 0.68;
        components->posVelError->corrCoefs->v2v3 = 0.79;
    }

    components->radarSensor.reset(new six::RadarSensor);
    components->radarSensor->rangeBias = 0.1;
}

void addUnmodeled(six::Data* data, bool includeDecorr)
{
    auto* errorStatistics = getErrorStatistics(data);

    errorStatistics->unmodeled = six::Unmodeled();
    auto& unmodeled = value(errorStatistics->unmodeled);
    unmodeled.Xrow = 1.7;
    unmodeled.Ycol = 1.8;
    unmodeled.XrowYcol = -0.86;

    if (includeDecorr)
    {
        unmodeled.unmodeledDecorr = six::Unmodeled::Decorr();
        auto& decorr = value(unmodeled.unmodeledDecorr);
        value(decorr.Xrow).corrCoefZero = 1.0;
        value(decorr.Xrow).decorrRate = 0.0006;
        value(decorr.Ycol).corrCoefZero = 1.0;
        value(decorr.Ycol).decorrRate = 0.0011;
    }
}

void addAPOs(six::Data* data, bool composite)
{
    auto* errorStatistics = getErrorStatistics(data);

    errorStatistics->adjustableParameterOffsets.reset(new six::AdjustableParameterOffsets());
    auto& apos = value(errorStatistics->adjustableParameterOffsets);
    apos->arpPosSCPCOA = {10., 11., 12.};
    apos->arpVel = {0.11, 0.12, 0.13};
    apos->txTimeSCPCOA = 0.000015;
    apos->rcvTimeSCPCOA = 0.000014;

    if (composite)
    {
        apos->compositeSCP.reset(new six::CompositeSCP(six::CompositeSCP::RG_AZ));
        apos->compositeSCP->xErr = 5.;
        apos->compositeSCP->xyErr = 0.2;
        apos->compositeSCP->yErr = 6.;
    }
    else
    {
        apos->apoError.reset(new math::linear::MatrixMxN<8,8>());
        for (size_t i1 = 0; i1 < 8; i1++)
        {
            apos->apoError->operator()(i1, i1) = i1 / 10. + 1;
            for (size_t i2 = i1 + 1; i2 < 8; i2++)
            {
                double val = ((double)i1 - (double)i2) / 100. + 1.;
                apos->apoError->operator()(i1, i2) = val;
                apos->apoError->operator()(i2, i1) = val;
            }
        }
    }
}

MODEL_TEST_CASE(testErrorStatistics1)
{
    TestHarness& harness = TestHarness::getInstance();
    const std::string& fileVersion = fileName;

    std::unique_ptr<six::Data> data;
    if (modelName == siddModel)
    {
        data = harness.fakeDerivedData(fileVersion);
    }
    else if (modelName == sicdModel)
    {
        data = harness.fakeComplexData(fileVersion);
    }

    auto model = harness.modelFromData(data.get());

    // APOs not specified in metadata so should use zeros for APOs and fall back
    // on non-zero defaults for covariances
    for (int i = 0; i < model->getNumParameters(); i++)
    {
        TEST_ASSERT_EQ(model->getParameterValue(i), 0.);
        TEST_ASSERT_NOT_EQ(model->getParameterCovariance(i, i), 0.);
    }

    csm::ImageCoord ic(5000.5, 5000.5);
    checkUnmodeled(testName, model->getUnmodeledError(ic), false);

    // TODO: this test should be augmented with the many possible permutations
    // of optional metadata available in the ErrorStatistics block
    //addCompositeSCP(data);
    addComponents(data.get(), six::FrameType::RIC_ECF, false);
    addUnmodeled(data.get(), true);

    model = harness.modelFromData(data.get());

    std::vector<double> ue = model->getUnmodeledError(ic);
    checkUnmodeled(testName, ue, true);

    // Due to the unmodeled decorr parameters, cross-covariance of two nearby
    // points should be less than the covariance of a single point
    csm::ImageCoord ic2(5100.5, 5100.5);
    std::vector<double> cue = model->getUnmodeledCrossCovariance(ic, ic2);

    for (size_t i = 0; i < cue.size(); i++)
        TEST_ASSERT_LESSER(std::abs(cue[i]), std::abs(ue[i]));
}

MODEL_TEST_CASE(testErrorStatistics2)
{
    TestHarness& harness = TestHarness::getInstance();
    const std::string& fileVersion = fileName;

    std::unique_ptr<six::Data> data;
    if (modelName == siddModel)
    {
        data = harness.fakeDerivedData(fileVersion);
    }
    else if (modelName == sicdModel)
    {
        data = harness.fakeComplexData(fileVersion);
    }

    auto model = harness.modelFromData(data.get());

    csm::ImageCoordCovar ic(5000.5, 5000.5, 1., 0.1, 1.);

    addComponents(data.get(), six::FrameType::ECF, true);
    auto model_ecf = harness.modelFromData(data.get());
    auto gp_ecf = model_ecf->imageToGround(ic, 0., 10.);
    checkCovarianceMatrix(testName, *model_ecf.get());

    addComponents(data.get(), six::FrameType::RIC_ECF, true);
    auto model_ric_ecf = harness.modelFromData(data.get());
    auto gp_ric_ecf = model_ric_ecf->imageToGround(ic, 0., 10.);
    checkCovarianceMatrix(testName, *model_ric_ecf.get());

    addComponents(data.get(), six::FrameType::RIC_ECI, true);
    auto model_ric_eci = harness.modelFromData(data.get());
    auto gp_ric_eci = model_ric_eci->imageToGround(ic, 0., 10.);
    checkCovarianceMatrix(testName, *model_ric_eci.get());

    // With errors specified in different frames, the resulting ground point
    // error matrices should not match
    std::vector<double> gp_ecf_cov(9);
    std::copy_n(gp_ecf.covariance, 9, gp_ecf_cov.data());

    std::vector<double> gp_ric_ecf_cov(9);
    std::copy_n(gp_ric_ecf.covariance, 9, gp_ric_ecf_cov.data());

    std::vector<double> gp_ric_eci_cov(9);
    std::copy_n(gp_ric_eci.covariance, 9, gp_ric_eci_cov.data());

    TEST_ASSERT_TRUE(gp_ecf_cov != gp_ric_ecf_cov);
    TEST_ASSERT_TRUE(gp_ecf_cov != gp_ric_eci_cov);
    TEST_ASSERT_TRUE(gp_ric_ecf_cov != gp_ric_eci_cov);
}

MODEL_TEST_CASE(testAPOs)
{
    TestHarness& harness = TestHarness::getInstance();
    const std::string& fileVersion = fileName;

    std::unique_ptr<six::Data> data;
    if (modelName == siddModel)
    {
        data = harness.fakeDerivedData(fileVersion);
    }
    else if (modelName == sicdModel)
    {
        data = harness.fakeComplexData(fileVersion);
    }
    auto model = harness.modelFromData(data.get());

    // APOs not specified in metadata so should use zeros for APOs and fall back
    // on non-zero defaults for covariances
    for (int i = 0; i < model->getNumParameters(); i++)
    {
        TEST_ASSERT_EQ(model->getParameterValue(i), 0.);
        TEST_ASSERT_NOT_EQ(model->getParameterCovariance(i, i), 0.);
    }

    // Without any error statistics present, and no APOs, CSM unmodeled error
    // should be zeros
    csm::ImageCoord ic(5000.5, 5000.5);
    std::vector<double> ue0 = model->getUnmodeledError(ic);
    TEST_ASSERT_EQ(ue0.size(), 4);
    TEST_ASSERT_EQ(ue0[0], 0.);
    TEST_ASSERT_EQ(ue0[1], 0.);
    TEST_ASSERT_EQ(ue0[2], 0.);
    TEST_ASSERT_EQ(ue0[3], 0.);

    // Check component APO error source
    addAPOs(data.get(), false /* addComposite */);
    model = harness.modelFromData(data.get());

    // APOs now specified so should have non-zero values
    for (int i = 0; i < model->getNumParameters(); i++)
    {
        if (isMonostatic(model) && (i == MONO_COMPOSITE_RG || i == MONO_COMPOSITE_AZ))
        {
            // The augmented parameters do not come from the APO metadata and will not be populated
            TEST_ASSERT_EQ(model->getParameterValue(i), 0.);
            continue;
        }
        TEST_ASSERT_NOT_EQ(model->getParameterValue(i), 0.);
        TEST_ASSERT_NOT_EQ(model->getParameterCovariance(i, i), 0.);
    }

    // Still no sensor errors populated so should still see all-zero CSM
    // unmodeled error
    ue0 = model->getUnmodeledError(ic);
    TEST_ASSERT_EQ(ue0.size(), 4);
    TEST_ASSERT_EQ(ue0[0], 0.);
    TEST_ASSERT_EQ(ue0[1], 0.);
    TEST_ASSERT_EQ(ue0[2], 0.);
    TEST_ASSERT_EQ(ue0[3], 0.);

    // Check composite APO error source
    if (modelName == siddModel)
    {
        data = harness.fakeDerivedData(fileVersion);
    }
    else if (modelName == sicdModel)
    {
        data = harness.fakeComplexData(fileVersion);
    }
    model = harness.modelFromData(data.get());

    addAPOs(data.get(), true /* addComposite */);
    model = harness.modelFromData(data.get());

    for (int i = 0; i < model->getNumParameters(); i++)
    {
        if (isMonostatic(model) && (i == MONO_COMPOSITE_RG || i == MONO_COMPOSITE_AZ))
        {
            // The augmented parameters do not come from the APO metadata and will not be populated
            TEST_ASSERT_EQ(model->getParameterValue(i), 0.);

            // Composite errors (for monostatic) are put into the covariance matrix
            TEST_ASSERT_GREATER(model->getParameterCovariance(i, i), 0.1);
            continue;
        }

        // APOs now specified so should have non-zero parameter values
        TEST_ASSERT_NOT_EQ(model->getParameterValue(i), 0.);
        // Using composite APO covariances so the parameter covariances will be
        // small but non-zero values
        TEST_ASSERT_LESSER(model->getParameterCovariance(i, i), 1e-6);
    }
}

MODEL_TEST_CASE(testModelState)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();
    std::unique_ptr<csm::Model> unused;

    csm::Isd isd = csm::Isd(filename.string());

    TEST_ASSERT(plugin.canISDBeConvertedToModelState(isd, modelName));
    std::string state = plugin.convertISDToModelState(isd, modelName);

    TEST_ASSERT_EQ(plugin.getModelNameFromModelState(state), modelName);
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName, state));

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromState(state)));

    // Confirm state string matches after round-trip through model
    TEST_ASSERT_EQ(model->getModelState(), state);

    std::unique_ptr<csm::RasterGM> model2(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));
    TEST_ASSERT_EQ(model2->getModelState(), state);

    model2->replaceModelState(state);
    TEST_ASSERT_EQ(model2->getModelState(), state);

    // Confirm that older state strings that do not have various components are
    // still able to construct a valid model

    std::vector<std::string> parts;
    size_t pos = 0;
    for (int part = 0; part < 5; part++)
    {
        auto end = state.find_first_of(" ", pos);
        TEST_ASSERT_NOT_EQ(end, std::string::npos);
        parts.push_back(state.substr(pos, end - pos));
        pos = end + 1;
    }
    parts.push_back(state.substr(pos));

    enum
    {
        TAG = 0,
        VER = 1,
        ADJ_PARAMS = 2,
        IID = 3,
        COV = 4,
        XML = 5
    };

    std::string base = parts[TAG] + " " + parts[VER] + " ";

    // Model tag + VER + SICD xml
    std::string partial_state = base + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Model tag + VER + ADJ_PARAMS + SICD xml
    partial_state = base + parts[ADJ_PARAMS] + " " + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Model tag + VER + IID + SICD xml
    partial_state = base + parts[IID] + " " + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Model tag + VER + COV + SICD xml
    partial_state = base + parts[COV] + " " + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Model tag + VER + ADJ_PARAMS + IID + SICD xml
    partial_state = base + parts[ADJ_PARAMS] + " " + parts[IID] +
            " " + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Model tag + VER + ADJ_PARAMS + COV + SICD xml
    partial_state = base + parts[ADJ_PARAMS] + " " + parts[COV] +
            " " + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Model tag + VER + IID + COV + SICD xml
    partial_state =
            base + parts[IID] + " " + parts[COV] + " " + parts[XML];
    TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                      partial_state));
    unused.reset(plugin.constructModelFromState(partial_state));

    // Test migration path from non-versioned models to VER:2 models.
    // Non-versioned models were always monostatic and used 7 parameters.

    if (model->getNumParameters() == 7)
    {
        // Files without ErrorStatistics metadata always used this fixed covariance
        // matrix
        const std::string v1cov = "COV:10,0,0,0,0,0,0," "0,10,0,0,0,0,0,"
                "0,0,10,0,0,0,0," "0,0,0,0.1,0,0,0," "0,0,0,0,0.1,0,0,"
                "0,0,0,0,0,0.1,0," "0,0,0,0,0,0,0.1,";

        // Model tag + SICD xml
        partial_state = parts[TAG] + " " + v1cov + " " + parts[XML];
        TEST_ASSERT(plugin.canModelBeConstructedFromState(modelName,
                                                        partial_state));
        unused.reset(plugin.constructModelFromState(partial_state));

        // A modified covariance string that should not load into the new model
        const std::string v1cov_mod = "COV:99,0,0,0,0,0,0," "0,10,0,0,0,0,0,"
                "0,0,10,0,0,0,0," "0,0,0,0.1,0,0,0," "0,0,0,0,0.1,0,0,"
                "0,0,0,0,0,0.1,0," "0,0,0,0,0,0,0.1,";

        // Model tag + SICD xml
        partial_state = parts[TAG] + " " + v1cov_mod + " " + parts[XML];
        TEST_THROWS(plugin.constructModelFromState(partial_state));
    }
}

MODEL_TEST_CASE(testAdjParamsState)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    const size_t np = model->getNumParameters();
    TEST_ASSERT(np == 9 || np == 16);

    for (int i = 0; i < np; i++)
        model->setParameterValue(i, 11 * i);
    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model->getParameterValue(i), 11 * i);

    for (int i = 0; i < np; i++)
        for (int j = 0; j < np; j++)
            model->setParameterCovariance(i, j, i * 2.3 + j * 0.11);
    for (int i = 0; i < np; i++)
        for (int j = 0; j < np; j++)
            TEST_ASSERT_EQ(model->getParameterCovariance(i, j),
                           i * 2.3 + j * 0.11);

    for (int i = 0; i < np; i++)
        model->setParameterType(i, csm::param::REAL);
    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model->getParameterType(i), csm::param::REAL);

    for (int i = 0; i < np; i++)
        model->setParameterType(i, csm::param::FIXED);
    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model->getParameterType(i), csm::param::FIXED);

    for (int i = 0; i < np; i++)
        model->setParameterType(i, csm::param::FICTITIOUS);
    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model->getParameterType(i), csm::param::FICTITIOUS);

    for (int i = 0; i < np; i++)
        model->setParameterType(i, csm::param::NONE);
    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model->getParameterType(i), csm::param::NONE);

    // round-trip the model through the state string
    std::unique_ptr<csm::RasterGM> model2(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromState(model->getModelState())));

    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model2->getParameterValue(i), 11 * i);
    for (int i = 0; i < np; i++)
        for (int j = 0; j < np; j++)
            TEST_ASSERT_EQ(model2->getParameterCovariance(i, j),
                           i * 2.3 + j * 0.11);
    for (int i = 0; i < np; i++)
        TEST_ASSERT_EQ(model2->getParameterType(i), csm::param::NONE);
}

// Test imageToGround projections using modified adjustable parameters
MODEL_TEST_CASE(testAdjParams1)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    csm::ImageCoordCovar ic(4000, 4000, 1.5, 0.3, 1.2);
    double height(300);
    double heightCovar(1);
    csm::EcefCoordCovar gc = model->imageToGround(ic, height, heightCovar);

    // Confirm that each parameter is effective
    const size_t np = model->getNumParameters();
    for (int i = 0; i < np; i++)
    {
        double origValue = model->getParameterValue(i);
        double adj = 0.;
        if (np == 9)
            adj = (i < 3) ? 1 : 0.1;
        else
            adj = (0 <= i && i <= 2 || 8 <= i && i <= 10) ? 1 :
                  (3 <= i && i <= 5 || 11 <= i && i <= 13) ? 0.1 :
                  1e-8;
        model->setParameterValue(i, origValue + adj);

        csm::EcefCoordCovar gcAdj =
                model->imageToGround(ic, height, heightCovar);
        TEST_ASSERT_NOT_EQ(gcAdj.x, gc.x);
        TEST_ASSERT_NOT_EQ(gcAdj.y, gc.y);
        TEST_ASSERT_NOT_EQ(gcAdj.z, gc.z);

        model->setParameterValue(i, origValue);
        csm::EcefCoordCovar gcRestored =
                model->imageToGround(ic, height, heightCovar);
        TEST_ASSERT_EQ(gcRestored.x, gc.x);
        TEST_ASSERT_EQ(gcRestored.y, gc.y);
        TEST_ASSERT_EQ(gcRestored.z, gc.z);
        for (int j = 0; j < 9; j++)
            TEST_ASSERT_EQ(gcRestored.covariance[j], gc.covariance[j]);
    }

    // This is part of AdjustableParameters and the sensor model uses it
    // internally.  However, the sensor model does not implement a
    // CorelationModel so we cannot get to it.
    std::vector<size_t> groups;
    if (np == 9)
    {
        groups = {0, 0, 0, 0, 0, 0, 0, 1, 1};
    }
    else if (np == 16)
    {
        groups = {0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1};
    }

    // Confirm that each parameter covariance is effective
    for (int i = 0; i < np; i++)
    {
        for (int j = 0; j < np; j++)
        {
            if (groups[i] != groups[j])
            {
                // Only test covariance values for parameters that belong to
                // the same parameter correlation group
                continue;
            }
            const double origValue = model->getParameterCovariance(i, j);
            const double adj = 0.5;
            model->setParameterCovariance(i, j, origValue + adj);

            csm::EcefCoordCovar gcAdj =
                    model->imageToGround(ic, height, heightCovar);
            TEST_ASSERT_EQ(gcAdj.x, gc.x);
            TEST_ASSERT_EQ(gcAdj.y, gc.y);
            TEST_ASSERT_EQ(gcAdj.z, gc.z);
            for (int k = 0; k < 9; k++)
                TEST_ASSERT_NOT_EQ(gcAdj.covariance[k], gc.covariance[k]);

            model->setParameterCovariance(i, j, origValue);
            csm::EcefCoordCovar gcRestored =
                    model->imageToGround(ic, height, heightCovar);
            TEST_ASSERT_EQ(gcRestored.x, gc.x);
            TEST_ASSERT_EQ(gcRestored.y, gc.y);
            TEST_ASSERT_EQ(gcRestored.z, gc.z);
            for (int k = 0; k < 9; k++)
                TEST_ASSERT_EQ(gcRestored.covariance[k], gc.covariance[k]);
        }
    }
}

// Test groundToImage projections using modified adjustable parameters
MODEL_TEST_CASE(testAdjParams2)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    csm::EcefCoord refPt = model->getReferencePoint();
    csm::EcefCoordCovar gc(
            refPt.x + 100., refPt.y - 200., refPt.z + 300., 3, 1, 0.5, 4, 0.3, 2);
    csm::ImageCoordCovar ic = model->groundToImage(gc);

    const size_t np = model->getNumParameters();
    for (int i = 0; i < np; i++)
    {
        double origValue = model->getParameterValue(i);
        double adj = 0.;
        if (np == 9)
            adj = (i < 3) ? 1 : 0.1;
        else
            adj = (0 <= i && i <= 2 || 8 <= i && i <= 10) ? 1 :
                  (3 <= i && i <= 5 || 11 <= i && i <= 13) ? 0.1 :
                  1e-8;
        model->setParameterValue(i, origValue + adj);

        csm::ImageCoordCovar icAdj = model->groundToImage(gc);
        TEST_ASSERT_NOT_EQ(icAdj.line, ic.line);
        TEST_ASSERT_NOT_EQ(icAdj.samp, ic.samp);

        model->setParameterValue(i, origValue);
        csm::ImageCoordCovar icRestored = model->groundToImage(gc);
        TEST_ASSERT_EQ(icRestored.line, ic.line);
        TEST_ASSERT_EQ(icRestored.samp, ic.samp);
        for (int j = 0; j < 4; j++)
            TEST_ASSERT_EQ(icRestored.covariance[j], ic.covariance[j]);
    }

    // This is part of AdjustableParameters and the sensor model uses it
    // internally.  However, the sensor model does not implement a
    // CorelationModel so we cannot get to it.
    std::vector<size_t> groups;
    if (np == 9)
    {
        groups = {0, 0, 0, 0, 0, 0, 0, 1, 1};
    }
    else if (np == 16)
    {
        groups = {0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1};
    }

    // Confirm that each parameter covariance is effective
    for (int i = 0; i < np; i++)
    {
        for (int j = 0; j < np; j++)
        {
            if (groups[i] != groups[j])
            {
                // Only test covariance values for parameters that belong to
                // the same parameter correlation group
                continue;
            }
            const double origValue = model->getParameterCovariance(i, j);
            const double adj = 0.5;
            model->setParameterCovariance(i, j, origValue + adj);

            csm::ImageCoordCovar icAdj = model->groundToImage(gc);
            TEST_ASSERT_EQ(icAdj.line, ic.line);
            TEST_ASSERT_EQ(icAdj.samp, ic.samp);
            for (int k = 0; k < 4; k++)
                TEST_ASSERT_NOT_EQ(icAdj.covariance[k], ic.covariance[k]);

            model->setParameterCovariance(i, j, origValue);
            csm::ImageCoordCovar icRestored = model->groundToImage(gc);
            TEST_ASSERT_EQ(icRestored.line, ic.line);
            TEST_ASSERT_EQ(icRestored.samp, ic.samp);
            for (int k = 0; k < 4; k++)
                TEST_ASSERT_EQ(icRestored.covariance[k], ic.covariance[k]);
        }
    }
}

MODEL_TEST_CASE(testImageToGroundClosure)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    csm::ImageCoord ul = model->getImageStart();
    csm::ImageVector size = model->getImageSize();

    std::default_random_engine rng(654321);
    std::uniform_real_distribution<double> line(ul.line, ul.line + size.line);
    std::uniform_real_distribution<double> samp(ul.samp, ul.samp + size.samp);
    std::uniform_real_distribution<double> height(-500, 500);

    for (size_t ii = 0; ii < 1000; ii++)
    {
        const double desired = 0.001;
        double achieved_i2g, achieved_g2i;

        /* imageToGround->groundToImage on a random image coordinate with random
         * height should return a matching image coordinate to what was input.
         *
         * This might be true across the entire image for a reasonable set of
         * heights, but this is not guaranteed by the sensor model.  Some image
         * coordinates may fall out of the imaged area, have no valid projection
         * solution, and the corresponding pixels are not populated.  There is
         * no CSM method to expose the valid image polygon so this cannot be
         * checked independently of exceptions being thrown from the projection
         * functions.
         *
         * Failure of i2g or g2i to return a value on a new image will have to
         * be checked manually to determine if the point should have succeeded
         * or not.
         */
        csm::ImageCoord ic(line(rng), samp(rng));
        double coord_height = height(rng);
        auto groundPt = model->imageToGround(ic, coord_height, desired, &achieved_i2g);
        auto icRoundTrip = model->groundToImage(groundPt, desired, &achieved_g2i);

        if (achieved_g2i == 0.)
            auto icRoundTrip2 = model->groundToImage(groundPt, desired, &achieved_g2i);

        csm::ImageCoord ic2(ic.line + 1., ic.samp + 1.);
        auto groundPt2 = model->imageToGround(ic2, coord_height, desired);

        TEST_ASSERT_LESSER_EQ(achieved_g2i, desired);
        TEST_ASSERT_LESSER_EQ(achieved_i2g, desired);

        const double approx_ss = std::sqrt((math::square(groundPt.x - groundPt2.x) +
                math::square(groundPt.y - groundPt2.y) + math::square(groundPt.z - groundPt2.z)) / 2.);

        const double achieved_m = std::max(achieved_g2i, achieved_i2g);
        const double achieved_pix = std::max(1e-6, achieved_m / approx_ss);

        TEST_ASSERT_ALMOST_EQ_EPS(ic.line, icRoundTrip.line, achieved_pix);
        TEST_ASSERT_ALMOST_EQ_EPS(ic.samp, icRoundTrip.samp, achieved_pix);
    }
}

MODEL_TEST_CASE(testErrorPropClosure)
{
    // This test is inspired by one found in the GSET software
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    // Sensor covariance must be zeroed out
    const size_t np = model->getNumParameters();
    for (size_t i1 = 0; i1 < np; i1++)
    {
        for (size_t i2 = 0; i2 < np; i2++)
        {
            model->setParameterCovariance(i1, i2, 0.);
        }
    }

    csm::ImageCoordCovar ic(100., 100., 2., 0.12, 1.5);
    csm::EcefCoordCovar gc = model->imageToGround(ic, 75., 100.);
    csm::ImageCoordCovar ic2 = model->groundToImage(gc);

    MatrixMxN<2, 2> icCovar(ic.covariance);
    MatrixMxN<2, 2> unmodeled(model->getUnmodeledError(ic));
    MatrixMxN<2, 2> ic2Covar(ic2.covariance);
    MatrixMxN<2, 2> withoutUnmodeled = ic2Covar - unmodeled - unmodeled;

    constexpr double tol = 1e-6;

    TEST_ASSERT_ALMOST_EQ_EPS(ic.line, ic2.line, tol);
    TEST_ASSERT_ALMOST_EQ_EPS(ic.samp, ic2.samp, tol);
    TEST_ASSERT_ALMOST_EQ_EPS(withoutUnmodeled(0, 1), icCovar(0, 1), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(withoutUnmodeled(0, 0), icCovar(0, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(withoutUnmodeled(1, 0), icCovar(1, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(withoutUnmodeled(1, 1), icCovar(1, 1), tol);
}

MODEL_TEST_CASE(testG2IErrorPropConsistency)
{
    // This test is inspired by one found in the GSET software
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    csm::EcefCoord refPt = model->getReferencePoint();
    csm::EcefCoordCovar gp;
    gp.x = refPt.x;
    gp.y = refPt.y;
    gp.z = refPt.z;
    gp.covariance[0] = 3.5089483620702071675623301e+02;
    gp.covariance[1] = -3.6336253267048226689439616e+02;
    gp.covariance[2] = 3.8943399459752362190556596e+02;
    gp.covariance[3] = -3.6336253267048226689439616e+02;
    gp.covariance[4] = 3.7826290269986213843367295e+02;
    gp.covariance[5] = -4.0496109366748652291789767e+02;
    gp.covariance[6] = 3.8943399459752362190556596e+02;
    gp.covariance[7] = -4.0496109366748652291789767e+02;
    gp.covariance[8] = 4.3587136886444790206951438e+02;

    csm::ImageCoordCovar ic = model->groundToImage(gp);
    MatrixMxN<2, 2> modelCovar(ic.covariance);

    MatrixMxN<2, 2> ue(model->getUnmodeledError(ic));

    const size_t np = model->getNumParameters();

    math::linear::Matrix2D<double> C_sensor(np, np, model->getCovarianceMatrix());

    math::linear::Matrix2D<double> J_is(2, np);
    auto csp = model->computeAllSensorPartials(gp);
    for (size_t ii = 0; ii < np; ii++)
    {
        J_is(0, ii) = csp[ii].first;
        J_is(1, ii) = csp[ii].second;
    }

    MatrixMxN<2, 3> J_ig(model->computeGroundPartials(gp));

    auto prod1 = J_is * C_sensor * J_is.transpose();
    auto prod2 = J_ig * MatrixMxN<3, 3>(gp.covariance) * J_ig.transpose();

    auto sum = prod1 + prod2 + ue;

    const double tol = 1e-6;
    TEST_ASSERT_ALMOST_EQ_EPS(sum(0, 0), modelCovar(0, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(sum(0, 1), modelCovar(0, 1), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(sum(1, 0), modelCovar(1, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(sum(1, 1), modelCovar(1, 1), tol);
}

MODEL_TEST_CASE(testI2GErrorPropConsistency)
{
    // This test is inspired by one found in the GSET software
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));
    const size_t np = model->getNumParameters();

    csm::ImageCoordCovar ic(0, 0);
    ic.covariance[0] = 0.510469;
    ic.covariance[1] = 0.0767005;
    ic.covariance[2] = 0.0767005;
    ic.covariance[3] = 1.15246;

    const double height = -100.;
    const double heightVar = 6.25;
    csm::EcefCoordCovar gp = model->imageToGround(ic, height, heightVar);

    MatrixMxN<2, 2> ue(model->getUnmodeledError(ic));

    for (size_t i1 = 0; i1 < np; i1++)
    {
        for (size_t i2 = i1 + 1; i2 < np; i2++)
        {
            double var1 = model->getParameterCovariance(i1, i1);
            double var2 = model->getParameterCovariance(i2, i2);
            if (model->getParameterCovariance(i1, i2) == 0.)
            {
                model->setParameterCovariance(i1, i2, var1 * var2 * 0.000001);
                model->setParameterCovariance(i2, i1, var1 * var2 * 0.000001);
            }
        }
    }

    math::linear::Matrix2D<double> C_sensor(np, np, model->getCovarianceMatrix());

    math::linear::Matrix2D<double> J_is(2, np);
    auto csp = model->computeAllSensorPartials(gp);
    for (size_t ii = 0; ii < np; ii++)
    {
        J_is(0, ii) = csp[ii].first;
        J_is(1, ii) = csp[ii].second;
    }

    MatrixMxN<2, 3> J_ig(model->computeGroundPartials(gp));

    math::linear::Matrix2D<double> sigma(3+np, 3+np);
    sigma(0,0) = ic.covariance[0] + ue(0, 0);
    sigma(0,1) = ic.covariance[1] + ue(0, 1);
    sigma(1,0) = ic.covariance[2] + ue(1, 0);
    sigma(1,1) = ic.covariance[3] + ue(1, 1);
    sigma(2,2) = heightVar;

    for (int ii = 0; ii < np; ii++)
    {
        for (int jj = 0; jj < np; jj++)
        {
            sigma(3+ii, 3+jj) = C_sensor(ii, jj);
        }
    }

    const double a = scene::WGS84EllipsoidModel::EQUATORIAL_RADIUS_METERS;
    const double b = scene::WGS84EllipsoidModel::POLAR_RADIUS_METERS;
    math::linear::Matrix2D<double> A(3, 3+np);
    A(0, 0) = 1;
    A(1, 1) = 1;
    A(2, 2) = -2.0 * ((math::square(gp.x) + math::square(gp.y)) /
                          math::cube(a + height) +
                  math::square(gp.z) / math::cube(b + height));
    for (int ii = 0; ii < 2; ii++)
    {
        for (int jj = 0; jj < np; jj++)
        {
            A(ii, 3 + jj) = J_is(ii, jj);
        }
    }

    MatrixMxN<3, 3> B;
    B.addInPlace(J_ig);
    B(2, 0) = 2 * gp.x / math::square(a + height);
    B(2, 1) = 2 * gp.y / math::square(a + height);
    B(2, 2) = 2 * gp.z / math::square(b + height);

    auto inner_ = A * sigma * A.transpose();
    MatrixMxN<3, 3> inner(inner_.get());

    auto approx = math::linear::inverse(B.transpose()*math::linear::inverse(inner)*B);

    const double tol = 0.3;
    TEST_ASSERT_ALMOST_EQ_EPS(approx(0, 0), gp.covar2d(0, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(0, 1), gp.covar2d(0, 1), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(0, 2), gp.covar2d(0, 2), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(1, 0), gp.covar2d(1, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(1, 1), gp.covar2d(1, 1), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(1, 2), gp.covar2d(1, 2), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(2, 0), gp.covar2d(2, 0), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(2, 1), gp.covar2d(2, 1), tol);
    TEST_ASSERT_ALMOST_EQ_EPS(approx(2, 2), gp.covar2d(2, 2), tol);
}

MODEL_TEST_CASE(testImageIdentifier)
{
    TestHarness& harness = TestHarness::getInstance();
    const auto filename = harness.find(modelName, fileName);
    const csm::Plugin& plugin = harness.plugin();

    csm::Isd isd = csm::Isd(filename.string());

    std::unique_ptr<csm::RasterGM> model(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromISD(isd, modelName)));

    model->setImageIdentifier("test identifier");
    TEST_ASSERT_EQ(model->getImageIdentifier(), "test identifier");

    std::unique_ptr<csm::RasterGM> model2(reinterpret_cast<csm::RasterGM*>(
            plugin.constructModelFromState(model->getModelState())));
    TEST_ASSERT_EQ(model2->getImageIdentifier(), "test identifier");
}

TEST_MAIN(
    TEST_CHECK(testPluginParams);
    TEST_CHECK(testIID1FormatCheck);

    TEST_CHECK(testImageIndexMapping);

    TEST_CHECK_MODEL(testFromFilenameISD, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testFromFilenameISD, sicdModel, "cropped_sicd_120.nitf");

    TEST_CHECK_MODEL(testFromNitf21ISD, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testFromNitf21ISD, sicdModel, "cropped_sicd_120.nitf");

    TEST_CHECK_MODEL(testModelState, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testModelState, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testModelState, sicdModel, "example-sicd-1.5.xml");

    TEST_CHECK_MODEL(testErrorStatistics1, siddModel, "3.0.0");
    TEST_CHECK_MODEL(testErrorStatistics1, sicdModel, "1.3.0");

    TEST_CHECK_MODEL(testErrorStatistics2, siddModel, "3.0.0");
    TEST_CHECK_MODEL(testErrorStatistics2, sicdModel, "1.3.0");

    //TEST_CHECK_MODEL(testAPOs, siddModel, "3.0.0");  // APOs not available in 3.0.0
    TEST_CHECK_MODEL(testAPOs, sicdModel, "1.4.0");

    TEST_CHECK_MODEL(testAdjParamsState, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testAdjParamsState, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testAdjParamsState, sicdModel, "example-sicd-1.5.xml");

    TEST_CHECK_MODEL(testAdjParams1, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testAdjParams1, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testAdjParams1, sicdModel, "example-sicd-1.5.xml");

    TEST_CHECK_MODEL(testAdjParams2, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testAdjParams2, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testAdjParams2, sicdModel, "example-sicd-1.5.xml");

    TEST_CHECK_MODEL(testImageToGroundClosure, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testImageToGroundClosure, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testImageToGroundClosure, sicdModel, "example-sicd-1.5.xml");

    TEST_CHECK_MODEL(testErrorPropClosure, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.5.xml");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.5-noapo-composite.xml");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.5-noapo-component.xml");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.5-apo-composite.xml");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.5-apo-component.xml");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.3.0-errs-noapo-composite.xml");
    TEST_CHECK_MODEL(testErrorPropClosure, sicdModel, "example-sicd-1.3.0-errs-noapo-component.xml");

    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.5.xml");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.5-noapo-composite.xml");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.5-noapo-component.xml");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.5-apo-composite.xml");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.5-apo-component.xml");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.3.0-errs-noapo-composite.xml");
    TEST_CHECK_MODEL(testG2IErrorPropConsistency, sicdModel, "example-sicd-1.3.0-errs-noapo-component.xml");

    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "cropped_sicd_120.nitf");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.5.xml");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.5-noapo-composite.xml");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.5-noapo-component.xml");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.5-apo-composite.xml");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.5-apo-component.xml");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.3.0-errs-noapo-composite.xml");
    TEST_CHECK_MODEL(testI2GErrorPropConsistency, sicdModel, "example-sicd-1.3.0-errs-noapo-component.xml");

    TEST_CHECK_MODEL(testImageIdentifier, siddModel, "cropped_sidd.nitf");
    TEST_CHECK_MODEL(testImageIdentifier, sicdModel, "cropped_sicd_120.nitf");
    )
