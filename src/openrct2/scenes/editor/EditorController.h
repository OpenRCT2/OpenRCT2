/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include "../../actions/ResultWithMessage.h"
#include "../../core/EnumUtils.hpp"
#include "../../core/FlagHolder.hpp"
#include "../../core/StringTypes.h"
#include "../../localisation/StringIdType.h"
#include "../../object/ObjectRepository.h"
#include "../../object/ObjectTypes.h"

#include <memory>
#include <optional>
#include <utility>

namespace OpenRCT2
{
    struct IObjectManager;

    struct ObjectEntryDescriptor;
    enum class ObjectSelectionFlag : uint8_t;
    using ObjectSelectionFlags = FlagHolder<uint8_t, ObjectSelectionFlag>;
} // namespace OpenRCT2

namespace OpenRCT2::Editor
{
    enum class InputFlag : uint8_t
    {
        select, // Set when you want to select an object, not set when you want to deselect it.
        unk1,
        selectObjectsInSceneryGroup,
        objectAlwaysRequired,
    };
    using InputFlags = FlagHolder<uint8_t, InputFlag>;

    enum class Step : uint8_t;

    struct IObjectSelectionSession
    {
        virtual ~IObjectSelectionSession() = default;

        virtual ObjectSelectionFlags& TakeObjectSelectionFlags(size_t index) = 0;
        virtual uint32_t GetNumSelectedObjectsForType(ObjectType objectType) const = 0;

        virtual ResultWithMessageString SelectObject(uint8_t isMasterObject, InputFlags flags, const ObjectRepositoryItem* item)
            = 0;

        virtual ObjectSelectionFlags GetSelectedObjectFlags(ObjectType objectType, size_t index) const = 0;
        virtual void ClearSelectedObject(ObjectType objectType, size_t index) = 0;
        virtual void SetSelectedObject(ObjectType objectType, size_t index, ObjectSelectionFlags flags) = 0;

        virtual bool LoadSelectedObjects() = 0;
        virtual void UnloadUnselectedObjects() = 0;
        virtual size_t RemoveUnusedObjects() = 0;

        virtual std::pair<ObjectType, StringId> CheckObjectSelection() const = 0;

        // When C++23 is available, this can become std::ranges::zip_view
        class ObjectEnumerator
        {
        public:
            ObjectEnumerator(std::span<const ObjectRepositoryItem> items, std::span<ObjectSelectionFlags> selectionFlags)
                : _items(items)
                , _selectionFlags(selectionFlags)
            {
            }

            struct iterator
            {
                const ObjectRepositoryItem* _item;
                ObjectSelectionFlags* _selectionFlags;

                iterator(const ObjectRepositoryItem* item, ObjectSelectionFlags* selectionFlags)
                    : _item(item)
                    , _selectionFlags(selectionFlags)
                {
                }

                std::pair<const ObjectRepositoryItem&, ObjectSelectionFlags&> operator*() const
                {
                    return { *_item, *_selectionFlags };
                }

                iterator& operator++()
                {
                    ++_item;
                    ++_selectionFlags;
                    return *this;
                }

                friend bool operator==(const iterator& lhs, const iterator& rhs)
                {
                    return lhs._item == rhs._item;
                }
            };

            iterator begin() const
            {
                return { _items.data(), _selectionFlags.data() };
            }
            iterator end() const
            {
                return { _items.data() + _items.size(), _selectionFlags.data() + _selectionFlags.size() };
            }

        private:
            std::span<const ObjectRepositoryItem> _items;
            std::span<ObjectSelectionFlags> _selectionFlags;
        };

        virtual ObjectEnumerator EnumerateObjects() const = 0;
    };

    std::unique_ptr<IObjectSelectionSession> CreateEditorSession(IObjectManager& manager, IObjectRepository& repository);

    void ObjectListLoad();
    ResultWithMessage CheckPark();

    void FinishObjectSelection();

    /**
     * Removes all unused objects from the object selection.
     * @return The number of removed objects.
     */
    std::optional<size_t> RemoveUnusedObjects();

    StringId getStepStringId(Step step);
} // namespace OpenRCT2::Editor
