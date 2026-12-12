/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../world/Footpath.h"
#include "Object.h"

namespace OpenRCT2
{
    class FootpathRailingsObject final : public Object
    {
    public:
        StringId NameStringId{};
        uint32_t PreviewImageId{};
        uint32_t BridgeImageId{};
        uint32_t RailingsImageId{};
        RailingEntrySupportType SupportType{};
        RailingEntryFlags Flags{};
        uint8_t ScrollingMode{};
        Drawing::Colour Colour{};
        PathRailingsDescriptor _descriptor = {};

    public:
        static constexpr ObjectType kObjectType = ObjectType::footpathRailings;

        void ReadJson(IReadObjectContext* context, json_t& root) override;
        void Load() override;
        void Unload() override;

        void DrawPreview(Drawing::RenderTarget& rt, int32_t width, int32_t height) const override;

        const PathRailingsDescriptor& GetDescriptor() const
        {
            return _descriptor;
        }
        bool HasDirectionalSupports() const
        {
            return Flags.has(RailingEntryFlag::directionalSupports);
        }

        bool HasWideRailings() const
        {
            return Flags.has(RailingEntryFlag::wideRailings);
        }

    private:
        RailingEntrySupportType ParseSupportType(std::string_view s);
    };
} // namespace OpenRCT2
