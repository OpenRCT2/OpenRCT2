/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "Spatial.h"

#include "DepthBuffer.h"
#include "SpatialScene.h"

#include <memory>
#include <openrct2/drawing/LightFX.h>
#include <openrct2/interface/Viewport.h>
#include <openrct2/interface/Window.h>
#include <openrct2/interface/WindowBase.h>

namespace OpenRCT2::Ui::Spatial
{
    namespace
    {
        // Records the main view each frame lights fall off in 3D, for its depth (main thread)
        class Recorder final : public IViewportPaintRecorder
        {
            std::unique_ptr<SceneRecorder> _recorder;
            std::unique_ptr<DepthBuffer> _depth;
            Scene _scene;

        public:
            const Viewport* GetRecordedViewport() override
            {
                const WindowBase* main = WindowGetMain();
                if (Drawing::LightFx::UsesDepth() && main != nullptr)
                    return main->viewport;
                if (_recorder != nullptr)
                {
                    _recorder.reset();
                    _depth.reset();
                    _scene = {};
                }
                return nullptr;
            }

            bool DrawViewport(
                const Viewport& viewport, const PaintRecordedColumn* columns, size_t columnCount,
                [[maybe_unused]] Drawing::RenderTarget& rt) override
            {
                if (_recorder == nullptr)
                {
                    _recorder = std::make_unique<SceneRecorder>();
                    _depth = std::make_unique<DepthBuffer>();
                }
                _recorder->Record(viewport, columns, columnCount, _scene);
                _depth->Draw(_scene, viewport);
                Drawing::LightFx::SetDepth(_depth->Data(), _depth->Width(), _depth->Height());
                // The game draws the view itself
                return false;
            }

            void InvalidateImage(ImageIndex image) override
            {
                if (_recorder != nullptr)
                    _recorder->InvalidateImage(image);
            }
        };
    } // namespace

    void Install()
    {
        static Recorder recorder;
        ViewportSetPaintRecorder(&recorder);
    }
} // namespace OpenRCT2::Ui::Spatial
