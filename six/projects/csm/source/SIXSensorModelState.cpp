/* =========================================================================
 * This file is part of the CSM SIX Plugin
 * =========================================================================
 *
 * (C) Copyright 2025 - 2026, The Stratagem Group, LLC, a CACI, INC. - FEDERAL Company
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

#include <six/csm/SIXSensorModel.h>

namespace
{
const std::string VER_TAG = "VER:";
const std::string ADJ_PARAMS_TAG = "ADJ_PARAMS:";
const std::string IID_TAG = "IID:";
const std::string COV_TAG = "COV:";

const std::string NONE_TAG = "NONE:";
const std::string FICTITIOUS_TAG = "FICTITIOUS:";
const std::string REAL_TAG = "REAL:";
const std::string FIXED_TAG = "FIXED:";

const size_t CURRENT_VERSION = 2;

bool startsWith(const std::string& string, const std::string& prefix)
{
    return (string.rfind(prefix, 0) == 0);
}

void consumePrefix(std::string& string, const std::string& prefix)
{
    if (!startsWith(string, prefix))
    {
        std::ostringstream ostr;
        ostr << "Invalid sensor model state.  Expecting '" << prefix;
        ostr << "' but found '" << string.substr(0, prefix.length()) << "'.";
        throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                         ostr.str(),
                         "SIXSensorModelState::initializeFromString");
    }
    string = string.substr(prefix.length());
}
}

namespace six
{
namespace CSM
{
SIXSensorModelState::SIXSensorModelState() :
    mOverrideParameters(false),
    mOverrideParameterCovariance(false),
    mNumParameters(0),
    mNumCovariances(0),
    // current version
    mStateVersion(CURRENT_VERSION)
{
    std::fill_n(mAdjustableTypes,
                static_cast<size_t>(MAX_NUM_PARAMS),
                csm::param::REAL);
    std::fill_n(mAdjustableValues,
                static_cast<size_t>(MAX_NUM_PARAMS),
                0.0);
}

SIXSensorModelState::SIXSensorModelState(const std::string& stateString,
                                         std::string& remainder) :
    mOverrideParameters(false),
    mOverrideParameterCovariance(false),
    mNumParameters(0),
    mNumCovariances(0),
    // unspecified when reading because old strings will not contain the state tag
    mStateVersion(0)
{
    std::fill_n(mAdjustableTypes,
                static_cast<size_t>(MAX_NUM_PARAMS),
                csm::param::REAL);
    std::fill_n(mAdjustableValues,
                static_cast<size_t>(MAX_NUM_PARAMS),
                0.0);

    remainder = initializeFromString(stateString);
}

std::string SIXSensorModelState::initializeFromString(
        const std::string& stateString)
{
    std::string remainder = stateString;

    while (true)
    {
        if (startsWith(remainder, VER_TAG))
        {
            remainder = remainder.substr(VER_TAG.length());
            size_t consumed = 0;
            try
            {
                mStateVersion = std::stoul(remainder, &consumed);
            }
            catch (std::invalid_argument& e)
            {
                throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                 "Cannot convert integer in state string: " + std::string(e.what()),
                                 "SIXSensorModelState::initializeFromString");
            }

            if (mStateVersion > CURRENT_VERSION)
            {
                throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                 "Cannot handle state string produced from a newer version "
                                 "of the CSM model",
                                 "SIXSensorModelState::initializeFromString");
            }
            remainder = remainder.substr(consumed);
            consumePrefix(remainder, " ");
        }
        else if (startsWith(remainder, ADJ_PARAMS_TAG))
        {
            mOverrideParameters = true;
            remainder = remainder.substr(ADJ_PARAMS_TAG.length());
            size_t paramIdx;
            for (paramIdx = 0;
                 paramIdx < MAX_NUM_PARAMS;
                 paramIdx++)
            {
                if (startsWith(remainder, NONE_TAG))
                {
                    remainder = remainder.substr(NONE_TAG.length());
                    mAdjustableTypes[paramIdx] = csm::param::Type::NONE;
                }
                else if (startsWith(remainder, FICTITIOUS_TAG))
                {
                    remainder = remainder.substr(FICTITIOUS_TAG.length());
                    mAdjustableTypes[paramIdx] = csm::param::Type::FICTITIOUS;
                }
                else if (startsWith(remainder, REAL_TAG))
                {
                    remainder = remainder.substr(REAL_TAG.length());
                    mAdjustableTypes[paramIdx] = csm::param::Type::REAL;
                }
                else if (startsWith(remainder, FIXED_TAG))
                {
                    remainder = remainder.substr(FIXED_TAG.length());
                    mAdjustableTypes[paramIdx] = csm::param::Type::FIXED;
                }
                else if (startsWith(remainder, " "))
                {
                    // Allow fewer than the maximum number of parameters to be
                    // present in the state string.  This accommodates older
                    // files that have only 7 present.
                    break;
                }
                else
                {
                    throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                     "Invalid sensor model state: unrecognized "
                                     "parameter tag",
                                     "SIXSensorModelState::initializeFromString");
                }

                size_t consumed = 0;
                try
                {
                    mAdjustableValues[paramIdx] = std::stod(remainder, &consumed);
                }
                catch (std::invalid_argument& e)
                {
                    throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                    "Cannot convert double in state string: " + std::string(e.what()),
                                    "SIXSensorModelState::initializeFromString");
                }

                remainder = remainder.substr(consumed);

                consumePrefix(remainder, ",");
            }
            consumePrefix(remainder, " ");
            mNumParameters = paramIdx;
        }
        else if (startsWith(remainder, IID_TAG))
        {
            remainder = remainder.substr(IID_TAG.length());
            size_t consumed = 0;
            size_t nameLen;
            try
            {
                nameLen = std::stoul(remainder, &consumed);
            }
            catch (std::invalid_argument& e)
            {
                throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                 "Cannot convert integer in state string: " + std::string(e.what()),
                                 "SIXSensorModelState::initializeFromString");
            }

            remainder = remainder.substr(consumed);

            consumePrefix(remainder, ":");

            mDatasetName = remainder.substr(0, nameLen);
            remainder = remainder.substr(nameLen);

            consumePrefix(remainder, " ");
        }
        else if (startsWith(remainder, COV_TAG))
        {
            mOverrideParameterCovariance = true;
            remainder = remainder.substr(COV_TAG.length());
            std::vector<double> terms;
            for (size_t idx = 0; idx < MAX_NUM_PARAMS * MAX_NUM_PARAMS; idx++)
            {
                if (startsWith(remainder, " "))
                    break;

                size_t consumed = 0;
                try
                {
                    terms.push_back(std::stod(remainder, &consumed));
                }
                catch (std::invalid_argument& e)
                {
                    throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                     "Cannot convert integer in state string: " + std::string(e.what()),
                                     "SIXSensorModelState::initializeFromString");
                }

                remainder = remainder.substr(consumed);
                consumePrefix(remainder, ",");
            }

            mNumCovariances = (int)sqrt(terms.size());
            if (terms.size() != mNumCovariances * mNumCovariances)
                throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                                "Invalid sensor model state: invalid cov count",
                                "SIXSensorModelState::initializeFromString");

            mParameterCovariance.scale(0);
            size_t idx = 0;
            for (size_t idx1 = 0; idx1 < mNumCovariances; idx1++)
            {
                for (size_t idx2 = 0; idx2 < mNumCovariances; idx2++)
                {
                    mParameterCovariance(idx1, idx2) = terms[idx++];
                }
            }
            consumePrefix(remainder, " ");
        }
        else if (startsWith(remainder, "<"))
        {
            return remainder;
        }
        else
        {
            throw csm::Error(csm::Error::INVALID_SENSOR_MODEL_STATE,
                             "Invalid sensor model state: unrecognized text",
                             "SIXSensorModelState::initializeFromString");
        }
    }
}

std::string SIXSensorModelState::toString() const
{
    std::string adj_params;
    for (size_t paramIdx = 0; paramIdx < MAX_NUM_PARAMS;
         paramIdx++)
    {
        switch (mAdjustableTypes[paramIdx])
        {
        case csm::param::Type::NONE:
            adj_params += "NONE:";
            break;
        case csm::param::Type::FICTITIOUS:
            adj_params += "FICTITIOUS:";
            break;
        case csm::param::Type::REAL:
            adj_params += "REAL:";
            break;
        case csm::param::Type::FIXED:
            adj_params += "FIXED:";
            break;
        }
        adj_params += FmtX("%.18g,", mAdjustableValues[paramIdx]);
    }

    std::string cov;
    for (size_t idx1 = 0; idx1 < MAX_NUM_PARAMS; idx1++)
    {
        for (size_t idx2 = 0; idx2 < MAX_NUM_PARAMS;
             idx2++)
        {
            cov += FmtX("%.18g,", mParameterCovariance(idx1, idx2));
        }
    }

    return std::string(" ") + VER_TAG + std::to_string(mStateVersion) +
           std::string(" ") + ADJ_PARAMS_TAG + adj_params +
           std::string(" ") + IID_TAG + std::to_string(mDatasetName.length()) + std::string(":") + mDatasetName +
           std::string(" ") + COV_TAG + cov;
}

}
}