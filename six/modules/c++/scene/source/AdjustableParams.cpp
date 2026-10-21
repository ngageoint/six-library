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
#include <scene/AdjustableParams.h>
#include <scene/FrameType.h>

#include <algorithm>

#include <scene/sys_Conf.h>
#include <except/Exception.h>

namespace scene
{
std::string AdjustableParams::name(ParamsEnum param) const
{
    if (type == MONOSTATIC)
    {
        switch (param)
        {
        case MONO_ARP_X:         return "ARP Radial";
        case MONO_ARP_Y:         return "ARP In-Track";
        case MONO_ARP_Z:         return "ARP Cross-Track";
        case MONO_ARP_VEL_X:     return "Velocity Radial";
        case MONO_ARP_VEL_Y:     return "Velocity In-Track";
        case MONO_ARP_VEL_Z:     return "Velocity Cross-Track";
        case MONO_RANGE_BIAS:    return "Range Bias";
        default:
            throw except::InvalidArgumentException(Ctxt("Invalid enum value"));
        }
    }

    switch (param)
    {
    case TX_ARP_X:         return "Transmit ARP X";
    case TX_ARP_Y:         return "Transmit ARP Y";
    case TX_ARP_Z:         return "Transmit ARP Z";
    case TX_ARP_VEL_X:     return "Transmit Velocity X";
    case TX_ARP_VEL_Y:     return "Transmit Velocity Y";
    case TX_ARP_VEL_Z:     return "Transmit Velocity Z";
    case TX_TIME_SCP_COA:  return "Transmit Time offset at t=tSCPCOA";
    case TX_CLOCK_FREQ_SF: return "Transmit Clock Frequency Scale Factor";
    case RX_ARP_X:         return "Receive ARP X";
    case RX_ARP_Y:         return "Receive ARP Y";
    case RX_ARP_Z:         return "Receive ARP Z";
    case RX_ARP_VEL_X:     return "Receive Velocity X";
    case RX_ARP_VEL_Y:     return "Receive Velocity Y";
    case RX_ARP_VEL_Z:     return "Receive Velocity Z";
    case RX_TIME_SCP_COA:  return "Receive Time offset at t=tSCPCOA";
    case RX_CLOCK_FREQ_SF: return "Receive Clock Frequency Scale Factor";
    default:
        throw except::InvalidArgumentException(Ctxt("Invalid enum value"));
    }
}

std::string AdjustableParams::units(ParamsEnum param) const
{
    // These unit names should match NGA.STND.0017 whenever possible.  See
    // section 5.11.20 documenting this function interface for the suggested
    // list.
    if (type == MONOSTATIC)
    {
        switch (param)
        {
        case MONO_ARP_X:
        case MONO_ARP_Y:
        case MONO_ARP_Z:
            return "m";
        case MONO_ARP_VEL_X:
        case MONO_ARP_VEL_Y:
        case MONO_ARP_VEL_Z:
            return "m/sec";
        case MONO_RANGE_BIAS:
            return "m";
        default:
            throw except::InvalidArgumentException(Ctxt("Invalid enum value"));
        }
    }

    switch (param)
    {
    case TX_ARP_X:
    case TX_ARP_Y:
    case TX_ARP_Z:
        return "m";
    case TX_ARP_VEL_X:
    case TX_ARP_VEL_Y:
    case TX_ARP_VEL_Z:
        return "m/sec";
    case TX_TIME_SCP_COA:
        return "sec";
    case TX_CLOCK_FREQ_SF:
        return "unitless";
    case RX_ARP_X:
    case RX_ARP_Y:
    case RX_ARP_Z:
        return "m";
    case RX_ARP_VEL_X:
    case RX_ARP_VEL_Y:
    case RX_ARP_VEL_Z:
        return "m/sec";
    case RX_TIME_SCP_COA:
        return "sec";
    case RX_CLOCK_FREQ_SF:
        return "unitless";
    default:
        throw except::InvalidArgumentException(Ctxt("Invalid enum value"));
    }
}

int AdjustableParams::group(ParamsEnum param) const
{
    if (type == MONOSTATIC)
    {
        switch (param)
        {
        case MONO_ARP_X:
        case MONO_ARP_Y:
        case MONO_ARP_Z:
        case MONO_ARP_VEL_X:
        case MONO_ARP_VEL_Y:
        case MONO_ARP_VEL_Z:
            return 0;
        case MONO_RANGE_BIAS:
            return 1;
        default:
            throw except::InvalidArgumentException(Ctxt("Invalid enum value"));
        }
    }

    switch (param)
    {
    case TX_ARP_X:
    case TX_ARP_Y:
    case TX_ARP_Z:
    case TX_ARP_VEL_X:
    case TX_ARP_VEL_Y:
    case TX_ARP_VEL_Z:
        return 0;
    case TX_TIME_SCP_COA:
    case TX_CLOCK_FREQ_SF:
        return 1;
    case RX_ARP_X:
    case RX_ARP_Y:
    case RX_ARP_Z:
    case RX_ARP_VEL_X:
    case RX_ARP_VEL_Y:
    case RX_ARP_VEL_Z:
        return 0;
    case RX_TIME_SCP_COA:
    case RX_CLOCK_FREQ_SF:
        return 1;
    default:
        throw except::InvalidArgumentException(Ctxt("Invalid enum value"));
    }
}
}
