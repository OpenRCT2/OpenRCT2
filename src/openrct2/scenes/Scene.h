/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

namespace OpenRCT2
{
    struct GameState_t;
    struct IContext;

    struct IScene
    {
    public:
        virtual ~IScene() = default;

        virtual void Load() = 0;
        virtual void Tick() = 0;
        virtual void Stop() = 0;
    };

    class Scene : public IScene
    {
    public:
        Scene(IContext& context);

    protected:
        GameState_t& getGameState() const;
        IContext& GetContext() const;

    private:
        IContext& _context;
    };

} // namespace OpenRCT2
