/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "Image.h"

#include "../Diagnostic.h"
#include "../OpenRCT2.h"
#include "../SpriteIds.h"
#include "../core/Guard.hpp"
#include "Drawing.Sprite.h"
#include "NewDrawing.h"

#include <algorithm>
#include <list>
#include <vector>

using namespace OpenRCT2;

static constexpr ImageIndex kBaseImageID = SPR_IMAGE_LIST_BEGIN;
static constexpr uint32_t kMaxImages = SPR_IMAGE_LIST_END - kBaseImageID;

static bool _initialised = false;
static std::vector<ImageList> _freeLists;
static uint32_t _allocatedImageCount;

#ifdef DEBUG_LEVEL_1
static std::list<ImageList> _allocatedLists;

[[maybe_unused]] static bool AllocatedListContains(uint32_t baseImageId, uint32_t count)
{
    bool contains = std::any_of(
        _allocatedLists.begin(), _allocatedLists.end(), [baseImageId, count](const ImageList& imageList) -> bool {
            return imageList.BaseId == baseImageId && imageList.Count == count;
        });
    return contains;
}

static bool AllocatedListRemove(uint32_t baseImageId, uint32_t count)
{
    auto foundItem = std::find_if(
        _allocatedLists.begin(), _allocatedLists.end(), [baseImageId, count](const ImageList& imageList) -> bool {
            return imageList.BaseId == baseImageId && imageList.Count == count;
        });
    if (foundItem != _allocatedLists.end())
    {
        _allocatedLists.erase(foundItem);
        return true;
    }
    return false;
}
#endif

static uint32_t GetNumFreeImagesRemaining()
{
    return kMaxImages - _allocatedImageCount;
}

static void InitialiseImageList()
{
    Guard::Assert(!_initialised, GUARD_LINE);

    _freeLists.clear();
    _freeLists.emplace_back(kBaseImageID, kMaxImages);
#ifdef DEBUG_LEVEL_1
    _allocatedLists.clear();
#endif
    _allocatedImageCount = 0;
    _initialised = true;
}

static ImageIndex TryAllocateImageList(uint32_t count)
{
    for (auto it = _freeLists.begin(); it != _freeLists.end(); ++it)
    {
        if (it->Count < count)
        {
            continue;
        }

        const ImageIndex foundBlock = it->BaseId;
        if (it->Count > count)
        {
            it->BaseId += count;
            it->Count -= count;
        }
        else
        {
            _freeLists.erase(it);
        }

#ifdef DEBUG_LEVEL_1
        _allocatedLists.push_back({ foundBlock, count });
#endif
        _allocatedImageCount += count;
        return foundBlock;
    }
    return kImageIndexUndefined;
}

static uint32_t AllocateImageList(uint32_t count)
{
    Guard::Assert(count != 0, GUARD_LINE);

    if (!_initialised)
    {
        InitialiseImageList();
    }

    const uint32_t freeImagesRemaining = GetNumFreeImagesRemaining();
    if (freeImagesRemaining >= count)
    {
        return TryAllocateImageList(count);
    }
    return kImageIndexUndefined;
}

static void FreeImageList(ImageIndex baseImageId, uint32_t count)
{
    Guard::Assert(_initialised, GUARD_LINE);
    Guard::Assert(baseImageId >= kBaseImageID, GUARD_LINE);

#ifdef DEBUG_LEVEL_1
    if (!AllocatedListRemove(baseImageId, count))
    {
        LOG_ERROR("Cannot unload %u items from offset %u", count, baseImageId);
    }
#endif
    _allocatedImageCount -= count;

    // Find a free block next to the one we're freeing, and try to merge in both directions
    auto next = std::ranges::lower_bound(_freeLists, baseImageId, {}, &ImageList::BaseId);
    const bool touchesNext = next != _freeLists.end() && baseImageId + count == next->BaseId;

    // Enlarge the previous block if applicable
    if (next != _freeLists.begin())
    {
        auto previous = std::prev(next);
        if (previous->BaseId + previous->Count == baseImageId)
        {
            previous->Count += count;
            if (touchesNext)
            {
                previous->Count += next->Count;
                _freeLists.erase(next);
            }
            return;
        }
    }

    // Enlarge the next block
    if (touchesNext)
    {
        next->BaseId = baseImageId;
        next->Count += count;
        return;
    }

    // No merge candidates
    _freeLists.emplace(next, baseImageId, count);
}

uint32_t GfxObjectAllocateImages(const G1Element* images, uint32_t count)
{
    if (count == 0 || gOpenRCT2NoGraphics)
    {
        return kImageIndexUndefined;
    }

    uint32_t baseImageId = AllocateImageList(count);
    if (baseImageId == kImageIndexUndefined)
    {
        LOG_ERROR("Reached maximum image limit.");
        return kImageIndexUndefined;
    }

    uint32_t imageId = baseImageId;
    for (uint32_t i = 0; i < count; i++)
    {
        GfxSetG1Element(imageId, &images[i]);
        DrawingEngineInvalidateImage(imageId);
        imageId++;
    }

    return baseImageId;
}

void GfxObjectFreeImages(uint32_t baseImageId, uint32_t count)
{
    if (baseImageId != 0 && baseImageId != kImageIndexUndefined)
    {
        // Zero the G1 elements so we don't have invalid pointers
        // and data lying about
        for (uint32_t i = 0; i < count; i++)
        {
            uint32_t imageId = baseImageId + i;
            G1Element g1 = {};
            GfxSetG1Element(imageId, &g1);
            DrawingEngineInvalidateImage(imageId);
        }

        FreeImageList(baseImageId, count);
    }
}

void GfxObjectCheckAllImagesFreed()
{
    if (_allocatedImageCount != 0)
    {
#ifdef DEBUG_LEVEL_1
        Guard::Assert(_allocatedImageCount == 0, "%u images were not freed", _allocatedImageCount);
#else
        Console::Error::WriteLine("%u images were not freed", _allocatedImageCount);
#endif
    }
}

size_t ImageListGetUsedCount()
{
    return _allocatedImageCount;
}

size_t ImageListGetMaximum()
{
    return kMaxImages;
}

std::span<const ImageList> GetAvailableAllocationRanges()
{
    return _freeLists;
}
