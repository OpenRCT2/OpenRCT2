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
        // The first pixel, of count, whose view position (ZoomLevel::ApplyTo of the pixel) is at least view
        int32_t FirstAt(int32_t view, ZoomLevel zoom, int32_t count)
        {
            const int32_t level = static_cast<int8_t>(zoom);
            // A zoomed out pixel spans 2^level view units; a zoomed in view unit spans 2^-level pixels
            const int64_t first = level >= 0 ? (static_cast<int64_t>(view) + (int64_t{ 1 } << level) - 1) >> level
                                             : static_cast<int64_t>(view) * (int64_t{ 1 } << -level);
            return static_cast<int32_t>(std::clamp<int64_t>(first, 0, count));
        }

        // The pixels, of count, whose view positions fall in [from, to)
        std::pair<int32_t, int32_t> Covering(ZoomLevel zoom, int32_t count, int32_t from, int32_t to)
        {
            return { FirstAt(from, zoom, count), FirstAt(to, zoom, count) };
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
            std::tie(span.left, span.right) = Covering(viewport.zoom, _width, cardX, cardX + card.size[0]);
            std::tie(span.top, span.bottom) = Covering(viewport.zoom, _height, cardY, cardY + card.size[1]);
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
        const int32_t level = static_cast<int8_t>(viewport.zoom);
        // Smoothing along rows needs only the band's own rows, so it follows on; along columns it needs the rows
        // around too
        _scratch.resize(_depth.size());
        inBands([&](int32_t top, int32_t bottom) {
            DrawRows(scene, level, top, bottom);
            Smooth(false, top, bottom);
        });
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

        // Per pixel of a row: the depths that count, summed, and how many. Each tap is taken across the whole row
        // in turn, in the same order for every pixel.
        std::vector<float> sum(_width), count(_width);
        for (int32_t y = top; y < bottom; y++)
        {
            const float* centre = in + static_cast<size_t>(y) * _width;
            std::fill(sum.begin(), sum.end(), 0.0f);
            std::fill(count.begin(), count.end(), 0.0f);
            for (int32_t offset = -kReach; offset <= kReach; offset += kStride)
            {
                // A tap past the edge doesn't count. Along rows it shifts within the row, along columns it is another.
                const float* other;
                int32_t first = 0, last = _width;
                if (vertical)
                {
                    if (y + offset < 0 || y + offset >= length)
                        continue;
                    other = centre + static_cast<ptrdiff_t>(offset) * _width;
                }
                else
                {
                    first = std::max(0, -offset);
                    last = std::min(_width, _width - offset);
                    other = centre + offset;
                }
                // An infinitely far pixel takes nothing (its differences are never small), so it keeps its depth
                for (int32_t x = first; x < last; x++)
                {
                    const bool same = std::abs(other[x] - centre[x]) < kSameSurface;
                    sum[x] += same ? other[x] : 0.0f;
                    count[x] += same ? 1.0f : 0.0f;
                }
            }
            float* row = out + static_cast<size_t>(y) * _width;
            for (int32_t x = 0; x < _width; x++)
                row[x] = count[x] > 0.0f ? sum[x] / count[x] : centre[x];
        }
    }

    void DepthBuffer::DrawRows(const Scene& scene, int32_t level, int32_t top, int32_t bottom)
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
                if (level == 0)
                {
                    // Each pixel samples its own view position: chosen rather than branched on, so it vectorises
                    const uint8_t* pixels = row + (span.left - cardX);
                    float* to = depth + span.left;
                    const float step = card.depthStep[0];
                    for (int32_t at = 0; at < span.right - span.left; at++)
                    {
                        const float shown = rowDepth + step * static_cast<float>(span.left + at);
                        to[at] = pixels[at] != 0 ? shown : to[at];
                    }
                    continue;
                }
                if (level > 0)
                {
                    // Each pixel samples every 2^level-th view position
                    for (int32_t x = span.left; x < span.right; x++)
                    {
                        const int32_t viewX = x << level;
                        if (row[viewX - cardX] != 0)
                            depth[x] = rowDepth + card.depthStep[0] * static_cast<float>(viewX);
                    }
                    continue;
                }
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
