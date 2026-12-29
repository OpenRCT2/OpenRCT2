/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <algorithm>
#include <array>
#include <openrct2-ui/interface/Widget.h>
#include <openrct2-ui/interface/Window.h>
#include <openrct2-ui/windows/Windows.h>
#include <openrct2/Context.h>
#include <openrct2/drawing/Drawing.Screen.h>
#include <openrct2/drawing/Drawing.h>
#include <openrct2/drawing/Rectangle.h>
#include <openrct2/drawing/Text.h>
#include <openrct2/interface/Viewport.h>
#include <openrct2/localisation/Formatter.h>
#include <openrct2/paint/BoundBoxDebug.h>
#include <openrct2/paint/BoundBoxScan.h>
#include <openrct2/ui/UiContext.h>
#include <openrct2/ui/WindowManager.h>

namespace OpenRCT2::Ui::Windows
{
    using namespace Drawing;
    using BoundBoxScan::Order;

    enum WindowBoundBoxEditorWidgetIdx : WidgetIndex
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_PICK,
        WIDX_PREVIOUS,
        WIDX_NEXT,
        WIDX_INFO,
        // Each spinner has a field, a button to increase, and a button to decrease.
        WIDX_SPINNERS,
        WIDX_SPINNERS_END = WIDX_SPINNERS + 6 * 3,
        WIDX_ORDER_AUTO = WIDX_SPINNERS_END,
        WIDX_ORDER_IN_FRONT,
        WIDX_ORDER_BEHIND,
        WIDX_CHECK,
        WIDX_SUGGEST,
        WIDX_RESULT,
        WIDX_RESET,
        WIDX_RESET_ALL,
        WIDX_COPY,
        WIDX_COPY_ALL,
    };

    static constexpr StringId kWindowTitle = STR_BOUND_BOX_EDITOR_TITLE;
    static constexpr ScreenSize kWindowSize = { 300, 262 };
    static constexpr int32_t kLabelWidth = 50;
    static constexpr int32_t kSpinnerWidth = 74;
    static constexpr int32_t kSpinnerRow1 = 97;
    static constexpr int32_t kSpinnerRow2 = 113;

    static constexpr ScreenCoordsXY spinnerPos(int32_t index)
    {
        return { kLabelWidth + 8 + (index % 3) * (kSpinnerWidth + 4), index < 3 ? kSpinnerRow1 : kSpinnerRow2 };
    }

    // clang-format off
    static constexpr auto kWidgets = makeWidgets(
        makeWindowShim(kWindowTitle, kWindowSize),
        makeWidget({   6,  19 }, { 140, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_PICK,     STR_BOUND_BOX_EDITOR_PICK_TIP),
        makeWidget({ 150,  19 }, {  70, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_PREVIOUS, STR_BOUND_BOX_EDITOR_PREVIOUS_TIP),
        makeWidget({ 224,  19 }, {  70, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_NEXT,     STR_BOUND_BOX_EDITOR_NEXT_TIP),
        makeWidget({   6,  37 }, { 288, 54 }, WidgetType::empty,  WindowColour::secondary),
        makeHoldableSpinnerWidgets(spinnerPos(0), { kSpinnerWidth, 13 }, WidgetType::spinner, WindowColour::secondary),
        makeHoldableSpinnerWidgets(spinnerPos(1), { kSpinnerWidth, 13 }, WidgetType::spinner, WindowColour::secondary),
        makeHoldableSpinnerWidgets(spinnerPos(2), { kSpinnerWidth, 13 }, WidgetType::spinner, WindowColour::secondary),
        makeHoldableSpinnerWidgets(spinnerPos(3), { kSpinnerWidth, 13 }, WidgetType::spinner, WindowColour::secondary),
        makeHoldableSpinnerWidgets(spinnerPos(4), { kSpinnerWidth, 13 }, WidgetType::spinner, WindowColour::secondary),
        makeHoldableSpinnerWidgets(spinnerPos(5), { kSpinnerWidth, 13 }, WidgetType::spinner, WindowColour::secondary),
        makeWidget({  58, 131 }, {  76, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_TRAIN_AUTO,     STR_BOUND_BOX_EDITOR_TRAIN_AUTO_TIP),
        makeWidget({ 138, 131 }, {  76, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_TRAIN_IN_FRONT, STR_BOUND_BOX_EDITOR_TRAIN_IN_FRONT_TIP),
        makeWidget({ 218, 131 }, {  76, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_TRAIN_BEHIND,   STR_BOUND_BOX_EDITOR_TRAIN_BEHIND_TIP),
        makeWidget({   6, 149 }, { 142, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_CHECK,          STR_BOUND_BOX_EDITOR_CHECK_TIP),
        makeWidget({ 152, 149 }, { 142, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_SUGGEST,        STR_BOUND_BOX_EDITOR_SUGGEST_TIP),
        makeWidget({   6, 167 }, { 288, 54 }, WidgetType::empty,  WindowColour::secondary),
        makeWidget({   6, 224 }, { 142, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_RESET,          STR_BOUND_BOX_EDITOR_RESET_TIP),
        makeWidget({ 152, 224 }, { 142, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_RESET_ALL,      STR_BOUND_BOX_EDITOR_RESET_ALL_TIP),
        makeWidget({   6, 242 }, { 142, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_COPY,           STR_BOUND_BOX_EDITOR_COPY_TIP),
        makeWidget({ 152, 242 }, { 142, 14 }, WidgetType::button, WindowColour::secondary, STR_BOUND_BOX_EDITOR_COPY_ALL,       STR_BOUND_BOX_EDITOR_COPY_ALL_TIP)
    );
    // clang-format on

    static_assert(std::size(kWidgets) == WIDX_COPY_ALL + 1);

    class BoundBoxEditorWindow final : public Window
    {
    private:
        std::vector<BoundBoxScan::PickedSprite> _sprites;
        size_t _selected = 0;
        std::vector<BoundBoxScan::Rule> _rules;
        std::array<std::string, 6> _values;
        std::vector<std::string> _result;

        BoundBoxScan::PickedSprite* getSelected()
        {
            return _selected < _sprites.size() ? &_sprites[_selected] : nullptr;
        }

        static bool isEditable(const BoundBoxScan::PickedSprite& sprite)
        {
            // The boxes of vehicles are shared by all rides.
            return sprite.record.item != ViewportInteractionItem::entity;
        }

        static int32_t& getValue(BoundBoxXYZ& box, int32_t index)
        {
            auto& coords = index < 3 ? box.offset : box.length;
            switch (index % 3)
            {
                case 0:
                    return coords.x;
                case 1:
                    return coords.y;
                default:
                    return coords.z;
            }
        }

        Order getRule(const BoundBoxDebug::Key& key) const
        {
            const auto it = std::find_if(_rules.begin(), _rules.end(), [&](const auto& rule) { return rule.key == key; });
            return it == _rules.end() ? Order::unknown : it->order;
        }

        void setRule(Order order)
        {
            const auto* sprite = getSelected();
            if (sprite == nullptr)
                return;
            std::erase_if(_rules, [&](const auto& rule) { return rule.key == sprite->record.key; });
            if (order != Order::unknown)
                _rules.push_back({ sprite->record.key, order });
            _result.clear();
            invalidate();
        }

        void select(size_t index)
        {
            _selected = index;
            _result.clear();
            const auto* sprite = getSelected();
            BoundBoxDebug::setHighlight(sprite != nullptr ? std::optional(sprite->record.key) : std::nullopt);
            GfxInvalidateScreen();
        }

        void applyBox(const BoundBoxXYZ& box)
        {
            auto* sprite = getSelected();
            if (sprite == nullptr || !isEditable(*sprite))
                return;
            sprite->record.box = box;
            BoundBoxDebug::setOverride(sprite->record.key, box, sprite->record.source);
            _result.clear();
            GfxInvalidateScreen();
        }

        void check()
        {
            const auto* sprite = getSelected();
            if (sprite == nullptr || !sprite->piece.has_value())
                return;
            _result.clear();
            int32_t numOtherSprites = 0;
            for (const auto& result : BoundBoxScan::scan(*sprite->piece, _rules))
            {
                if (!(result.record.key == sprite->record.key))
                {
                    numOtherSprites += result.numWrong > 0 ? 1 : 0;
                    continue;
                }
                if (result.numKnown == 0)
                {
                    _result.push_back("The train never overlaps this sprite, or the right order is unclear.");
                }
                else if (result.numWrong == 0)
                {
                    _result.push_back("Correct at all " + std::to_string(result.numKnown) + " train positions.");
                }
                else
                {
                    _result.push_back(
                        "Wrong at " + std::to_string(result.numWrong) + " of " + std::to_string(result.numKnown)
                        + " train positions.");
                    _result.push_back(
                        "Wrongly in front: " + std::to_string(result.numWronglyInFront) + ", wrongly behind: "
                        + std::to_string(result.numWronglyBehind) + ", flickers: " + std::to_string(result.numFlickers));
                }
            }
            if (numOtherSprites > 0)
                _result.push_back("Other sprites of this piece with problems: " + std::to_string(numOtherSprites));
            invalidate();
        }

        void suggest()
        {
            const auto* sprite = getSelected();
            if (sprite == nullptr || !sprite->piece.has_value())
                return;
            const auto suggestion = BoundBoxScan::suggest(*sprite->piece, sprite->record.key, _rules);
            if (!suggestion.has_value())
            {
                _result = { "No better box found. Either there is no problem,", "or the sprite has to be split." };
                invalidate();
                return;
            }
            applyBox(suggestion->box);
            _result = { "Applied a new box. Train positions that are wrong:",
                        std::to_string(suggestion->numWrongAfter) + ", was " + std::to_string(suggestion->numWrongBefore)
                            + "." };
        }

        void copy(bool all)
        {
            std::string text;
            if (all)
            {
                for (const auto& entry : BoundBoxDebug::getOverrides())
                    text += BoundBoxDebug::toSourceCode(entry) + "\n";
            }
            else if (const auto* sprite = getSelected(); sprite != nullptr)
            {
                text = BoundBoxDebug::toSourceCode(sprite->record.box);
            }
            if (!text.empty() && GetContext()->GetUiContext().SetClipboardText(text.c_str()))
            {
                _result = { "Copied to the clipboard." };
                invalidate();
            }
        }

    public:
        void onOpen() override
        {
            setWidgets(kWidgets);
            initScrollWidgets();
            WindowPushOthersBelow(*this);
            colours[0] = Drawing::Colour::grey;
            colours[1] = Drawing::Colour::grey;
            colours[2] = Drawing::Colour::grey;
            ToolSet(*this, WIDX_PICK, Tool::crosshair);
        }

        void onClose() override
        {
            // The changes are kept, so that they can be compared with the window out of the way.
            BoundBoxDebug::setHighlight(std::nullopt);
            if (isToolActive(WindowClass::boundBoxEditor))
                ToolCancel();
            GfxInvalidateScreen();
        }

        void onMouseDown(WidgetIndex widgetIndex) override
        {
            if (widgetIndex < WIDX_SPINNERS || widgetIndex >= WIDX_SPINNERS_END)
                return;
            const auto* sprite = getSelected();
            const auto button = (widgetIndex - WIDX_SPINNERS) % 3;
            if (sprite == nullptr || button == 0)
                return;
            const auto index = (widgetIndex - WIDX_SPINNERS) / 3;
            auto box = sprite->record.box;
            auto& value = getValue(box, index);
            value = std::clamp(value + (button == 1 ? 1 : -1), index < 3 ? -512 : 0, 512);
            applyBox(box);
        }

        void onMouseUp(WidgetIndex widgetIndex) override
        {
            switch (widgetIndex)
            {
                case WIDX_CLOSE:
                    close();
                    break;
                case WIDX_PICK:
                    if (isToolActive(WindowClass::boundBoxEditor))
                        ToolCancel();
                    else
                        ToolSet(*this, WIDX_PICK, Tool::crosshair);
                    invalidate();
                    break;
                case WIDX_PREVIOUS:
                    select((_selected + _sprites.size() - 1) % _sprites.size());
                    break;
                case WIDX_NEXT:
                    select((_selected + 1) % _sprites.size());
                    break;
                case WIDX_ORDER_AUTO:
                    setRule(Order::unknown);
                    break;
                case WIDX_ORDER_IN_FRONT:
                    setRule(Order::trainInFront);
                    break;
                case WIDX_ORDER_BEHIND:
                    setRule(Order::trainBehind);
                    break;
                case WIDX_CHECK:
                    check();
                    break;
                case WIDX_SUGGEST:
                    suggest();
                    break;
                case WIDX_RESET:
                    if (const auto* sprite = getSelected(); sprite != nullptr)
                        applyBox(sprite->record.key.box);
                    break;
                case WIDX_RESET_ALL:
                    BoundBoxDebug::clearOverrides();
                    for (auto& sprite : _sprites)
                        sprite.record.box = sprite.record.key.box;
                    _result.clear();
                    GfxInvalidateScreen();
                    break;
                case WIDX_COPY:
                    copy(false);
                    break;
                case WIDX_COPY_ALL:
                    copy(true);
                    break;
            }
        }

        void onToolDown(WidgetIndex widgetIndex, const ScreenCoordsXY& screenCoords) override
        {
            auto* window = GetWindowManager()->FindFromPoint(screenCoords);
            if (window == nullptr || window->viewport == nullptr)
                return;
            _sprites = BoundBoxScan::pick(*window->viewport, screenCoords);
            // The ground is behind everything, and rarely what is being looked for.
            const auto isTrack = [](const auto& sprite) { return sprite.record.item == ViewportInteractionItem::ride; };
            const auto it = std::find_if(_sprites.begin(), _sprites.end(), isTrack);
            select(it == _sprites.end() ? 0 : static_cast<size_t>(it - _sprites.begin()));
        }

        void onToolAbort(WidgetIndex widgetIndex) override
        {
            invalidate();
        }

        void onViewportRotate() override
        {
            // Directions are relative to the view, so these are no longer the sprites that are on the screen.
            _sprites.clear();
            select(0);
        }

        void onPrepareDraw() override
        {
            auto* sprite = getSelected();
            const bool canEdit = sprite != nullptr && isEditable(*sprite);
            const bool canCheck = canEdit && sprite->piece.has_value();

            for (int32_t i = 0; i < 6; i++)
            {
                _values[i] = sprite != nullptr ? std::to_string(getValue(sprite->record.box, i)) : "";
                const auto widget = static_cast<WidgetIndex>(WIDX_SPINNERS + i * 3);
                widgets[widget].setString(_values[i].c_str());
                for (WidgetIndex j = 0; j < 3; j++)
                    setWidgetDisabled(widget + j, !canEdit);
            }
            setWidgetDisabled(WIDX_PREVIOUS, _sprites.size() < 2);
            setWidgetDisabled(WIDX_NEXT, _sprites.size() < 2);
            for (const auto widget : { WIDX_ORDER_AUTO, WIDX_ORDER_IN_FRONT, WIDX_ORDER_BEHIND, WIDX_CHECK, WIDX_SUGGEST })
                setWidgetDisabled(widget, !canCheck);
            setWidgetDisabled(WIDX_RESET, !canEdit);
            setWidgetDisabled(WIDX_COPY, sprite == nullptr);

            const auto rule = sprite != nullptr ? getRule(sprite->record.key) : Order::unknown;
            setWidgetPressed(WIDX_PICK, isToolActive(WindowClass::boundBoxEditor));
            setWidgetPressed(WIDX_ORDER_AUTO, canCheck && rule == Order::unknown);
            setWidgetPressed(WIDX_ORDER_IN_FRONT, canCheck && rule == Order::trainInFront);
            setWidgetPressed(WIDX_ORDER_BEHIND, canCheck && rule == Order::trainBehind);
        }

        void onDraw(Drawing::RenderTarget& rt) override
        {
            drawWidgets(rt);

            const auto drawLines = [&](WidgetIndex widget, const std::vector<std::string>& lines) {
                auto pos = windowPos + ScreenCoordsXY{ widgets[widget].left + 2, widgets[widget].top + 2 };
                for (const auto& line : lines)
                {
                    drawTextEllipsised(rt, pos, widgets[widget].width() - 4, line, { colours[1] });
                    pos.y += 13;
                }
            };

            const auto labelX = windowPos.x + 8;
            drawText(rt, { labelX, windowPos.y + kSpinnerRow1 + 1 }, STR_BOUND_BOX_EDITOR_OFFSET, { colours[1] });
            drawText(rt, { labelX, windowPos.y + kSpinnerRow2 + 1 }, STR_BOUND_BOX_EDITOR_SIZE, { colours[1] });
            drawText(
                rt, { labelX, windowPos.y + widgets[WIDX_ORDER_AUTO].top + 2 }, STR_BOUND_BOX_EDITOR_TRAIN, { colours[1] });

            const auto* sprite = getSelected();
            if (sprite == nullptr)
            {
                drawLines(WIDX_INFO, { "Click a sprite in the park to select it." });
                return;
            }

            const auto& record = sprite->record;
            std::string position = "Sprite " + std::to_string(record.key.image) + " (" + std::to_string(_selected + 1) + " of "
                + std::to_string(_sprites.size()) + ", front to back)";
            std::string details;
            if (record.item == ViewportInteractionItem::entity)
                details = "Vehicles and people cannot be changed.";
            else if (sprite->piece.has_value())
                details = "Piece " + std::to_string(EnumValue(sprite->piece->type)) + ", part "
                    + std::to_string(sprite->sequence) + ", direction " + std::to_string(sprite->piece->direction);
            drawLines(
                WIDX_INFO,
                { position, BoundBoxDebug::sourceName(record.source), BoundBoxDebug::functionName(record.source), details });
            drawLines(WIDX_RESULT, _result);
        }
    };

    WindowBase* BoundBoxEditorOpen()
    {
        auto* windowMgr = GetWindowManager();
        return windowMgr->FocusOrCreate<BoundBoxEditorWindow>(WindowClass::boundBoxEditor, kWindowSize, {});
    }
} // namespace OpenRCT2::Ui::Windows
