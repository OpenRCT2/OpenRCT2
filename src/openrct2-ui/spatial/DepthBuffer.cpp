/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "DepthBuffer.h"

#include "SpatialScene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <openrct2/config/Config.h>
#include <openrct2/core/JobPool.h>
#include <openrct2/interface/Viewport.h>
#include <thread>
#include <tuple>

namespace OpenRCT2::Ui::Spatial
{
    namespace
    {
        // The pixels whose view positions (ascending) fall in [from, to)
        std::pair<int32_t, int32_t> Covering(const std::vector<int32_t>& view, int32_t from, int32_t to)
        {
            const auto first = std::lower_bound(view.begin(), view.end(), from);
            const auto last = std::lower_bound(first, view.end(), to);
            return { static_cast<int32_t>(first - view.begin()), static_cast<int32_t>(last - view.begin()) };
        }
    } // namespace

    DepthBuffer::DepthBuffer() = default;
    DepthBuffer::~DepthBuffer() = default;

    void DepthBuffer::Draw(const Scene& scene, const Viewport& viewport)
    {
        _width = std::max(viewport.width, 0);
        _height = std::max(viewport.height, 0);
        _depth.resize(static_cast<size_t>(_width) * _height);
        if (_width == 0 || _height == 0)
            return;

        // Each pixel shows the view position at its top-left, as the game draws a zoomed view
        _viewX.resize(_width);
        _viewY.resize(_height);
        for (int32_t x = 0; x < _width; x++)
            _viewX[x] = viewport.zoom.ApplyTo(x);
        for (int32_t y = 0; y < _height; y++)
            _viewY[y] = viewport.zoom.ApplyTo(y);

        // The pixels each card covers
        _spans.resize(scene.cards.size());
        for (size_t i = 0; i < scene.cards.size(); i++)
        {
            const SceneCard& card = scene.cards[i];
            Span& span = _spans[i];
            if (card.flags & kCardBlended)
            {
                span = {};
                continue;
            }
            const int32_t cardX = static_cast<int32_t>(card.view[0]), cardY = static_cast<int32_t>(card.view[1]);
            std::tie(span.left, span.right) = Covering(_viewX, cardX, cardX + card.size[0]);
            std::tie(span.top, span.bottom) = Covering(_viewY, cardY, cardY + card.size[1]);
        }

        // In bands of rows, which share nothing
        const bool multithreading = Config::Get().general.multiThreading;
        if (multithreading && _jobs == nullptr)
            _jobs = std::make_unique<JobPool>();
        else if (!multithreading)
            _jobs.reset();
        const int32_t bands = _jobs != nullptr ? std::clamp<int32_t>(std::thread::hardware_concurrency() * 2, 1, _height) : 1;
        const int32_t rowsPerBand = (_height + bands - 1) / bands;
        // Each pass reads all of the last's output, so it is joined first
        const auto inBands = [&](auto&& pass) {
            for (int32_t top = 0; top < _height; top += rowsPerBand)
            {
                const int32_t bottom = std::min(top + rowsPerBand, _height);
                if (_jobs != nullptr)
                    _jobs->AddTask([&pass, top, bottom]() { pass(top, bottom); });
                else
                    pass(top, bottom);
            }
            if (_jobs != nullptr)
                _jobs->Join();
        };
        inBands([&](int32_t top, int32_t bottom) { DrawRows(scene, top, bottom); });
        _scratch.resize(_depth.size());
        inBands([&](int32_t top, int32_t bottom) { Smooth(false, top, bottom); });
        inBands([&](int32_t top, int32_t bottom) { Smooth(true, top, bottom); });
    }

    void DepthBuffer::Smooth(bool vertical, int32_t top, int32_t bottom)
    {
        // The pixels either side that count, in steps, and the depth step that still counts as one surface
        constexpr int32_t kReach = 12, kStride = 2;
        constexpr float kSameSurface = 24.0f;
        const float* in = vertical ? _scratch.data() : _depth.data();
        float* out = vertical ? _depth.data() : _scratch.data();
        const int32_t length = vertical ? _height : _width;
        const ptrdiff_t step = vertical ? _width : 1;
        for (int32_t y = top; y < bottom; y++)
        {
            for (int32_t x = 0; x < _width; x++)
            {
                const size_t at = static_cast<size_t>(y) * _width + x;
                const int32_t along = vertical ? y : x;
                float sum = 0.0f;
                int32_t count = 0;
                for (int32_t offset = -kReach; offset <= kReach && std::isfinite(in[at]); offset += kStride)
                {
                    if (along + offset < 0 || along + offset >= length)
                        continue;
                    const float other = in[at + offset * step];
                    if (std::abs(other - in[at]) < kSameSurface)
                    {
                        sum += other;
                        count++;
                    }
                }
                out[at] = count > 0 ? sum / static_cast<float>(count) : in[at];
            }
        }
    }

    void DepthBuffer::DrawRows(const Scene& scene, int32_t top, int32_t bottom)
    {
        const size_t first = static_cast<size_t>(top) * _width, last = static_cast<size_t>(bottom) * _width;
        std::fill(_depth.begin() + first, _depth.begin() + last, std::numeric_limits<float>::infinity());

        for (size_t i = 0; i < scene.cards.size(); i++)
        {
            const Span& span = _spans[i];
            const int32_t y0 = std::max(span.top, top), y1 = std::min(span.bottom, bottom);
            if (y0 >= y1 || span.left >= span.right)
                continue;
            const SceneCard& card = scene.cards[i];
            const int32_t cardX = static_cast<int32_t>(card.view[0]), cardY = static_cast<int32_t>(card.view[1]);
            const float origin = static_cast<float>(scene.depthOrigin) + card.depth;
            for (int32_t y = y0; y < y1; y++)
            {
                const int32_t viewY = _viewY[y];
                const uint8_t* row = card.pixels + static_cast<size_t>(viewY - cardY) * card.pitch;
                const float rowDepth = origin + card.depthStep[1] * static_cast<float>(viewY);
                float* depth = _depth.data() + static_cast<size_t>(y) * _width;
                for (int32_t x = span.left; x < span.right; x++)
                {
                    const int32_t viewX = _viewX[x];
                    if (row[viewX - cardX] != 0)
                        depth[x] = rowDepth + card.depthStep[0] * static_cast<float>(viewX);
                }
            }
        }
    }
} // namespace OpenRCT2::Ui::Spatial
