/* =========================================================================
 * This file is part of scene-c++
 * =========================================================================
 *
 * (C) Copyright 2004 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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
#pragma once
#ifndef __SCENE_ERRORS_H__
#define __SCENE_ERRORS_H__

#include <scene/sys_Conf.h>
#include <math/linear/MatrixMxN.h>
#include <scene/FrameType.h>
#include <scene/Exports.h>

namespace scene
{
struct SIX_SCENE_API Errors
{
    Errors() = default;

    // Unmodeled error for both monostatic and bistatic
    math::linear::MatrixMxN<2, 2> mUnmodeledErrorCovar = 0.0;

    // Monostatic error covariances (Vol 1. Table 3-12 pg 62)
    FrameType mFrameType = FrameType::RIC_ECF;
    math::linear::MatrixMxN<7, 7> mSensorErrorCovar = 0.0;
    math::linear::MatrixMxN<2, 2> mIonoErrorCovar = 0.0;
    math::linear::MatrixMxN<1, 1> mTropoErrorCovar = 0.0;
    math::linear::MatrixMxN<2, 2> mCompositeErrorCovar = 0.0;

    // Monostatic APO error covariances
    math::linear::MatrixMxN<8, 8> mApoErrorCovar = 0.0;
    math::linear::MatrixMxN<2, 2> mCompositeApoErrorCovar = 0.0;
    double mVarClkSF = 0.0;

    // Monostatic time/frequency decorrelation parameters (Vol 1 Table 3-12 pg 63)
    double mPositionCorrCoefZero = 0.0;
    double mPositionDecorrRate = 0.0;
    double mRangeCorrCoefZero = 0.0;
    double mRangeDecorrRate = 0.0;

    // Bistatic error covariances (Vol 1. Table 3-12 pg 65)
    FrameType mTxFrameType = FrameType::RIC_ECF;
    FrameType mRcvFrameType = FrameType::RIC_ECF;
    math::linear::MatrixMxN<16, 16> mBistaticSensorErrorCovar = 0.0;
    math::linear::MatrixMxN<2, 2> mBistaticAtmosphericErrorCovar = 0.0;
    math::linear::MatrixMxN<2, 2> mBistaticCompositeErrorCovar = 0.0;

    // Bistatic APO error covariances
    math::linear::MatrixMxN<16, 16> mBistaticApoErrorCovar = 0.0;
    math::linear::MatrixMxN<2, 2> mBistaticCompositeApoErrorCovar = 0.0; // right now this is the same as mBistaticCompositeErrorCovar?

    // SAMH we can't test these yet, not included in bistatic_small.sicd
    // Bistatic time/frequency decorrelation parameters (Vol 1 Table 3-12 pg 66)
    double mTxTimeCorrCoefZero = 0.0;
    double mTxTimeDecorrRate = 0.0;
    double mTxClockFreqCorrCoefZero = 0.0;
    double mTxClockFreqDecorrRate = 0.0;
    double mRcvTimeCorrCoefZero = 0.0;
    double mRcvTimeDecorrRate = 0.0;
    double mRcvClockFreqCorrCoefZero = 0.0;
    double mRcvClockFreqDecorrRate = 0.0;
};
}

#endif
