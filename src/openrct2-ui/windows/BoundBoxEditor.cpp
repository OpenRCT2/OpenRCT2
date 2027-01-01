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
#include <openrct2/interface/Window.h>
#include <openrct2/localisation/Formatter.h>
#include <openrct2/paint/BoundBoxDebug.h>
#include <openrct2/paint/BoundBoxScan.h>
#include <openrct2/paint/BoundBoxTrain.h>
#include <openrct2/ui/UiContext.h>
#include <openrct2/ui/WindowManager.h>
#include <set>

namespace OpenRCT2::Ui::Windows
{
    using namespace Drawing;
    using BoundBoxScan::Order;

    enum WindowBoundBoxEditorWidgetIdx : WidgetIndex
    {
        WIDX_BACKGROUND,
        WIDX_TITLE,
        WIDX_CLOSE,
        WIDX_RESIZE,
        WIDX_FIND_PROBLEMS,
        WIDX_PREVIOUS_PROBLEM,
        WIDX_NEXT_PROBLEM,
        WIDX_PICK,
        WIDX_DOWN,
        WIDX_UP,
        WIDX_INFO,
        WIDX_SPINNERS,
        WIDX_SPINNERS_END = WIDX_SPINNERS + 6 * 3,
        WIDX_ORDER_AUTO = WIDX_SPINNERS_END,
        WIDX_ORDER_IN_FRONT,
        WIDX_ORDER_BEHIND,
        WIDX_TRAIN,
        WIDX_TRAIN_BACKWARDS,
        WIDX_TRAIN_FORWARDS,
        WIDX_NEXT_WRONG_SPOT,
        WIDX_SUGGEST,
        WIDX_RESULT,
        WIDX_RESET,
        WIDX_RESET_ALL,
        WIDX_COPY,
        WIDX_COPY_ALL,
    };

    static constexpr StringId kWindowTitle = STR_BOUND_BOX_EDITOR_TITLE;
    static constexpr ScreenSize kWindowSize = { 330, 320 };
    static constexpr ScreenSize kMaxWindowSize = { 1200, 800 };
    static constexpr int32_t kMargin = 6;
    static constexpr int32_t kGap = 4;
    static constexpr int32_t kLabelWidth = 56;
    static constexpr int32_t kRowHeight = 18;
    static constexpr int32_t kButtonHeight = 14;
    static constexpr int32_t kLineHeight = 13;
    static constexpr int32_t kNumInfoLines = 4;

    static constexpr Widget makeButton(StringId text, StringId tooltip)
    {
        return makeWidget({ 0, 0 }, { 1, 1 }, WidgetType::button, WindowColour::secondary, text, tooltip);
    }

    static constexpr Widget makeHoldableButton(StringId text, StringId tooltip)
    {
        return makeHoldableWidget({ 0, 0 }, { 1, 1 }, WidgetType::button, WindowColour::secondary, text, tooltip);
    }

    static constexpr auto makeSpinner()
    {
        return makeHoldableSpinnerWidgets({ 0, 0 }, { 40, 13 }, WidgetType::spinner, WindowColour::secondary);
    }

    static constexpr auto kWidgets = makeWidgets(
        makeWindowShim(kWindowTitle, kWindowSize),
        makeWidget({ 0, 14 }, { kWindowSize.width, kWindowSize.height - 14 }, WidgetType::resize, WindowColour::secondary),
        makeButton(STR_BOUND_BOX_EDITOR_FIND_PROBLEMS, STR_BOUND_BOX_EDITOR_FIND_PROBLEMS_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_PREVIOUS, STR_BOUND_BOX_EDITOR_PREVIOUS_PROBLEM_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_NEXT, STR_BOUND_BOX_EDITOR_NEXT_PROBLEM_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_PICK, STR_BOUND_BOX_EDITOR_PICK_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_DOWN, STR_BOUND_BOX_EDITOR_DOWN_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_UP, STR_BOUND_BOX_EDITOR_UP_TIP),
        makeWidget({ 0, 0 }, { 1, 1 }, WidgetType::empty, WindowColour::secondary), makeSpinner(), makeSpinner(), makeSpinner(),
        makeSpinner(), makeSpinner(), makeSpinner(),
        makeButton(STR_BOUND_BOX_EDITOR_TRAIN_AUTO, STR_BOUND_BOX_EDITOR_TRAIN_AUTO_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_TRAIN_IN_FRONT, STR_BOUND_BOX_EDITOR_TRAIN_IN_FRONT_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_TRAIN_BEHIND, STR_BOUND_BOX_EDITOR_TRAIN_BEHIND_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_SHOW_TRAIN, STR_BOUND_BOX_EDITOR_SHOW_TRAIN_TIP),
        makeHoldableButton(STR_BOUND_BOX_EDITOR_BACKWARDS, STR_BOUND_BOX_EDITOR_BACKWARDS_TIP),
        makeHoldableButton(STR_BOUND_BOX_EDITOR_FORWARDS, STR_BOUND_BOX_EDITOR_FORWARDS_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_NEXT_WRONG_SPOT, STR_BOUND_BOX_EDITOR_NEXT_WRONG_SPOT_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_SUGGEST, STR_BOUND_BOX_EDITOR_SUGGEST_TIP),
        makeWidget({ 0, 0 }, { 1, 1 }, WidgetType::empty, WindowColour::secondary),
        makeButton(STR_BOUND_BOX_EDITOR_RESET, STR_BOUND_BOX_EDITOR_RESET_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_RESET_ALL, STR_BOUND_BOX_EDITOR_RESET_ALL_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_COPY, STR_BOUND_BOX_EDITOR_COPY_TIP),
        makeButton(STR_BOUND_BOX_EDITOR_COPY_ALL, STR_BOUND_BOX_EDITOR_COPY_ALL_TIP));

    static_assert(std::size(kWidgets) == WIDX_COPY_ALL + 1);

    class BoundBoxEditorWindow final : public Window
    {
    private:
        std::vector<BoundBoxScan::PickedSprite> _sprites;
        size_t _selected = 0;
        std::vector<BoundBoxScan::Rule> _rules;
        std::array<std::string, 6> _values;
        std::vector<std::string> _result;
        std::vector<int32_t> _wrongSteps;
        std::vector<BoundBoxScan::Problem> _problems;
        size_t _currentProblem = 0;
        bool _hasSearched = false;
        bool _showTrain = true;

        BoundBoxScan::PickedSprite* getSelected()
        {
            return _selected < _sprites.size() ? &_sprites[_selected] : nullptr;
        }

        static bool isEditable(const BoundBoxScan::PickedSprite& sprite)
        {
            return sprite.record.item != ViewportInteractionItem::entity && sprite.record.item != ViewportInteractionItem::none;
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
            check();
        }

        void select(size_t index)
        {
            _selected = index;
            const auto* sprite = getSelected();
            BoundBoxDebug::setHighlight(sprite != nullptr ? std::optional(sprite->record.key) : std::nullopt);
            check();
            updateTrain();
            GfxInvalidateScreen();
        }

        void updateTrain()
        {
            const auto* sprite = getSelected();
            if (!_showTrain || sprite == nullptr || !sprite->piece.has_value())
            {
                BoundBoxTrain::hide();
                return;
            }
            auto position = sprite->trainPosition;
            if (const auto current = BoundBoxTrain::getPosition(); current.has_value() && current->isOnSamePiece(position))
                return;
            if (position.step == 0)
            {
                position.step = _wrongSteps.empty() ? BoundBoxTrain::getNumSteps(position) / 2
                                                    : _wrongSteps[_wrongSteps.size() / 2];
            }
            BoundBoxTrain::show(position);
        }

        void moveTrain(int32_t steps)
        {
            BoundBoxTrain::move(steps);
            GfxInvalidateScreen();
        }

        void showNextWrongSpot()
        {
            const auto* sprite = getSelected();
            if (sprite == nullptr || _wrongSteps.empty())
                return;
            auto position = sprite->trainPosition;
            const auto current = BoundBoxTrain::getPosition();
            const auto step = current.has_value() && current->isOnSamePiece(position) ? current->step : -1;
            auto it = std::find_if(_wrongSteps.begin(), _wrongSteps.end(), [&](int32_t wrong) {
                return wrong > step && std::find(_wrongSteps.begin(), _wrongSteps.end(), wrong - 1) == _wrongSteps.end();
            });
            position.step = it == _wrongSteps.end() ? _wrongSteps.front() : *it;
            _showTrain = true;
            BoundBoxTrain::show(position);
            GfxInvalidateScreen();
        }

        void findProblems()
        {
            const auto* mainWindow = WindowGetMain();
            if (mainWindow == nullptr || mainWindow->viewport == nullptr)
                return;
            _problems = BoundBoxScan::findProblems(mainWindow->viewport->rotation, _rules);
            _hasSearched = true;
            _currentProblem = 0;
            if (_problems.empty())
                invalidate();
            else
                showProblem(0);
        }

        void showProblem(size_t index)
        {
            _currentProblem = index;
            const auto& problem = _problems[index].sprite;

            _sprites.clear();
            size_t selected = 0;
            for (const auto& result : BoundBoxScan::getSprites(*problem.piece))
            {
                if (result.record.key == problem.record.key && result.sequence == problem.sequence)
                    selected = _sprites.size();
                auto sprite = problem;
                sprite.record = result.record;
                sprite.sequence = result.sequence;
                _sprites.push_back(std::move(sprite));
            }
            std::reverse(_sprites.begin(), _sprites.end());
            selected = _sprites.size() - 1 - selected;

            BoundBoxTrain::hide();
            _showTrain = true;
            select(selected);
            if (auto* mainWindow = WindowGetMain(); mainWindow != nullptr)
                WindowScrollToLocation(*mainWindow, problem.trainPosition.origin);
        }

        void applyBox(const BoundBoxXYZ& box)
        {
            auto* sprite = getSelected();
            if (sprite == nullptr || !isEditable(*sprite))
                return;
            sprite->record.box = box;
            BoundBoxDebug::setOverride(sprite->record.key, box, sprite->record.source);
            check();
            GfxInvalidateScreen();
        }

        void check()
        {
            _result.clear();
            _wrongSteps.clear();
            invalidate();
            const auto* sprite = getSelected();
            if (sprite == nullptr || !sprite->piece.has_value())
                return;
            std::set<size_t> otherSprites;
            const auto results = BoundBoxScan::scan(*sprite->piece, _rules);
            for (size_t i = 0; i < results.size(); i++)
            {
                const auto& result = results[i];
                if (!(result.record.key == sprite->record.key) || result.sequence != sprite->sequence)
                {
                    if (result.numWrong > 0)
                        otherSprites.insert(i);
                    continue;
                }
                _wrongSteps = result.wrongSteps;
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
            if (!otherSprites.empty())
                _result.push_back("Other sprites of this piece with problems: " + std::to_string(otherSprites.size()));
        }

        void suggest()
        {
            const auto* sprite = getSelected();
            if (sprite == nullptr || !sprite->piece.has_value())
                return;
            const auto suggestion = BoundBoxScan::suggest(*sprite->piece, sprite->record.key, _rules);
            if (!suggestion.has_value())
            {
                _result.insert(
                    _result.begin(),
                    { "No clearly better box found. If the train is still",
                      "on the wrong side, the sprite may have to be split." });
                invalidate();
                return;
            }
            applyBox(suggestion->box);
            _result.insert(
                _result.begin(),
                "Best box: wrong " + std::to_string(suggestion->numWrongAfter) + " times in all views, was "
                    + std::to_string(suggestion->numWrongBefore) + ".");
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
            WindowSetResize(*this, kWindowSize, kMaxWindowSize);
            WindowPushOthersBelow(*this);
            colours[0] = Drawing::Colour::grey;
            colours[1] = Drawing::Colour::grey;
            colours[2] = Drawing::Colour::grey;
            ToolSet(*this, WIDX_PICK, Tool::crosshair);
        }

        void onClose() override
        {
            BoundBoxDebug::setHighlight(std::nullopt);
            BoundBoxTrain::hide();
            if (isToolActive(WindowClass::boundBoxEditor))
                ToolCancel();
            GfxInvalidateScreen();
        }

        void onMouseDown(WidgetIndex widgetIndex) override
        {
            if (widgetIndex == WIDX_TRAIN_BACKWARDS || widgetIndex == WIDX_TRAIN_FORWARDS)
            {
                moveTrain(widgetIndex == WIDX_TRAIN_FORWARDS ? 1 : -1);
                return;
            }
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
                case WIDX_DOWN:
                    select((_selected + 1) % _sprites.size());
                    break;
                case WIDX_UP:
                    select((_selected + _sprites.size() - 1) % _sprites.size());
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
                case WIDX_FIND_PROBLEMS:
                    findProblems();
                    break;
                case WIDX_PREVIOUS_PROBLEM:
                    showProblem((_currentProblem + _problems.size() - 1) % _problems.size());
                    break;
                case WIDX_NEXT_PROBLEM:
                    showProblem((_currentProblem + 1) % _problems.size());
                    break;
                case WIDX_TRAIN:
                    _showTrain = !BoundBoxTrain::getPosition().has_value();
                    updateTrain();
                    GfxInvalidateScreen();
                    break;
                case WIDX_NEXT_WRONG_SPOT:
                    showNextWrongSpot();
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
                    check();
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
            _sprites.clear();
            _problems.clear();
            _hasSearched = false;
            select(0);
        }

        void onResize() override
        {
            WindowSetResize(*this, kWindowSize, kMaxWindowSize);
        }

        void placeRow(int32_t left, int32_t top, WidgetIndex first, int32_t numWidgets)
        {
            const auto available = width - left - kMargin + kGap;
            for (int32_t i = 0; i < numWidgets; i++)
            {
                auto& widget = widgets[first + i];
                widget.left = left + available * i / numWidgets;
                widget.right = left + available * (i + 1) / numWidgets - kGap - 1;
                widget.top = top;
                widget.bottom = top + kButtonHeight - 1;
            }
        }

        void placeWidgets()
        {
            auto y = widgets[WIDX_TITLE].bottom + 5;
            placeRow(kMargin, y, WIDX_FIND_PROBLEMS, 3);
            y += kRowHeight;
            placeRow(kMargin, y, WIDX_PICK, 3);
            y += kRowHeight;

            widgets[WIDX_INFO].left = kMargin;
            widgets[WIDX_INFO].right = width - kMargin - 1;
            widgets[WIDX_INFO].top = y;
            widgets[WIDX_INFO].bottom = y + kNumInfoLines * kLineHeight;
            y = widgets[WIDX_INFO].bottom + 6;

            const auto available = width - kLabelWidth - kMargin + kGap;
            for (int32_t i = 0; i < 6; i++)
            {
                const auto left = kLabelWidth + available * (i % 3) / 3;
                const auto right = kLabelWidth + available * (i % 3 + 1) / 3 - kGap;
                resizeSpinner(WIDX_SPINNERS + i * 3, { left, y + (i / 3) * 16 }, { right - left, 13 });
            }
            y += 2 * 16 + 2;
            placeRow(kLabelWidth, y, WIDX_ORDER_AUTO, 3);
            y += kRowHeight;
            placeRow(kMargin, y, WIDX_TRAIN, 3);
            y += kRowHeight;
            placeRow(kMargin, y, WIDX_NEXT_WRONG_SPOT, 2);
            y += kRowHeight;

            auto bottom = height - 14 - kButtonHeight;
            placeRow(kMargin, bottom, WIDX_COPY, 2);
            bottom -= kRowHeight;
            placeRow(kMargin, bottom, WIDX_RESET, 2);

            widgets[WIDX_RESULT].left = kMargin;
            widgets[WIDX_RESULT].right = width - kMargin - 1;
            widgets[WIDX_RESULT].top = y;
            widgets[WIDX_RESULT].bottom = bottom - 4;
        }

        void onPrepareDraw() override
        {
            placeWidgets();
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
            setWidgetDisabled(WIDX_DOWN, _sprites.size() < 2);
            setWidgetDisabled(WIDX_UP, _sprites.size() < 2);
            for (const auto widget : { WIDX_ORDER_AUTO, WIDX_ORDER_IN_FRONT, WIDX_ORDER_BEHIND, WIDX_TRAIN, WIDX_SUGGEST })
                setWidgetDisabled(widget, !canCheck);
            const bool hasTrain = BoundBoxTrain::getPosition().has_value();
            setWidgetDisabled(WIDX_TRAIN_BACKWARDS, !hasTrain);
            setWidgetDisabled(WIDX_TRAIN_FORWARDS, !hasTrain);
            setWidgetDisabled(WIDX_NEXT_WRONG_SPOT, _wrongSteps.empty());
            setWidgetDisabled(WIDX_PREVIOUS_PROBLEM, _problems.size() < 2);
            setWidgetDisabled(WIDX_NEXT_PROBLEM, _problems.size() < 2);
            setWidgetPressed(WIDX_TRAIN, hasTrain);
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

            const auto getTrainText = [&]() -> std::string {
                const auto position = BoundBoxTrain::getPosition();
                const auto* selected = getSelected();
                if (!position.has_value())
                {
                    if (_showTrain && selected != nullptr && selected->piece.has_value())
                        return "This ride has no train to show.";
                    return {};
                }
                auto text = "Train: position " + std::to_string(position->step + 1) + " of "
                    + std::to_string(BoundBoxTrain::getNumSteps(*position));
                if (selected == nullptr || !position->isOnSamePiece(selected->trainPosition))
                    return text + ", on another piece";
                const bool isWrong = std::find(_wrongSteps.begin(), _wrongSteps.end(), position->step) != _wrongSteps.end();
                return text + (isWrong ? ", WRONG here" : "");
            };
            const auto getProblemText = [&]() -> std::string {
                if (!_hasSearched)
                    return {};
                if (_problems.empty())
                    return "No problems found in this view.";
                return "Problem " + std::to_string(_currentProblem + 1) + " of " + std::to_string(_problems.size())
                    + " in this view";
            };

            const auto drawLines = [&](WidgetIndex widget, const std::vector<std::string>& lines) {
                auto pos = windowPos + ScreenCoordsXY{ widgets[widget].left + 2, widgets[widget].top + 2 };
                for (const auto& line : lines)
                {
                    if (pos.y + kLineHeight > windowPos.y + widgets[widget].bottom + 2)
                        break;
                    drawTextEllipsised(rt, pos, widgets[widget].width() - 4, line, { colours[1] });
                    pos.y += kLineHeight;
                }
            };

            const auto labelX = windowPos.x + 8;
            drawText(rt, { labelX, windowPos.y + widgets[WIDX_SPINNERS].top + 1 }, STR_BOUND_BOX_EDITOR_OFFSET, { colours[1] });
            drawText(
                rt, { labelX, windowPos.y + widgets[WIDX_SPINNERS + 3 * 3].top + 1 }, STR_BOUND_BOX_EDITOR_SIZE,
                { colours[1] });
            drawText(
                rt, { labelX, windowPos.y + widgets[WIDX_ORDER_AUTO].top + 2 }, STR_BOUND_BOX_EDITOR_TRAIN, { colours[1] });

            const auto* sprite = getSelected();
            if (sprite == nullptr)
            {
                drawLines(
                    WIDX_INFO, { "Click a sprite in the park to select it,", "or find problems in all track in the park." });
                drawLines(WIDX_RESULT, { getProblemText() });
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
            std::vector<std::string> lines;
            for (auto line : { getProblemText(), getTrainText() })
            {
                if (!line.empty())
                    lines.push_back(std::move(line));
            }
            lines.insert(lines.end(), _result.begin(), _result.end());
            drawLines(WIDX_RESULT, lines);
        }
    };

    WindowBase* BoundBoxEditorOpen()
    {
        auto* windowMgr = GetWindowManager();
        return windowMgr->FocusOrCreate<BoundBoxEditorWindow>(
            WindowClass::boundBoxEditor, kWindowSize, { WindowFlag::resizable });
    }
} // namespace OpenRCT2::Ui::Windows
