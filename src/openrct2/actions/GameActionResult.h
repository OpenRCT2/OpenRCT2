/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../management/Finance.h"
#include "../world/Location.hpp"

#include <any>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace OpenRCT2::GameActions
{
    /**
     * Common error codes for game actions.
     */
    enum class Status : uint16_t
    {
        ok,
        invalidParameters,
        disallowed,
        gamePaused,
        insufficientFunds,
        notInEditorMode,

        notOwned,
        tooLow,
        tooHigh,
        noClearance,
        itemAlreadyPlaced,

        notClosed,
        broken,

        noFreeElements,

        unknown = std::numeric_limits<std::underlying_type_t<Status>>::max(),
    };

    /**
     * Represents the result of a game action query or execution.
     */
    class Result final
    {
    public:
        using StringVariant = std::variant<std::string, StringId>;

        Status error = Status::ok;
        StringVariant errorTitle = kStringIdNone;
        StringVariant errorMessage = kStringIdNone;
        std::array<uint8_t, 32> errorMessageArgs{};
        CoordsXYZ position = { kLocationNull, kLocationNull, kLocationNull };
        money64 cost = 0;
        ExpenditureType expenditure = ExpenditureType::count;
        std::any resultData;

        Result() = default;
        Result(Status status, StringVariant title, StringVariant message, uint8_t* args = nullptr);

        std::string getErrorTitle() const;
        std::string getErrorMessage() const;

        // It is recommended to use strong types since a type alias such as 'using MyType = uint32_t'
        // is still just uint32_t, this guarantees the data is associated with the correct type.
        template<typename T, typename... Args>
        auto& setData(Args&&... args)
        {
            return resultData.emplace<T>(std::forward<Args>(args)...);
        }

        template<typename T>
        const T& getData() const
        {
            // This function will throw std::bad_any_cast if the type mismatches.
            return std::any_cast<const T&>(resultData);
        }
    };

} // namespace OpenRCT2::GameActions
