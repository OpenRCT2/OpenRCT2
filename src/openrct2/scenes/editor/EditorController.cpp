/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "EditorController.h"

#include "../../Context.h"
#include "../../Diagnostic.h"
#include "../../GameState.h"
#include "../../OpenRCT2.h"
#include "../../actions/ResultWithMessage.h"
#include "../../audio/Audio.h"
#include "../../core/EnumUtils.hpp"
#include "../../drawing/Drawing.Screen.h"
#include "../../drawing/Palette.h"
#include "../../entity/EntityList.h"
#include "../../entity/Guest.h"
#include "../../entity/Staff.h"
#include "../../localisation/Formatting.h"
#include "../../localisation/LocalisationService.h"
#include "../../localisation/StringIds.h"
#include "../../management/Research.h"
#include "../../object/DefaultObjects.h"
#include "../../object/FootpathEntry.h"
#include "../../object/ObjectList.h"
#include "../../object/ObjectManager.h"
#include "../../object/ObjectRepository.h"
#include "../../object/WaterObject.h"
#include "../../peep/PeepAnimations.h"
#include "../../ride/RideData.h"
#include "../../ride/RideManager.hpp"
#include "../../ride/TrainManager.h"
#include "../../ride/Vehicle.h"
#include "../../windows/Intent.h"
#include "../../world/Footpath.h"
#include "../../world/Map.h"
#include "../../world/Park.h"
#include "../../world/tile_element/BannerElement.h"
#include "../../world/tile_element/EntranceElement.h"
#include "../../world/tile_element/LargeSceneryElement.h"
#include "../../world/tile_element/PathElement.h"
#include "../../world/tile_element/SmallSceneryElement.h"
#include "../../world/tile_element/SurfaceElement.h"
#include "../../world/tile_element/TileElement.h"
#include "../../world/tile_element/WallElement.h"

#include <array>
#include <cassert>
#include <vector>

namespace OpenRCT2::Editor
{
    u8string gSceneryGroupPartialSelectError;
    std::vector<ObjectSelectionFlags> _objectSelectionFlags;
    uint32_t _numSelectedObjectsForType[EnumValue(ObjectType::count)];

    static int32_t _numAvailableObjectsForType[EnumValue(ObjectType::count)];

    static std::array<std::vector<ObjectSelectionFlags>, EnumValue(ObjectType::count)> _editorSelectedObjectFlags;

    void ObjectListLoad()
    {
        auto* context = GetContext();
        context->OpenProgress(STR_LOADING_GENERIC);

        // Unload objects first, the repository is re-populated which owns the objects.
        auto& objectManager = context->GetObjectManager();
        objectManager.UnloadAll();

        // Scan objects if necessary
        const auto& localisationService = context->GetLocalisationService();
        auto& objectRepository = context->GetObjectRepository();
        objectRepository.LoadOrConstruct(localisationService.GetCurrentLanguage());

        Audio::LoadAudioObjects();

        // Reset loaded objects to just defaults
        // Load minimum required objects (like surface and edge)
        const auto& objectList = isInTrackDesignerOrManager() ? kMinimumRequiredObjectsDesigner : kMinimumRequiredObjects;
        for (const auto& entry : objectList)
        {
            objectManager.LoadObject(entry);
        }

        context->CloseProgress();
    }

    /**
     *
     *  rct2: 0x006AB9B8
     */
    std::pair<ObjectType, StringId> CheckObjectSelection()
    {
        constexpr std::pair<ObjectType, StringId> kBasicCheckPairs[] = {
            { ObjectType::ride, STR_AT_LEAST_ONE_RIDE_OBJECT_MUST_BE_SELECTED },
            { ObjectType::station, STR_AT_LEAST_ONE_STATION_OBJECT_MUST_BE_SELECTED },
            { ObjectType::terrainSurface, STR_AT_LEAST_ONE_TERRAIN_SURFACE_OBJECT_MUST_BE_SELECTED },
            { ObjectType::terrainEdge, STR_AT_LEAST_ONE_TERRAIN_EDGE_OBJECT_MUST_BE_SELECTED },
        };

        for (auto& pair : kBasicCheckPairs)
        {
            if (!CheckObjectGroupAtLeastOneSelected(pair.first))
            {
                return { pair.first, pair.second };
            }
        }

        // No checks beyond this point apply to the track designer or track designs manager.
        const bool isTrackDesignerManager = isInTrackDesignerOrManager();
        if (isTrackDesignerManager)
        {
            return { ObjectType::none, kStringIdNone };
        }

        if (!CheckObjectGroupAtLeastOneSurfaceSelected(false))
        {
            return { ObjectType::footpathSurface, STR_AT_LEAST_ONE_FOOTPATH_NON_QUEUE_SURFACE_OBJECT_MUST_BE_SELECTED };
        }
        if (!CheckObjectGroupAtLeastOneSurfaceSelected(true))
        {
            return { ObjectType::footpathSurface, STR_AT_LEAST_ONE_FOOTPATH_QUEUE_SURFACE_OBJECT_MUST_BE_SELECTED };
        }

        constexpr std::pair<ObjectType, StringId> kParkCheckPairs[] = {
            { ObjectType::footpathRailings, STR_AT_LEAST_ONE_FOOTPATH_RAILING_OBJECT_MUST_BE_SELECTED },
            { ObjectType::parkEntrance, STR_PARK_ENTRANCE_TYPE_MUST_BE_SELECTED },
            { ObjectType::water, STR_WATER_TYPE_MUST_BE_SELECTED },
            { ObjectType::peepNames, STR_AT_LEAST_ONE_PEEP_NAMES_OBJECT_MUST_BE_SELECTED },
        };

        for (auto& pair : kParkCheckPairs)
        {
            if (!CheckObjectGroupAtLeastOneSelected(pair.first))
            {
                return { pair.first, pair.second };
            }
        }

        using OpenRCT2::AnimationPeepType;
        constexpr std::pair<AnimationPeepType, StringId> kPeepCheckPairs[] = {
            { AnimationPeepType::guest, STR_AT_LEAST_ONE_GUEST_PEEP_ANIMATIONS_OBJECT_MUST_BE_SELECTED },
            { AnimationPeepType::handyman, STR_AT_LEAST_ONE_HANDYMAN_PEEP_ANIMATIONS_OBJECT_MUST_BE_SELECTED },
            { AnimationPeepType::mechanic, STR_AT_LEAST_ONE_MECHANIC_PEEP_ANIMATIONS_OBJECT_MUST_BE_SELECTED },
            { AnimationPeepType::security, STR_AT_LEAST_ONE_SECURITY_PEEP_ANIMATIONS_OBJECT_MUST_BE_SELECTED },
            { AnimationPeepType::entertainer, STR_AT_LEAST_ONE_ENTERTAINER_PEEP_ANIMATIONS_OBJECT_MUST_BE_SELECTED },
        };

        for (auto& pair : kPeepCheckPairs)
        {
            if (!CheckObjectGroupAtLeastOneOfPeepTypeSelected(EnumValue(pair.first)))
            {
                return { ObjectType::peepAnimations, pair.second };
            }
        }

        return { ObjectType::none, kStringIdNone };
    }

    /**
     *
     *  rct2: 0x0066FEAC
     */
    ResultWithMessage CheckPark()
    {
        auto& gameState = getGameState();
        auto& park = gameState.park;
        int32_t parkSize = Park::UpdateSize(park);
        if (parkSize == 0)
        {
            return { false, STR_PARK_MUST_OWN_SOME_LAND };
        }

        if (gameState.park.entrances.empty())
        {
            return { false, STR_NO_PARK_ENTRANCES };
        }

        for (const auto& parkEntrance : gameState.park.entrances)
        {
            Direction direction = DirectionReverse(parkEntrance.direction);

            switch (FootpathIsConnectedToMapEdge(parkEntrance, direction, 0))
            {
                case FOOTPATH_SEARCH_NOT_FOUND:
                    return { false, STR_PARK_ENTRANCE_WRONG_DIRECTION_OR_NO_PATH };
                case FOOTPATH_SEARCH_INCOMPLETE:
                case FOOTPATH_SEARCH_TOO_COMPLEX:
                    return { false, STR_PARK_ENTRANCE_PATH_INCOMPLETE_OR_COMPLEX };
                case FOOTPATH_SEARCH_SUCCESS:
                    // Run the search again and unown the path
                    FootpathIsConnectedToMapEdge(parkEntrance, direction, (1 << 5));
                    break;
            }
        }

        if (gameState.peepSpawns.empty())
        {
            return { false, STR_PEEP_SPAWNS_NOT_SET };
        }

        return { true, kStringIdNone };
    }

    ObjectSelectionFlags GetSelectedObjectFlags(ObjectType objectType, size_t index)
    {
        ObjectSelectionFlags result{};
        auto& list = _editorSelectedObjectFlags[EnumValue(objectType)];
        if (list.size() > index)
        {
            result = list[index];
        }
        return result;
    }

    void ClearSelectedObject(ObjectType objectType, size_t index)
    {
        auto& list = _editorSelectedObjectFlags[EnumValue(objectType)];
        if (list.size() <= index)
        {
            list.resize(index + 1);
        }
        list[index] = {};
    }

    void SetSelectedObject(ObjectType objectType, size_t index, ObjectSelectionFlags flags)
    {
        if (index != kObjectEntryIndexNull)
        {
            assert(static_cast<size_t>(objectType) < getObjectEntryGroupCount(ObjectType::paths));
            auto& list = _editorSelectedObjectFlags[EnumValue(objectType)];
            if (list.size() <= index)
            {
                list.resize(index + 1);
            }
            list[index] |= flags;
        }
    }

    static void SetupInUseSelectionFlags();
    static void SetupTrackDesignerObjects();
    static void SetupTrackManagerObjects();
    static void selectScenarioEditorObjects();
    static void selectTrackDesignerObjects();
    static void ReplaceSelectedWaterPalette(const ObjectRepositoryItem* item);

    /**
     * Master objects are objects that are not optional / required dependants of an object.
     */
    static ResultWithMessageString ObjectSelectionError(bool isMasterObject, u8string message)
    {
        if (!isMasterObject)
            ResetSelectedObjectCountAndSize();

        return { false, message };
    }
    static ResultWithMessageString ObjectSelectionError(bool isMasterObject, StringId message)
    {
        return ObjectSelectionError(isMasterObject, LanguageGetString(message));
    }

    static std::string GetRidesUsingMusicObject(const ObjectRepositoryItem* item)
    {
        if (item->LoadedObject == nullptr)
            return {};

        auto& objectMgr = GetContext()->GetObjectManager();
        auto musicIndex = objectMgr.GetLoadedObjectEntryIndex(item->LoadedObject.get());
        if (musicIndex == kObjectEntryIndexNull)
            return {};

        std::string rideNames;
        auto& gameState = getGameState();
        for (auto& ride : RideManager(gameState))
        {
            if (ride.music != musicIndex)
                continue;

            if (!rideNames.empty())
                rideNames += ", ";
            rideNames += ride.getName();
        }
        return rideNames;
    }

    /**
     *
     *  rct2: 0x006ABCD1
     */
    static void SetupTrackManagerObjects()
    {
        int32_t numObjects = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();
        for (int32_t i = 0; i < numObjects; i++)
        {
            ObjectSelectionFlags* selectionFlags = &_objectSelectionFlags[i];
            const ObjectRepositoryItem* item = &items[i];
            if (item->Type == ObjectType::ride)
            {
                selectionFlags->set(ObjectSelectionFlag::flag5);

                for (auto rideType : item->RideInfo.RideType)
                {
                    if (GetRideTypeDescriptor(rideType).flags.has(RtdFlag::hasTrack))
                    {
                        selectionFlags->unset(ObjectSelectionFlag::flag5);
                        break;
                    }
                }
            }
        }
    }

    /**
     *
     *  rct2: 0x006ABC1E
     */
    static void SetupTrackDesignerObjects()
    {
        int32_t numObjects = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();
        selectTrackDesignerObjects();
        for (int32_t i = 0; i < numObjects; i++)
        {
            ObjectSelectionFlags* selectionFlags = &_objectSelectionFlags[i];
            const ObjectRepositoryItem* item = &items[i];
            if (item->Type == ObjectType::ride)
            {
                selectionFlags->set(ObjectSelectionFlag::flag5);

                for (auto rideType : item->RideInfo.RideType)
                {
                    if (rideType != kRideTypeNull)
                    {
                        if (GetRideTypeDescriptor(rideType).flags.has(RtdFlag::showInTrackDesigner))
                        {
                            selectionFlags->unset(ObjectSelectionFlag::flag5);
                            break;
                        }
                    }
                }
            }
        }
    }

    /**
     *
     *  rct2: 0x006AA82B
     */
    void SetupInUseSelectionFlags()
    {
        auto& objectMgr = GetContext()->GetObjectManager();

        for (auto objectType : getTransientObjectTypes())
        {
            for (auto i = 0u; i < getObjectEntryGroupCount(objectType); i++)
            {
                ClearSelectedObject(objectType, i);

                auto loadedObj = objectMgr.GetLoadedObject(objectType, i);
                if (loadedObj != nullptr)
                {
                    SetSelectedObject(objectType, i, ObjectSelectionFlag::selected);
                }
            }
        }

        TileElementIterator iter;
        TileElementIteratorBegin(&iter);
        do
        {
            ObjectEntryIndex type;

            switch (iter.element->getType())
            {
                default:
                case TileElementType::surface:
                {
                    auto surfaceEl = iter.element->asSurface();
                    auto surfaceIndex = surfaceEl->getSurfaceObjectIndex();
                    auto edgeIndex = surfaceEl->getEdgeObjectIndex();

                    Editor::SetSelectedObject(ObjectType::terrainSurface, surfaceIndex, ObjectSelectionFlag::inUse);
                    Editor::SetSelectedObject(ObjectType::terrainEdge, edgeIndex, ObjectSelectionFlag::inUse);
                    break;
                }
                case TileElementType::track:
                    break;
                case TileElementType::path:
                {
                    auto footpathEl = iter.element->asPath();
                    auto legacyPathEntryIndex = footpathEl->getLegacyPathEntryIndex();
                    if (legacyPathEntryIndex == kObjectEntryIndexNull)
                    {
                        auto surfaceEntryIndex = footpathEl->getSurfaceEntryIndex();
                        auto railingEntryIndex = footpathEl->getRailingsEntryIndex();
                        Editor::SetSelectedObject(ObjectType::footpathSurface, surfaceEntryIndex, ObjectSelectionFlag::inUse);
                        Editor::SetSelectedObject(ObjectType::footpathRailings, railingEntryIndex, ObjectSelectionFlag::inUse);
                    }
                    else
                    {
                        Editor::SetSelectedObject(ObjectType::paths, legacyPathEntryIndex, ObjectSelectionFlag::inUse);
                    }
                    if (footpathEl->hasAddition())
                    {
                        auto pathAdditionEntryIndex = footpathEl->getAdditionEntryIndex();
                        SetSelectedObject(ObjectType::pathAdditions, pathAdditionEntryIndex, ObjectSelectionFlag::inUse);
                    }
                    break;
                }
                case TileElementType::smallScenery:
                    type = iter.element->asSmallScenery()->getEntryIndex();
                    Editor::SetSelectedObject(ObjectType::smallScenery, type, ObjectSelectionFlag::inUse);
                    break;
                case TileElementType::entrance:
                {
                    auto parkEntranceEl = iter.element->asEntrance();
                    if (parkEntranceEl->getEntranceType() != EntranceType::parkEntrance)
                        break;

                    type = iter.element->asEntrance()->getEntryIndex();
                    Editor::SetSelectedObject(ObjectType::parkEntrance, type, ObjectSelectionFlag::inUse);

                    if (parkEntranceEl->getSequenceIndex() != ParkEntranceSequence::centre)
                        break;

                    auto legacyPathEntryIndex = parkEntranceEl->getLegacyPathEntryIndex();
                    if (legacyPathEntryIndex == kObjectEntryIndexNull)
                    {
                        auto surfaceEntryIndex = parkEntranceEl->getSurfaceEntryIndex();
                        Editor::SetSelectedObject(ObjectType::footpathSurface, surfaceEntryIndex, ObjectSelectionFlag::inUse);
                    }
                    else
                    {
                        Editor::SetSelectedObject(ObjectType::paths, legacyPathEntryIndex, ObjectSelectionFlag::inUse);
                    }
                    break;
                }
                case TileElementType::wall:
                    type = iter.element->asWall()->getEntryIndex();
                    Editor::SetSelectedObject(ObjectType::walls, type, ObjectSelectionFlag::inUse);
                    break;
                case TileElementType::largeScenery:
                    type = iter.element->asLargeScenery()->getEntryIndex();
                    Editor::SetSelectedObject(ObjectType::largeScenery, type, ObjectSelectionFlag::inUse);
                    break;
                case TileElementType::banner:
                {
                    auto banner = iter.element->asBanner()->getBanner();
                    if (banner != nullptr)
                    {
                        type = banner->type;
                        Editor::SetSelectedObject(ObjectType::banners, type, ObjectSelectionFlag::inUse);
                    }
                    break;
                }
            }
        } while (TileElementIteratorNext(&iter));

        auto& gameState = getGameState();
        for (auto& ride : RideManager(gameState))
        {
            Editor::SetSelectedObject(ObjectType::ride, ride.subtype, ObjectSelectionFlag::inUse);
            Editor::SetSelectedObject(ObjectType::station, ride.entranceStyle, ObjectSelectionFlag::inUse);
            Editor::SetSelectedObject(ObjectType::music, ride.music, ObjectSelectionFlag::inUse);
        }

        ObjectEntryIndex lastIndex = kObjectEntryIndexNull;
        for (auto* peep : EntityList<Guest>())
        {
            if (peep->animationObjectIndex == lastIndex)
                continue;

            lastIndex = peep->animationObjectIndex;
            Editor::SetSelectedObject(ObjectType::peepAnimations, lastIndex, ObjectSelectionFlag::inUse);
        }
        for (auto* peep : EntityList<Staff>())
        {
            if (peep->animationObjectIndex == lastIndex)
                continue;

            lastIndex = peep->animationObjectIndex;
            Editor::SetSelectedObject(ObjectType::peepAnimations, lastIndex, ObjectSelectionFlag::inUse);
        }

        // Apply selected object status for hacked vehicles that may not have an associated ride
        for (auto* vehicle : TrainManager::View())
        {
            ObjectEntryIndex type = vehicle->ride_subtype;
            if (type != kObjectEntryIndexNull) // cable lifts use index null. Ignore them
            {
                Editor::SetSelectedObject(ObjectType::ride, type, ObjectSelectionFlag::inUse);
            }
        }
        for (auto vehicle : EntityList<Vehicle>())
        {
            ObjectEntryIndex type = vehicle->ride_subtype;
            if (type != kObjectEntryIndexNull) // cable lifts use index null. Ignore them
            {
                Editor::SetSelectedObject(ObjectType::ride, type, ObjectSelectionFlag::inUse);
            }
        }

        auto numObjects = ObjectRepositoryGetItemsCount();
        const auto* items = ObjectRepositoryGetItems();
        for (size_t i = 0; i < numObjects; i++)
        {
            auto* selectionFlags = &_objectSelectionFlags[i];
            const auto* item = &items[i];
            selectionFlags->unset(ObjectSelectionFlag::inUse);

            if (item->LoadedObject != nullptr)
            {
                auto objectType = item->LoadedObject->GetObjectType();
                auto entryIndex = objectMgr.GetLoadedObjectEntryIndex(item->LoadedObject.get());
                *selectionFlags |= Editor::GetSelectedObjectFlags(objectType, entryIndex);
            }
        }
    }

    /**
     *
     *  rct2: 0x006AB211
     */
    void Sub6AB211()
    {
        int32_t numObjects = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        _objectSelectionFlags = std::vector<ObjectSelectionFlags>(numObjects);

        for (uint8_t objectType = 0; objectType < EnumValue(ObjectType::count); objectType++)
        {
            _numSelectedObjectsForType[objectType] = 0;
            _numAvailableObjectsForType[objectType] = 0;
        }

        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();
        for (int32_t i = 0; i < numObjects; i++)
        {
            ObjectType objectType = items[i].Type;
            _numAvailableObjectsForType[EnumValue(objectType)]++;
        }

        if (gLegacyScene == LegacyScene::trackDesigner)
        {
            SetupTrackDesignerObjects();
        }

        if (gLegacyScene == LegacyScene::trackDesignsManager)
        {
            SetupTrackManagerObjects();
        }

        SetupInUseSelectionFlags();
        ResetSelectedObjectCountAndSize();

        if (!(isInTrackDesignerOrManager()))
        {
            // To prevent it breaking in scenario mode.
            if (gLegacyScene == LegacyScene::scenarioEditor)
            {
                selectScenarioEditorObjects();
            }
        }

        ResetSelectedObjectCountAndSize();
    }

    /**
     *
     *  rct2: 0x006AB316
     */
    void ObjectFlagsClear()
    {
        _objectSelectionFlags.clear();
        _objectSelectionFlags.shrink_to_fit();
    }

    /**
     *
     *  rct2: 0x00685791
     */
    static void RemoveSelectedObjectsFromResearch(const ObjectEntryDescriptor& descriptor)
    {
        auto& objManager = GetContext()->GetObjectManager();
        auto obj = objManager.GetLoadedObject(descriptor);
        if (obj != nullptr)
        {
            auto entryIndex = objManager.GetLoadedObjectEntryIndex(obj);
            switch (obj->GetObjectType())
            {
                case ObjectType::ride:
                {
                    auto rideEntry = GetRideEntryByIndex(entryIndex);
                    for (auto rideType : rideEntry->ride_type)
                    {
                        ResearchItem tmp = {};
                        tmp.type = Research::EntryType::ride;
                        tmp.entryIndex = entryIndex;
                        tmp.baseRideType = rideType;
                        ResearchRemove(tmp);
                    }
                    break;
                }
                case ObjectType::sceneryGroup:
                {
                    ResearchItem tmp = {};
                    tmp.type = Research::EntryType::scenery;
                    tmp.entryIndex = entryIndex;
                    tmp.baseRideType = 0;
                    ResearchRemove(tmp);
                    break;
                }
                default:
                    break;
            }
        }
    }

    /**
     *
     *  rct2: 0x006ABB66
     */
    void UnloadUnselectedObjects()
    {
        auto numItems = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        const auto* items = ObjectRepositoryGetItems();
        std::vector<ObjectEntryDescriptor> objectsToUnload;

        for (int32_t i = 0; i < numItems; i++)
        {
            if (!(_objectSelectionFlags[i].has(ObjectSelectionFlag::selected)))
            {
                auto descriptor = ObjectEntryDescriptor(items[i]);
                if (!IsIntransientObjectType(items[i].Type))
                {
                    RemoveSelectedObjectsFromResearch(descriptor);
                    objectsToUnload.push_back(descriptor);
                }
            }
        }
        ObjectManagerUnloadObjects(objectsToUnload);
    }

    /**
     *
     *  rct2: 0x006AA805
     */
    static void selectScenarioEditorObjects()
    {
        if (_numSelectedObjectsForType[0] == 0)
        {
            for (auto designerSelectedObject : kCommonScenarioAndTrackDesignerObjects)
            {
                ObjectSelectionSelectObject(
                    0, { InputFlag::select, InputFlag::unk1, InputFlag::selectObjectsInSceneryGroup },
                    ObjectEntryDescriptor(designerSelectedObject));
            }
            for (auto defaultSelectedObject : kDefaultScenarioObjects)
            {
                ObjectSelectionSelectObject(
                    0, { InputFlag::select, InputFlag::unk1, InputFlag::selectObjectsInSceneryGroup },
                    ObjectEntryDescriptor(defaultSelectedObject));
            }
        }
    }

    static void selectTrackDesignerObjects()
    {
        if (_numSelectedObjectsForType[0] == 0)
        {
            for (auto designerSelectedObject : kCommonScenarioAndTrackDesignerObjects)
            {
                ObjectSelectionSelectObject(
                    0, { InputFlag::select, InputFlag::unk1, InputFlag::selectObjectsInSceneryGroup },
                    ObjectEntryDescriptor(designerSelectedObject));
            }
        }
    }

    /**
     * Replaces the previously selected water palette with the palette in the specified item immediately.
     */
    static void ReplaceSelectedWaterPalette(const ObjectRepositoryItem* item)
    {
        auto& objectManager = GetContext()->GetObjectManager();
        auto* oldPalette = objectManager.GetLoadedObject<WaterObject>(0);

        if (oldPalette != nullptr)
        {
            const std::vector<ObjectEntryDescriptor> oldEntries = { oldPalette->GetDescriptor() };
            objectManager.UnloadObjects(oldEntries);
        }

        auto newPaletteEntry = ObjectEntryDescriptor(*item);
        if (objectManager.GetLoadedObject(newPaletteEntry) != nullptr || objectManager.LoadObject(newPaletteEntry) != nullptr)
        {
            Drawing::LoadPalette();
        }
        else
        {
            LOG_ERROR("Failed to load selected palette %s", std::string(newPaletteEntry.GetName()).c_str());
        }
    }

    /**
     *
     *  rct2: 0x006AA770
     */
    void ResetSelectedObjectCountAndSize()
    {
        for (auto& objectType : _numSelectedObjectsForType)
        {
            objectType = 0;
        }

        int32_t numObjects = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();
        for (int32_t i = 0; i < numObjects; i++)
        {
            ObjectType objectType = items[i].Type;
            if (_objectSelectionFlags[i].has(ObjectSelectionFlag::selected))
            {
                _numSelectedObjectsForType[EnumValue(objectType)]++;
            }
        }
    }

    void FinishObjectSelection()
    {
        auto& gameState = getGameState();
        if (gLegacyScene == LegacyScene::trackDesigner)
        {
            SetEveryRideTypeInvented();
            SetEveryRideEntryInvented();

            auto& objManager = GetContext()->GetObjectManager();
            gameState.lastEntranceStyle = GetDefaultStationObject(objManager);

            gameState.editorStep = Editor::Step::rollerCoasterDesigner;
            Drawing::GfxInvalidateScreen();
        }
        else
        {
            SetAllSceneryItemsInvented();

            auto intent = Intent(INTENT_ACTION_SET_DEFAULT_SCENERY_CONFIG);
            ContextBroadcastIntent(&intent);

            gameState.editorStep = Editor::Step::landscapeEditor;
            Drawing::GfxInvalidateScreen();
        }
    }

    /**
     *
     *  rct2: 0x006AB54F
     */
    ResultWithMessageString ObjectSelectionSelectObject(
        uint8_t isMasterObject, InputFlags flags, const ObjectRepositoryItem* item)
    {
        if (item == nullptr)
        {
            return ObjectSelectionError(isMasterObject, STR_OBJECT_SELECTION_ERR_OBJECT_DATA_NOT_FOUND);
        }

        int32_t numObjects = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        // Get repository item index
        int32_t index = -1;
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();
        for (int32_t i = 0; i < numObjects; i++)
        {
            if (&items[i] == item)
            {
                index = i;
            }
        }

        ObjectSelectionFlags* selectionFlags = &_objectSelectionFlags[index];
        if (!flags.has(InputFlag::select))
        {
            if (!(selectionFlags->has(ObjectSelectionFlag::selected)))
            {
                return { true };
            }

            if (selectionFlags->has(ObjectSelectionFlag::inUse))
            {
                if (item->Type == ObjectType::music)
                {
                    const auto rideNames = GetRidesUsingMusicObject(item);
                    if (!rideNames.empty())
                    {
                        const auto error = FormatStringID(
                            STR_OBJECT_SELECTION_ERR_CURRENTLY_IN_USE_BY, rideNames.c_str());
                        return ObjectSelectionError(isMasterObject, error);
                    }
                }

                return ObjectSelectionError(isMasterObject, STR_OBJECT_SELECTION_ERR_CURRENTLY_IN_USE);
            }

            if (selectionFlags->has(ObjectSelectionFlag::alwaysRequired))
            {
                return ObjectSelectionError(isMasterObject, STR_OBJECT_SELECTION_ERR_ALWAYS_REQUIRED);
            }

            ObjectType objectType = item->Type;
            if (objectType == ObjectType::sceneryGroup && flags.has(InputFlag::selectObjectsInSceneryGroup))
            {
                for (const auto& sgEntry : item->SceneryGroupInfo.Entries)
                {
                    ObjectSelectionSelectObject(++isMasterObject, flags, sgEntry);
                }
            }

            _numSelectedObjectsForType[EnumValue(objectType)]--;
            selectionFlags->unset(ObjectSelectionFlag::selected);
            return { true };
        }

        if (isMasterObject == 0)
        {
            if (flags.has(InputFlag::objectAlwaysRequired))
            {
                selectionFlags->set(ObjectSelectionFlag::alwaysRequired);
            }
        }

        if (selectionFlags->has(ObjectSelectionFlag::selected))
        {
            return { true };
        }

        if (item->Flags & IsCompatibilityObject)
        {
            return ObjectSelectionError(isMasterObject, STR_OBJECT_SELECTION_ERR_COMPAT_OBJECT);
        }

        ObjectType objectType = item->Type;
        auto maxObjects = getObjectEntryGroupCount(objectType);

        if (maxObjects <= _numSelectedObjectsForType[EnumValue(objectType)])
        {
            return ObjectSelectionError(isMasterObject, STR_OBJECT_SELECTION_ERR_TOO_MANY_OF_TYPE_SELECTED);
        }

        if (objectType == ObjectType::sceneryGroup && flags.has(InputFlag::selectObjectsInSceneryGroup))
        {
            for (const auto& sgEntry : item->SceneryGroupInfo.Entries)
            {
                const auto selectionResult = ObjectSelectionSelectObject(++isMasterObject, flags, sgEntry);
                if (!selectionResult.successful)
                {
                    gSceneryGroupPartialSelectError = selectionResult.message;
                    LOG_ERROR("Could not find object: %s", std::string(sgEntry.GetName()).c_str());
                }
            }
        }
        else if (objectType == ObjectType::water)
        {
            // Replace old palette with newly selected palette immediately.
            ReplaceSelectedWaterPalette(item);
        }
        else if (objectType == ObjectType::peepNames)
        {
            PeepUpdateNames();
        }

        if (isMasterObject != 0 && !flags.has(InputFlag::unk1))
        {
            char objectName[64];
            ObjectCreateIdentifierName(objectName, 64, &item->ObjectEntry);
            const char* ref = objectName;
            const auto error = FormatStringID(STR_OBJECT_SELECTION_ERR_SHOULD_SELECT_X_FIRST, ref);
            return ObjectSelectionError(isMasterObject, error);
        }

        if (maxObjects <= _numSelectedObjectsForType[EnumValue(objectType)])
        {
            return ObjectSelectionError(isMasterObject, STR_OBJECT_SELECTION_ERR_TOO_MANY_OF_TYPE_SELECTED);
        }

        _numSelectedObjectsForType[EnumValue(objectType)]++;

        selectionFlags->set(ObjectSelectionFlag::selected);
        return { true };
    }

    ResultWithMessageString ObjectSelectionSelectObject(
        uint8_t isMasterObject, InputFlags flags, const ObjectEntryDescriptor& descriptor)
    {
        auto& objectRepository = GetContext()->GetObjectRepository();
        const auto* item = objectRepository.FindObject(descriptor);
        return ObjectSelectionSelectObject(isMasterObject, flags, item);
    }

    bool CheckObjectGroupAtLeastOneSelected(ObjectType checkObjectType)
    {
        auto numObjects = std::min(ObjectRepositoryGetItemsCount(), _objectSelectionFlags.size());
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();

        for (size_t i = 0; i < numObjects; i++)
        {
            auto objectType = items[i].Type;
            if (checkObjectType == objectType && (_objectSelectionFlags[i].has(ObjectSelectionFlag::selected)))
            {
                return true;
            }
        }
        return false;
    }

    bool CheckObjectGroupAtLeastOneOfPeepTypeSelected(uint8_t peepType)
    {
        auto numObjects = std::min(ObjectRepositoryGetItemsCount(), _objectSelectionFlags.size());
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();

        for (size_t i = 0; i < numObjects; i++)
        {
            const auto isAnimObjectType = items[i].Type == ObjectType::peepAnimations;
            const bool isSelected = _objectSelectionFlags[i].has(ObjectSelectionFlag::selected);
            if (isAnimObjectType && isSelected && items[i].PeepAnimationsInfo.PeepType == peepType)
            {
                return true;
            }
        }
        return false;
    }

    bool CheckObjectGroupAtLeastOneSurfaceSelected(bool queue)
    {
        auto numObjects = std::min(ObjectRepositoryGetItemsCount(), _objectSelectionFlags.size());
        const auto* items = ObjectRepositoryGetItems();
        for (size_t i = 0; i < numObjects; i++)
        {
            const auto& ori = items[i];
            auto isQueue = (ori.FootpathSurfaceInfo.Flags & FOOTPATH_ENTRY_FLAG_IS_QUEUE) != 0;
            if (ori.Type == ObjectType::footpathSurface && (_objectSelectionFlags[i].has(ObjectSelectionFlag::selected))
                && queue == isQueue)
            {
                return true;
            }
        }
        return false;
    }

    int32_t RemoveUnusedObjects()
    {
        Sub6AB211();
        SetupInUseSelectionFlags();

        int32_t numObjects = static_cast<int32_t>(ObjectRepositoryGetItemsCount());
        const ObjectRepositoryItem* items = ObjectRepositoryGetItems();

        int32_t numUnselectedObjects = 0;
        for (int32_t i = 0; i < numObjects; i++)
        {
            if (_objectSelectionFlags[i].has(ObjectSelectionFlag::selected))
            {
                if (!(_objectSelectionFlags[i].has(ObjectSelectionFlag::inUse))
                    && !(_objectSelectionFlags[i].has(ObjectSelectionFlag::alwaysRequired)))
                {
                    const ObjectRepositoryItem* item = &items[i];
                    ObjectType objectType = item->Type;
                    if (ObjectTypeIsIntransient(objectType))
                        continue;

                    // The water type controls the entire palette. Removing that object can badly break the game state.
                    if (objectType == ObjectType::water)
                        continue;

                    // Avoid the used peep names object being deleted as no in-use checks are performed.
                    if (objectType == ObjectType::peepNames)
                        continue;

                    // Avoid deleting peep animation objects, as it ensures we don't delete the last ones for a kind of peep.
                    if (objectType == ObjectType::peepAnimations)
                        continue;

                    // Avoid deleting climate objects, as they're not bound to entities.
                    if (objectType == ObjectType::climate)
                        continue;

                    // It’s hard to determine exactly if a scenery group is used, so do not remove these automatically.
                    if (objectType == ObjectType::sceneryGroup)
                        continue;

                    _numSelectedObjectsForType[EnumValue(objectType)]--;
                    _objectSelectionFlags[i].unset(ObjectSelectionFlag::selected);
                    numUnselectedObjects++;
                }
            }
        }
        UnloadUnselectedObjects();
        ObjectFlagsClear();

        auto intent = Intent(INTENT_ACTION_REFRESH_SCENERY);
        ContextBroadcastIntent(&intent);

        return numUnselectedObjects;
    }

    static constexpr StringId kEditorStepNames[] = {
        STR_EDITOR_STEP_OBJECT_SELECTION,       // Editor::Step::objectSelection
        STR_EDITOR_STEP_LANDSCAPE_EDITOR,       // Editor::Step::landscapeEditor
        STR_EDITOR_STEP_INVENTIONS_LIST_SET_UP, // Editor::Step::inventionsListSetUp
        STR_EDITOR_STEP_OPTIONS_SELECTION,      // Editor::Step::optionsSelection
        STR_EDITOR_STEP_OBJECTIVE_SELECTION,    // Editor::Step::objectiveSelection
        STR_EDITOR_STEP_SCENARIO_DETAILS,       // Editor::Step::scenarioDetails
        STR_EDITOR_STEP_SAVE_SCENARIO,          // Editor::Step::saveScenario
        STR_EDITOR_STEP_ROLLERCOASTER_DESIGNER, // Editor::Step::rollerCoasterDesigner
        STR_EDITOR_STEP_TRACK_DESIGNS_MANAGER,  // Editor::Step::designsManager
    };

    StringId getStepStringId(Step step)
    {
        return kEditorStepNames[EnumValue(step)];
    }

} // namespace OpenRCT2::Editor
