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
#ifndef SIX_six_ErrorStatistics_h_INCLUDED_
#define SIX_six_ErrorStatistics_h_INCLUDED_

#include <assert.h>

#include <std/optional>

#include <mem/ScopedCopyablePtr.h>

#include "six/Types.h"
#include "six/Init.h"
#include "six/Parameter.h"
#include "six/ParameterCollection.h"
#include "six/XsElement.h"
#include "six/Exports.h"

namespace six
{

/*!
 *  \struct CorrCoefs
 *  \brief CorrCoefs
 *
 *  Correlation coefficient parameters.  This object is shared
 *  between SICD and SIDD
 */
struct SIX_SIX_API CorrCoefs
{
    CorrCoefs() = default;

    // From Bill: "Volume 3: States if correlation coefficients omitted then set to 0."
    double p1p2 = 0.0;
    double p1p3 = 0.0;
    double p1v1 = 0.0;
    double p1v2 = 0.0;
    double p1v3 = 0.0;
    double p2p3 = 0.0;
    double p2v1 = 0.0;
    double p2v2 = 0.0;
    double p2v3 = 0.0;
    double p3v1 = 0.0;
    double p3v2 = 0.0;
    double p3v3 = 0.0;
    double v1v2 = 0.0;
    double v1v3 = 0.0;
    double v2v3 = 0.0;

    //! Equality operators
    bool operator==(const CorrCoefs& rhs) const;
    bool operator!=(const CorrCoefs& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct PosVelError
 *  \brief SICD/SIDD PosVelErr
 *
 *
 *  Position and velocity error statistics for the
 *  radar platform.  Name is altered to match API conventions
 */
struct SIX_SIX_API PosVelError
{
    //!  CorrCoefs are nullptr, since optional
    PosVelError() = default;

    //! Coordinate frame used for expressing P,V error statistics
    FrameType frame;

    double p1 = 0.0;
    double p2 = 0.0;
    double p3 = 0.0;
    double v1 = 0.0;
    double v2 = 0.0;
    double v3 = 0.0;

    //! Optional
    mem::ScopedCopyablePtr<CorrCoefs> corrCoefs;

    //! Can be none, make sure to set this undefined()
    DecorrType positionDecorr = Init::undefined<DecorrType>();

    //! Equality operators
    bool operator==(const PosVelError& rhs) const;
    bool operator!=(const PosVelError& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct BistaticPosVelError
 *  \brief SICD PosVelErr for bistatic images
 */
struct SIX_SIX_API BistaticPosVelError
{
    /*!
     *  Coordinate frame used for TxAPC P,V error statistics. For an RIC frame,
     *  RIC to ECEF defined at SCP COA time.
     */
    FrameType txFrame;

    //!  TxAPC position & velocity error covariance matrix
    math::linear::MatrixMxN<6,6> txPVCov;

    /*!
     *  Coordinate frame used for RcvAPC P,V errors statistics. For an RIC
     *  frame, RIC to ECEF defined at SCP COA time.
     */
    FrameType rcvFrame;

    //!  RcvAPC position & velocity error covariance matrix
    math::linear::MatrixMxN<6,6> rcvPVCov;

    //!  Tx PV error/ Rcv PV error cross covariance matrix
    math::linear::MatrixMxN<6,6> txRcvPVXCov;

    //! Equality operators
    bool operator==(const BistaticPosVelError& rhs) const
    {
        return (txFrame == rhs.txFrame && txPVCov == rhs.txPVCov &&
                rcvFrame == rhs.rcvFrame && rcvPVCov == rhs.rcvPVCov &&
                txRcvPVXCov == rhs.txRcvPVXCov);
    }
    bool operator!=(const BistaticPosVelError& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct RadarSensor
 *  \brief (Optional) RadarSensor parameter
 *
 *
 *  Radar sensor error statistics.
 */
struct SIX_SIX_API RadarSensor
{
    /*!
     *  Range bias error standard deviation.
     *  Range bias at zero range
     */
    double rangeBias = 0.0; // From Bill: "... all of those values can be safely set to 0."

    /*!
     *  (Optional) Payload clock frequency scale factor
     *  standard deviation.
     */
    double clockFreqSF = 0.0; // From Bill: "Volume 3: States if ClockFreqSF is omitted then set to 0."

    /*!
     * (Optional) Transmit frequency scale factor
     *  standard deviation.
     */
    double transmitFreqSF = Init::undefined<double>(); // Set to undefined so that it skips population instead of setting to 0

    /*!
     *  (Optional) Range bias decorrelated rate
     *
     */
    DecorrType rangeBiasDecorr = Init::undefined<DecorrType>();

    RadarSensor() = default;

    //! Equality operator
    bool operator==(const RadarSensor& rhs) const
    {
        return (rangeBias == rhs.rangeBias && clockFreqSF == rhs.clockFreqSF &&
            transmitFreqSF == rhs.transmitFreqSF && rangeBiasDecorr == rhs.rangeBiasDecorr);
    }
    bool operator!=(const RadarSensor& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct TxRcvTimeFreqDecorr
 *  \brief (Optional) Decorrelation parameters for bistatic images
 */
struct SIX_SIX_API TxRcvTimeFreqDecorr
{
    //!  Transmit time error (\Delta tx(t)) decorrelation parameters
    DecorrType txTimeDecorr;

    //!  Transmit clock frequency error SF (f_Clk_X_SF) decorrelation parameters
    DecorrType txClockFreqDecorr;

    //!  Receive time error (\Delta tr(t)) decorrelation parameters
    DecorrType rcvTimeDecorr;

    //!  Receive clock frequency error SF (f_Clk_R_SF) decorrelation parameters
    DecorrType rcvClockFreqDecorr;

    //! Equality operator
    bool operator==(const TxRcvTimeFreqDecorr& rhs) const
    {
        return (txTimeDecorr == rhs.txTimeDecorr &&
                txClockFreqDecorr == rhs.txClockFreqDecorr &&
                rcvTimeDecorr == rhs.rcvTimeDecorr &&
                rcvClockFreqDecorr == rhs.rcvClockFreqDecorr);
    }
    bool operator!=(const TxRcvTimeFreqDecorr& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct BistaticRadarSensor
 *  \brief (Optional) RadarSensor for bistatic images
 */
struct SIX_SIX_API BistaticRadarSensor
{
    //!  Transmit & receive timing error covariance matrix
    math::linear::MatrixMxN<4,4> txRcvTimeFreq;

    //! Optional
    mem::ScopedCopyablePtr<TxRcvTimeFreqDecorr> txRcvTimeFreqDecorr;

    //! Equality operator
    bool operator==(const BistaticRadarSensor& rhs) const
    {
        return (txRcvTimeFreq == rhs.txRcvTimeFreq &&
                txRcvTimeFreqDecorr == rhs.txRcvTimeFreqDecorr);
    }
    bool operator!=(const BistaticRadarSensor& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct TropoError
 *  \brief (Optional) Troposphere delay error statistics
 *
 *  Contains troposphere delay error statistics
 */
struct SIX_SIX_API TropoError
{
    /*!
     *  (Optional) Troposphere two-way delay error for normal
     *  incidence standard deviation.  Expressed as a
     *  two-range error
     */
    double tropoRangeVertical = 0.0; // From Bill: "... all of those values can be safely set to 0."

    /*!
     *  (Optional) Troposphere two-way delay error for SCP COA
     *  incidence angle standard deviation.  Expressed
     *  as a two-way range error
     */
    double tropoRangeSlant = 0.0; // From Bill: "... all of those values can be safely set to 0."

    /*!
     *  (Optional)
     *
     */
    DecorrType tropoRangeDecorr = Init::undefined<DecorrType>();

    TropoError() = default;

    bool operator==(const TropoError& rhs) const
    {
        return (tropoRangeVertical == rhs.tropoRangeVertical && tropoRangeSlant == rhs.tropoRangeSlant &&
            tropoRangeDecorr == rhs.tropoRangeDecorr);
    }

    bool operator!=(const TropoError& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct IonoError
 *  \brief (Optional) Ionosphere delay error statistics
 *
 *  Contains Ionosphere delay error statistics
 */
struct SIX_SIX_API IonoError
{
    /*!
     *  (Optional) Ionosphere two-way delay error for normal
     *  incidence standard deviation.  Expressed as a
     *  two-way range error
     */
    double ionoRangeVertical = 0.0; // From Bill: "... all of those values can be safely set to 0."

    /*!
     *  (Optional) Ionosphere two-way delay rate of change
     *  error for normal incidence standard deviation.
     *  Expressed as a two-way range error
     */
    double ionoRangeRateVertical = 0.0; // From Bill: "... all of those values can be safely set to 0."

    /*!
     *  Ionosphere range error and range rate error correlation
     *  coefficient.
     *
     */
    double ionoRgRgRateCC = 0.0; // From Bill: "... all of those values can be safely set to 0."

    /*!
     *  Ionosphere range error decorrelation ratio
     */
    DecorrType ionoRangeVertDecorr = Init::undefined<DecorrType>();

    IonoError() = default;

    //! Equality operator
    bool operator==(const IonoError& rhs) const
    {
        return (ionoRangeRateVertical == rhs.ionoRangeRateVertical && ionoRangeVertical == ionoRangeVertical &&
            ionoRgRgRateCC == rhs.ionoRgRgRateCC && ionoRangeVertDecorr == rhs.ionoRangeVertDecorr);
    }

    bool operator!=(const IonoError& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct AtmosphericError
 *  \brief (Optional) Atmospheric delay compensation error statistics
 */
struct SIX_SIX_API AtmosphericError
{
    //!  Atmospheric delay error on transmit standard deviation
    double txSCP;

    //!  Atmospheric delay error on receive standard deviation
    double rcvSCP;

    /*!
     *  Transmit atmospheric delay error / Receive atmospheric delay error
     *  correlation coefficient
     */
    double txRcvCC;

    bool operator==(const AtmosphericError& rhs) const
    {
        return (txSCP == rhs.txSCP && rcvSCP == rhs.rcvSCP &&
            txRcvCC == rhs.txRcvCC);
    }
    bool operator!=(const AtmosphericError& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct Unmodeled
 *  \brief (Optional) Unmodeled error statistics
 *
 *  Contains Unmodeled error statistics
 */
struct SIX_SIX_API Unmodeled final
{
    XsElement<double> Xrow{ "Xrow" };
    XsElement<double> Ycol{ "Ycol" };
    XsElement<double> XrowYcol{ "XrowYcol" };

    struct Decorr final
    {
        struct Xrow_Ycol final
        {
            XsElement<double> corrCoefZero{ "CorrCoefZero" };
            XsElement<double> decorrRate{ "DecorrRate" };
        };
        XsElement<Xrow_Ycol> Xrow{ "Xrow" };
        XsElement<Xrow_Ycol> Ycol{ "Ycol" };
    };
    XsElement_minOccurs0<Decorr> unmodeledDecorr{ "UnmodeledDecorr" };
};
inline bool operator==(const Unmodeled::Decorr& lhs, const Unmodeled::Decorr& rhs)
{
    auto&& lhs_Xrow = value(lhs.Xrow);
    auto&& rhs_Xrow = value(rhs.Xrow);
    auto&& lhs_Ycol = value(lhs.Ycol);
    auto&& rhs_Ycol = value(rhs.Ycol);
    return (lhs_Xrow.corrCoefZero == rhs_Xrow.corrCoefZero)
        && (lhs_Xrow.decorrRate == rhs_Xrow.decorrRate)
        && (lhs_Ycol.corrCoefZero == rhs_Ycol.corrCoefZero)
        && (lhs_Ycol.decorrRate == rhs_Ycol.decorrRate)
        ;
}
inline bool operator!=(const Unmodeled::Decorr& lhs, const Unmodeled::Decorr& rhs)
{
    return !(lhs == rhs);
}
inline bool operator==(const Unmodeled& lhs, const Unmodeled& rhs)
{
    return (lhs.Xrow == rhs.Xrow)
        && (lhs.Ycol == rhs.Ycol)
        && (lhs.XrowYcol == rhs.XrowYcol)
        && (lhs.unmodeledDecorr == rhs.unmodeledDecorr)
        ;
}
inline bool operator!=(const Unmodeled& lhs, const Unmodeled& rhs)
{
    return !(lhs == rhs);
}

/*!
 *  \struct Components
 *  \brief (Optional) SICD/SIDD error components
 *
 *  (Optional) Error statistics by components.  All children are
 *  optional and thus, not initialized by the constructor
 */
struct SIX_SIX_API Components
{
    Components() = default;

    mem::ScopedCopyablePtr<PosVelError> posVelError;
    mem::ScopedCopyablePtr<RadarSensor> radarSensor;
    mem::ScopedCopyablePtr<TropoError> tropoError;
    mem::ScopedCopyablePtr<IonoError> ionoError;

    //! Equality operator
    bool operator==(const Components& rhs) const
    {
        return (posVelError == rhs.posVelError && radarSensor == rhs.radarSensor &&
            tropoError == rhs.tropoError && ionoError == rhs.ionoError);
    }
    bool operator!=(const Components& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct BistaticComponents
 *  \brief (Optional) SICD bistatic error components
 *
 *  (Optional) Error statistics by components for bistatic images.
 */
struct SIX_SIX_API BistaticComponents
{
    BistaticComponents() = default;

    BistaticPosVelError posVelError;
    BistaticRadarSensor radarSensor;
    AtmosphericError atmosphericError;

    //! Equality operator
    bool operator==(const BistaticComponents& rhs) const
    {
        return (posVelError == rhs.posVelError && radarSensor == rhs.radarSensor &&
            atmosphericError == rhs.atmosphericError);
    }
    bool operator!=(const BistaticComponents& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct CompositeSCP
 *  \brief SICD/SIDD CompositeSCP representation
 *
 *  Composite error statistics estimated at the scene center point
 *  Choose SCP type ROW_COL or RG_AZ
 *
 *  This object takes a shortcut.  Instead of providing two mutually
 *  exclusive sub-structures, one for RgAzErr and one for RowColErr,
 *  it provides one generalized alternative.  In the case where
 *  the data is defined as row/col, the values are written appropriately
 *  as RowColErr/Row, RowColErr/Col and RowColErr/RowCol.  In the case
 *  where they represent RgAz, we get RgAzErr/Rg RgAzErr/Az and RgAzErr/RgAz
 *  This only applies for SICD 0.4 and 0.5 - with SICD 1.0, this is always
 *  RG_AZ.
 *
 */
struct SIX_SIX_API CompositeSCP
{
    //!  Types
    enum SCPType
    {
        ROW_COL, RG_AZ
    };

    //!  Constructor
    CompositeSCP() = default;
    CompositeSCP(SCPType scpTypeIn) :
        scpType(scpTypeIn)
    {
    }

    SCPType scpType = RG_AZ;

    //!  SICD/SIDD Rg or Row, depending on scpType
    double xErr = 0.0;

    //!  SICD/SIDD Az or Col, depending on scpType
    double yErr = 0.0;

    //!  SICD/SIDD RowCol or RgAz depending on scpType
    double xyErr = 0.0;

    //! Equality operators
    bool operator==(const CompositeSCP& rhs) const
    {
        return (xErr == rhs.xErr && yErr == rhs.yErr &&
            xyErr == rhs.xyErr && scpType == rhs.scpType);
    }
    bool operator!=(const CompositeSCP& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct BistaticCompositeSCP
 *  \brief SICD BistaticCompositeSCP representation
 */
struct SIX_SIX_API BistaticCompositeSCP
{
    //! Average range error (\Delta R_Avg) standard deviation (m)
    double rAvg = 0.0;

    //! Average range rate error (\Delta Rdot_Avg) standard deviation (m/s)
    double rdotAvg = 0.0;

    //! Average range error and average range rate error correlation coefficient
    double rAvgRdotAvg = 0.0;

    //! Equality operators
    bool operator==(const BistaticCompositeSCP& rhs) const
    {
        return (rAvg == rhs.rAvg &&
                rdotAvg == rhs.rdotAvg &&
                rAvgRdotAvg == rhs.rAvgRdotAvg);
    }
    bool operator!=(const BistaticCompositeSCP& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct AdjustableParameterOffsets
 *  \param SICD AdjustableParameterOffsets block
 *
 *  Adjustable Parameter Offsets that may be included for a MONOSTATIC image.
 *  See SICD Vol 3 Image Projections DD.
 */
struct SIX_SIX_API AdjustableParameterOffsets
{
    //!  ARP Position offset at t = t_COA_SCP in ECEF coordinates (m)
    Vector3 arpPosSCPCOA;

    /*!
     *  ARP Velocity offset in ECEF coordinates that is constant for the image
     *  (m/sec)
     */
    Vector3 arpVel;

    //!  Transmit time offset. Assumed constant for the collect. (sec)
    double txTimeSCPCOA;

    //!  Receive time offset. Assumed constant for the collect. (sec)
    double rcvTimeSCPCOA;

    //!  (Optional) APO Error Covariance matrix for the set of monostatic APOs
    mem::ScopedCopyablePtr<math::linear::MatrixMxN<8,8>> apoError;

    /*!
     *  (Optional) Composite projection error statistics for the SCP pixel
     *  projected the SCP ETP using the provided APOs
     */
    mem::ScopedCopyablePtr<CompositeSCP> compositeSCP;

    //! Equality operators
    bool operator==(const AdjustableParameterOffsets& rhs) const
    {
        return (arpPosSCPCOA == rhs.arpPosSCPCOA &&
                arpVel == rhs.arpVel &&
                txTimeSCPCOA == rhs.txTimeSCPCOA &&
                rcvTimeSCPCOA == rhs.rcvTimeSCPCOA &&
                apoError == rhs.apoError &&
                compositeSCP == rhs.compositeSCP);
    }
    bool operator!=(const AdjustableParameterOffsets& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct BistaticAjustableParameterType
 *  \brief SICD bistatic APO representation
 */
struct SIX_SIX_API BistaticAjustableParameterType
{
    //!  APC Position offset at t = t_COA_SCP in ECEF coordinates (m)
    Vector3 apcPosSCPCOA;

    /*!
     *  APC Velocity offset in ECEF coordinates that is constant for the image
     *  (m/sec)
     */
    Vector3 apcVel;

    //!  Transmit/receive time offset. Assumed constant for the collect. (sec)
    double timeSCPCOA;

    /*!
     *  Transmit payload control clock frequency offset expressed as a scale
     *  factor
     */
    double clockFreqSF;

    //! Equality operators
    bool operator==(const BistaticAjustableParameterType& rhs) const
    {
        return (apcPosSCPCOA == rhs.apcPosSCPCOA &&
                apcVel == rhs.apcVel &&
                timeSCPCOA == rhs.timeSCPCOA &&
                clockFreqSF == rhs.clockFreqSF);
    }
    bool operator!=(const BistaticAjustableParameterType& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct BistaticAdjustableParameterOffsets
 *  \param SICD BistaticAdjustableParameterOffsets block
 *
 *  Adjustable Parameter Offsets that may be included for a BISTATIC image. See
 *  SICD Vol 3 Image Projections DD.
 */
struct SIX_SIX_API BistaticAdjustableParameterOffsets
{
    //!  Transmit / Illuminator platform Adjustable Parameter Offsets
    BistaticAjustableParameterType txPlatform;

    //!  Receive / Collector platform Adjustable Parameter Offsets
    BistaticAjustableParameterType rcvPlatform;

    //!  (Optional) APO Error Covariance matrix for the set of monostatic APOs
    mem::ScopedCopyablePtr<math::linear::MatrixMxN<16,16>> apoError;

    /*!
     *  (Optional) Composite projection error statistics for the SCP pixel
     *  projected the SCP ETP using the provided APOs
     */
    mem::ScopedCopyablePtr<BistaticCompositeSCP> bistaticCompositeSCP;

    //! Equality operators
    bool operator==(const BistaticAdjustableParameterOffsets& rhs) const
    {
        return (txPlatform == rhs.txPlatform &&
                rcvPlatform == rhs.rcvPlatform &&
                apoError == rhs.apoError &&
                bistaticCompositeSCP == rhs.bistaticCompositeSCP);
    }
    bool operator!=(const BistaticAdjustableParameterOffsets& rhs) const
    {
        return !(*this == rhs);
    }
};

/*!
 *  \struct ErrorStatistics
 *  \param SICD/SIDD ErrorStatistics block
 *
 *  Parameters needed for computing error statistics.
 *
 */
struct SIX_SIX_API ErrorStatistics
{
    /*!
     *  (Optional) Composite error statistics estimated at the scene
     *  center point for a Monostatic image. Errors in the SCP COA slant
     *  plane.
     */
    mem::ScopedCopyablePtr<CompositeSCP> compositeSCP;

    /*!
     *  (Optional) Composite projection error statistics for
     *  the SCP for a Bistatic image
     */
    mem::ScopedCopyablePtr<BistaticCompositeSCP> bistaticCompositeSCP;

    /*!
     *  (Optional) Error statistics for the primary components of image
     *  projection error for MONOSTATIC images.
     *
     */
    mem::ScopedCopyablePtr<Components> components;

    /*!
     *  (Optional) Error statistics for the primary components of image
     *  projection error for BISTATIC images.
     */
    mem::ScopedCopyablePtr<BistaticComponents> bistaticComponents;

    /*!
     *  (Optional) Unmodeled
     *
     */
    XsElement_minOccurs0<Unmodeled> unmodeled{ "Unmodeled" };

    /*!
     *  Additional parameters
     *  Note, this is Parms in SICD, but we want a consistent API
     */
    ParameterCollection additionalParameters;

    /*!
     *  (Optional) Adjustable Parameter Offsets that may be included for a
     *  MONOSTATIC image. See SICD Vol 3 Image Projections DD.
     */
    mem::ScopedCopyablePtr<AdjustableParameterOffsets> adjustableParameterOffsets;

    /*!
     *  (Optional) Adjustable Parameter Offsets that may be included for a
     *  BISTATIC image.  See SICD Vol 3 Image Projections DD.
     */
    mem::ScopedCopyablePtr<BistaticAdjustableParameterOffsets> bistaticAdjustableParameterOffsets;

    //! Equality operators
    bool operator==(const ErrorStatistics& rhs) const
    {
        return (compositeSCP == rhs.compositeSCP)
            && (components == rhs.components)
            && (additionalParameters == rhs.additionalParameters)
            && (unmodeled == rhs.unmodeled)
            ;
    }
    bool operator!=(const ErrorStatistics& rhs) const
    {
        return !(*this == rhs);
    }
};
}

#endif // SIX_six_ErrorStatistics_h_INCLUDED_
