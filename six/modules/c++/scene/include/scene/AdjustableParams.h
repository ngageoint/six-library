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
#ifndef __SCENE_ADJUSTABLE_PARAMS_H__
#define __SCENE_ADJUSTABLE_PARAMS_H__

#include <string>
#include <map>

#include <scene/Types.h>
#include <scene/Exports.h>

namespace scene
{
// TODO: These used to be RIC_ECF but are now ECF
struct SIX_SCENE_API AdjustableParams
{
    enum ScopeEnum
    {
        MONO,
        BISTATIC_TX,
        BISTATIC_RX
    };

    enum ParametersType
    {
        MONOSTATIC,
        BISTATIC,
        UNDEFINED
    };

    // Vol. 3 Table 1-3 (pg. 15)
    enum ParamsEnum
    {
        MONO_ARP_X = 0,
        MONO_ARP_Y = 1,
        MONO_ARP_Z = 2,
        MONO_ARP_VEL_X = 3,
        MONO_ARP_VEL_Y = 4,
        MONO_ARP_VEL_Z = 5,
        MONO_RANGE_BIAS = 6,
        MONO_NUM_PARAMS = 7,
        MONO_NUM_CORR_GROUPS = 2,

        TX_ARP_X = 0,
        TX_ARP_Y = 1,
        TX_ARP_Z = 2,
        TX_ARP_VEL_X = 3,
        TX_ARP_VEL_Y = 4,
        TX_ARP_VEL_Z = 5,
        TX_TIME_SCP_COA = 6,
        TX_CLOCK_FREQ_SF = 7,

        RX_ARP_X = 8,
        RX_ARP_Y = 9,
        RX_ARP_Z = 10,
        RX_ARP_VEL_X = 11,
        RX_ARP_VEL_Y = 12,
        RX_ARP_VEL_Z = 13,
        RX_TIME_SCP_COA = 14,
        RX_CLOCK_FREQ_SF = 15,

        BISTATIC_NUM_PARAMS = 16,
        BISTATIC_NUM_CORR_GROUPS = 2
    };

    AdjustableParams(ParametersType type) :
        type(type)
    {
    }

    std::string name(ParamsEnum param) const;

    std::string units(ParamsEnum param) const;

    int group(ParamsEnum param) const;

    int getNumParams() const
    {
        if (type == MONOSTATIC)
        {
            return MONO_NUM_PARAMS;
        }
        return BISTATIC_NUM_PARAMS;
    }

    int getNumGroups() const
    {
        if (type == MONOSTATIC)
        {
            return MONO_NUM_CORR_GROUPS;
        }
        return BISTATIC_NUM_CORR_GROUPS;
    }

    // Returns true if there is at least one non-zero parameter value
    bool hasValues()
    {
        bool ret = false;
        for (int idx = 0; idx < getNumParams(); idx++)
        {
            ret |= (mParams[idx] != 0.);
        }
        return ret;
    }

    /// The returned Vector3 is a reference to values in the object's mParams.
    Vector3 getARPVector(ScopeEnum scope) const
    {
        if (type == MONOSTATIC && scope == MONO)
        {
            return Vector3(&mParams[MONO_ARP_X]);
        }
        if (type == BISTATIC && scope == BISTATIC_TX)
        {
            return Vector3(&mParams[TX_ARP_X]);
        }
        if (type == BISTATIC && scope == BISTATIC_RX)
        {
            return Vector3(&mParams[RX_ARP_X]);
        }
        throw except::InvalidArgumentException(Ctxt("Invalid request"));
    }

    /// The returned Vector3 is a reference to values in the object's mParams.
    Vector3 getARPVelocityVector(ScopeEnum scope) const
    {
        if (type == MONOSTATIC && scope == MONO)
        {
            return Vector3(&mParams[MONO_ARP_VEL_X]);
        }
        if (type == BISTATIC && scope == BISTATIC_TX)
        {
            return Vector3(&mParams[TX_ARP_VEL_X]);
        }
        if (type == BISTATIC && scope == BISTATIC_RX)
        {
            return Vector3(&mParams[RX_ARP_VEL_X]);
        }
        throw except::InvalidArgumentException(Ctxt("Invalid request"));
    }

    double operator[](std::ptrdiff_t idx) const
    {
        if (idx < 0 || idx >= getNumParams())
        {
            throw except::InvalidArgumentException(Ctxt("Invalid index"));
        }
        return mParams[idx];
    }

    double mParams[BISTATIC_NUM_PARAMS]{ 0.0 };

private:
    ParametersType type;
};
}

#endif
