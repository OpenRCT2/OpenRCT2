/*****************************************************************************
 * Copyright (c) 2014-2027 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#ifdef ENABLE_SCRIPTING

    #include "../interface/Widget.h"
    #include "CustomListView.h"
    #include "CustomWindow.h"
    #include "ScViewport.hpp"
    #include "ScWindow.h"

    #include <memory>
    #include <openrct2/Context.h>
    #include <openrct2/Input.h>
    #include <openrct2/scripting/IconNames.hpp>
    #include <openrct2/scripting/ScriptEngine.h>
    #include <openrct2/ui/WindowManager.h>

namespace OpenRCT2::Scripting
{
    inline uint32_t ImageFromJSValue(JSContext* ctx, JSValue value)
    {
        uint32_t img{};
        if (JS_IsNumber(value))
        {
            JS_ToUint32(ctx, &img, value);
            if (GetTargetAPIVersion() <= kApiVersionG2Reorder)
            {
                img = NewIconIndex(img);
            }
        }
        else if (JS_IsString(value))
        {
            img = GetIconByName(JS::ToStdString(ctx, value));
        }
        return img;
    }

    struct WidgetData
    {
        WindowClass _class{};
        WindowNumber _number{};
        WidgetIndex _widgetIndex{};
    };

    class ScWidget;
    extern ScWidget gScWidget;

    class ScWidget : public ScBase
    {
    private:
        static JSValue window_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            return gScWindow.New(ctx, data->_class, data->_number);
        }

        static JSValue name_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr && IsCustomWindow(w))
            {
                return JS::NewString(ctx, GetWidgetName(w, data->_widgetIndex)).release();
            }
            return JS_NewString(ctx, "");
        }

        static JSValue name_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr && IsCustomWindow(w))
            {
                SetWidgetName(w, data->_widgetIndex, JS::ToStdString(ctx, value));
            }
            return JS_UNDEFINED;
        }

        static JSValue type_get(JSContext* ctx, JSValue thisVal)
        {
            using namespace JS;

            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                switch (widget->type)
                {
                    case WidgetType::frame:
                        return NewString(ctx, "frame").release();
                    case WidgetType::resize:
                        return NewString(ctx, "resize").release();
                    case WidgetType::imgBtn:
                    case WidgetType::trnBtn:
                    case WidgetType::flatBtn:
                    case WidgetType::hiddenButton:
                    case WidgetType::button:
                    case WidgetType::closeBox:
                        return NewString(ctx, "button").release();
                    case WidgetType::colourBtn:
                        return NewString(ctx, "colourpicker").release();
                    case WidgetType::tab:
                        return NewString(ctx, "tab").release();
                    case WidgetType::labelCentred:
                    case WidgetType::label:
                        return NewString(ctx, "label").release();
                    case WidgetType::tableHeader:
                        return NewString(ctx, "table_header").release();
                    case WidgetType::spinner:
                        return NewString(ctx, "spinner").release();
                    case WidgetType::dropdownMenu:
                        return NewString(ctx, "dropdown").release();
                    case WidgetType::viewport:
                        return NewString(ctx, "viewport").release();
                    case WidgetType::groupbox:
                        return NewString(ctx, "groupbox").release();
                    case WidgetType::caption:
                        return NewString(ctx, "caption").release();
                    case WidgetType::scroll:
                        return NewString(ctx, "listview").release();
                    case WidgetType::checkbox:
                        return NewString(ctx, "checkbox").release();
                    case WidgetType::textBox:
                        return NewString(ctx, "textbox").release();
                    case WidgetType::empty:
                        return NewString(ctx, "empty").release();
                    case WidgetType::placeholder:
                        return NewString(ctx, "placeholder").release();
                    case WidgetType::progressBar:
                        return NewString(ctx, "progress_bar").release();
                    case WidgetType::horizontalSeparator:
                        return NewString(ctx, "horizontal_separator").release();
                    case WidgetType::custom:
                        return NewString(ctx, "custom").release();
                }
            }
            return NewString(ctx, "unknown").release();
        }

        static JSValue x_get(JSContext* ctx, JSValue thisVal)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                return JS_NewInt32(ctx, widget->left);
            }
            return JS_NewInt32(ctx, 0);
        }
        static JSValue x_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                auto delta = valueInt - widget->left;

                Invalidate(thisVal);
                widget->left += delta;
                widget->right += delta;

                if (widget->type == WidgetType::dropdownMenu)
                {
                    auto buttonWidget = widget + 1;
                    buttonWidget->left += delta;
                    buttonWidget->right += delta;
                }
                else if (widget->type == WidgetType::spinner)
                {
                    auto upWidget = widget + 1;
                    upWidget->left += delta;
                    upWidget->right += delta;
                    auto downWidget = widget + 2;
                    downWidget->left += delta;
                    downWidget->right += delta;
                }

                Invalidate(thisVal, widget);
            }
            return JS_UNDEFINED;
        }

        static JSValue y_get(JSContext* ctx, JSValue thisVal)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                auto w = GetWindow(thisVal);
                return JS_NewInt32(ctx, widget->top - w->getTitleBarDiffNormal());
            }
            return JS_NewInt32(ctx, 0);
        }
        static JSValue y_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                auto w = GetWindow(thisVal);
                valueInt += w->getTitleBarDiffNormal();
                auto delta = valueInt - widget->top;

                Invalidate(thisVal);
                widget->top += delta;
                widget->bottom += delta;

                if (widget->type == WidgetType::dropdownMenu)
                {
                    auto buttonWidget = widget + 1;
                    buttonWidget->top += delta;
                    buttonWidget->bottom += delta;
                }
                else if (widget->type == WidgetType::spinner)
                {
                    auto upWidget = widget + 1;
                    upWidget->top += delta;
                    upWidget->bottom += delta;
                    auto downWidget = widget + 2;
                    downWidget->top += delta;
                    downWidget->bottom += delta;
                }

                Invalidate(thisVal, widget);
            }
            return JS_UNDEFINED;
        }

        static JSValue width_get(JSContext* ctx, JSValue thisVal)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                return JS_NewInt32(ctx, widget->width());
            }
            return JS_NewInt32(ctx, 0);
        }
        static JSValue width_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                auto delta = widget->left + valueInt - (widget->right + 1);

                Invalidate(thisVal);
                widget->right += delta;

                if (widget->type == WidgetType::dropdownMenu)
                {
                    auto buttonWidget = widget + 1;
                    buttonWidget->left += delta;
                    buttonWidget->right += delta;
                }
                else if (widget->type == WidgetType::spinner)
                {
                    auto upWidget = widget + 1;
                    upWidget->left += delta;
                    upWidget->right += delta;
                    auto downWidget = widget + 2;
                    downWidget->left += delta;
                    downWidget->right += delta;
                }

                Invalidate(thisVal, widget);
            }
            return JS_UNDEFINED;
        }

        static JSValue height_get(JSContext* ctx, JSValue thisVal)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                return JS_NewInt32(ctx, widget->height());
            }
            return JS_NewInt32(ctx, 0);
        }
        static JSValue height_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                auto delta = widget->top + valueInt - (widget->bottom + 1);

                Invalidate(thisVal);
                widget->bottom += delta;

                if (widget->type == WidgetType::dropdownMenu)
                {
                    auto buttonWidget = widget + 1;
                    buttonWidget->bottom += delta;
                }
                else if (widget->type == WidgetType::spinner)
                {
                    auto upWidget = widget + 1;
                    upWidget->bottom += delta;
                    auto downWidget = widget + 2;
                    downWidget->bottom += delta;
                }

                Invalidate(thisVal, widget);
            }
            return JS_UNDEFINED;
        }

        static JSValue tooltip_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr && IsCustomWindow(w))
            {
                return JS::NewString(ctx, GetWidgetTooltip(w, data->_widgetIndex)).release();
            }
            return JS_NewString(ctx, "");
        }
        static JSValue tooltip_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_STR(valueStr, ctx, value);

            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr && IsCustomWindow(w))
            {
                SetWidgetTooltip(w, data->_widgetIndex, valueStr);
            }
            return JS_UNDEFINED;
        }

        static JSValue isDisabled_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr)
            {
                return JS_NewBool(ctx, Ui::widgetIsDisabled(*w, data->_widgetIndex));
            }
            return JS_NewBool(ctx, false);
        }
        static JSValue isDisabled_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value);

            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr)
            {
                Ui::widgetSetDisabled(*w, data->_widgetIndex, valueBool);

                auto widget = GetWidget(w, data->_widgetIndex);
                if (widget != nullptr)
                {
                    if (widget->type == WidgetType::dropdownMenu)
                    {
                        Ui::widgetSetDisabled(*w, data->_widgetIndex + 1, valueBool);
                    }
                    else if (widget->type == WidgetType::spinner)
                    {
                        Ui::widgetSetDisabled(*w, data->_widgetIndex + 1, valueBool);
                        Ui::widgetSetDisabled(*w, data->_widgetIndex + 2, valueBool);
                    }
                }
                Invalidate(thisVal, widget);
            }
            return JS_UNDEFINED;
        }

        static JSValue isVisible_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr)
            {
                return JS_NewBool(ctx, Ui::widgetIsVisible(*w, data->_widgetIndex));
            }
            return JS_NewBool(ctx, false);
        }
        static JSValue isVisible_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value);

            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr)
            {
                Ui::widgetSetVisible(*w, data->_widgetIndex, valueBool);

                auto widget = GetWidget(w, data->_widgetIndex);
                if (widget != nullptr)
                {
                    if (widget->type == WidgetType::dropdownMenu)
                    {
                        Ui::widgetSetVisible(*w, data->_widgetIndex + 1, valueBool);
                    }
                    else if (widget->type == WidgetType::spinner)
                    {
                        Ui::widgetSetVisible(*w, data->_widgetIndex + 1, valueBool);
                        Ui::widgetSetVisible(*w, data->_widgetIndex + 2, valueBool);
                    }
                }
                Invalidate(thisVal, widget);
            }
            return JS_UNDEFINED;
        }

    protected:
        static JSValue text_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (IsCustomWindow(w))
            {
                auto widget = GetWidget(w, data->_widgetIndex);
                if (widget != nullptr && widget->flags.has(WidgetFlag::textIsString) && widget->string != nullptr)
                {
                    return JS::NewString(ctx, widget->string).release();
                }
            }
            return JS_NewString(ctx, "");
        }

        static JSValue text_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_STR(valueStr, ctx, value);

            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            if (w != nullptr && IsCustomWindow(w))
            {
                UpdateWidgetText(w, data->_widgetIndex, valueStr);
            }
            return JS_UNDEFINED;
        }

    public:
        JSValue New(JSContext* ctx, WindowBase* w, WidgetIndex widgetIndex);

        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("window", ScWidget::window_get, nullptr),
                JS_CGETSET_DEF("name", ScWidget::name_get, ScWidget::name_set),
                JS_CGETSET_DEF("type", ScWidget::type_get, nullptr),
                JS_CGETSET_DEF("x", ScWidget::x_get, ScWidget::x_set),
                JS_CGETSET_DEF("y", ScWidget::y_get, ScWidget::y_set),
                JS_CGETSET_DEF("width", ScWidget::width_get, ScWidget::width_set),
                JS_CGETSET_DEF("height", ScWidget::height_get, &ScWidget::height_set),
                JS_CGETSET_DEF("tooltip", ScWidget::tooltip_get, &ScWidget::tooltip_set),
                JS_CGETSET_DEF("isDisabled", ScWidget::isDisabled_get, &ScWidget::isDisabled_set),
                JS_CGETSET_DEF("isVisible", ScWidget::isVisible_get, &ScWidget::isVisible_set),
            };
            RegisterBase(ctx, "Widget", Finalise, kFuncs);
        }

    private:
        static void Finalise(JSRuntime* rt, JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            if (data)
                delete data;
        }

    protected:
        static WidgetData GetWidgetData(JSValue thisVal)
        {
            return *gScWidget.GetOpaque<WidgetData*>(thisVal);
        }

        static WindowBase* GetWindow(const WindowClass wClass, const WindowNumber number)
        {
            if (wClass == WindowClass::mainWindow)
                return WindowGetMain();

            auto* windowMgr = Ui::GetWindowManager();
            return windowMgr->FindByNumber(wClass, number);
        }

        static WindowBase* GetWindow(JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            return GetWindow(data->_class, data->_number);
        }

        static Widget* GetWidget(WindowBase* w, const WidgetIndex wIdx)
        {
            if (w != nullptr)
            {
                return &w->widgets[wIdx];
            }
            return nullptr;
        }
        static Widget* GetWidget(JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto w = GetWindow(data->_class, data->_number);
            return GetWidget(w, data->_widgetIndex);
        }

        static bool IsCustomWindow(WindowBase* w)
        {
            if (w != nullptr)
            {
                return w->classification == WindowClass::custom;
            }
            return false;
        }

        static void Invalidate(JSValue thisVal, const Widget* widget)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto* windowMgr = Ui::GetWindowManager();
            if (widget != nullptr)
            {
                if (widget->type == WidgetType::dropdownMenu)
                {
                    windowMgr->InvalidateWidgetByNumber(data->_class, data->_number, data->_widgetIndex + 1);
                }
                else if (widget->type == WidgetType::spinner)
                {
                    windowMgr->InvalidateWidgetByNumber(data->_class, data->_number, data->_widgetIndex + 1);
                    windowMgr->InvalidateWidgetByNumber(data->_class, data->_number, data->_widgetIndex + 2);
                }
            }
            windowMgr->InvalidateWidgetByNumber(data->_class, data->_number, data->_widgetIndex);
        }

        static void Invalidate(JSValue thisVal)
        {
            WidgetData* data = gScWidget.GetOpaque<WidgetData*>(thisVal);
            auto* windowMgr = Ui::GetWindowManager();
            windowMgr->InvalidateWidgetByNumber(data->_class, data->_number, data->_widgetIndex);
        }
    };

    class ScButtonWidget;
    extern ScButtonWidget gScButtonWidget;

    class ScButtonWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("border", ScButtonWidget::border_get, ScButtonWidget::border_set),
                JS_CGETSET_DEF("isPressed", ScButtonWidget::isPressed_get, ScButtonWidget::isPressed_set),
                JS_CGETSET_DEF("image", ScButtonWidget::image_get, ScButtonWidget::image_set),
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static bool isImageButton(WidgetType type)
        {
            return type == WidgetType::flatBtn || type == WidgetType::imgBtn || type == WidgetType::hiddenButton;
        }

        static JSValue border_get(JSContext* ctx, JSValue thisVal)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                return JS_NewBool(ctx, widget->type == WidgetType::imgBtn);
            }
            return JS_NewBool(ctx, false);
        }
        static JSValue border_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value);

            auto widget = GetWidget(thisVal);
            if (widget != nullptr && isImageButton(widget->type))
            {
                // hiddenButton rather than flatBtn, so that themes do not draw a border anyway.
                widget->type = valueBool ? WidgetType::imgBtn : WidgetType::hiddenButton;
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue isPressed_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);

            if (w != nullptr)
            {
                return JS_NewBool(ctx, Ui::widgetIsPressed(*w, data._widgetIndex));
            }
            return JS_NewBool(ctx, false);
        }
        static JSValue isPressed_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value);

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                Ui::widgetSetCheckboxValue(*w, data._widgetIndex, valueBool ? 1 : 0);
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue image_get(JSContext* ctx, JSValue thisVal)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr && isImageButton(widget->type))
            {
                if (GetTargetAPIVersion() <= kApiVersionG2Reorder)
                {
                    return JS_NewUint32(ctx, LegacyIconIndex(widget->image.GetIndex()));
                }
                return JS_NewUint32(ctx, widget->image.GetIndex());
            }
            return JS_NewUint32(ctx, 0);
        }

        static JSValue image_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            auto widget = GetWidget(thisVal);
            if (widget != nullptr && isImageButton(widget->type))
            {
                widget->image = ImageId(ImageFromJSValue(ctx, value));
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }
    };

    class ScCheckBoxWidget;
    extern ScCheckBoxWidget gScCheckBoxWidget;

    class ScCheckBoxWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("isChecked", ScCheckBoxWidget::isChecked_get, ScCheckBoxWidget::isChecked_set),
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue isChecked_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                return JS_NewBool(ctx, Ui::widgetIsPressed(*w, data._widgetIndex));
            }
            return JS_NewBool(ctx, false);
        }
        static JSValue isChecked_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value);

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                Ui::widgetSetCheckboxValue(*w, data._widgetIndex, valueBool ? 1 : 0);
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }
    };

    class ScColourPickerWidget;
    extern ScColourPickerWidget gScColourPickerWidget;

    class ScColourPickerWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("colour", ScColourPickerWidget::colour_get, ScColourPickerWidget::colour_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue colour_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                return JS_NewInt32(ctx, EnumValue(Ui::Windows::GetWidgetColour(w, data._widgetIndex)));
            }
            return JS_NewInt32(ctx, EnumValue(Drawing::Colour::black));
        }
        static JSValue colour_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                UpdateWidgetColour(w, data._widgetIndex, static_cast<Drawing::Colour>(valueInt));
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }
    };

    class ScDropdownWidget;
    extern ScDropdownWidget gScDropdownWidget;

    class ScDropdownWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("items", ScDropdownWidget::items_get, ScDropdownWidget::items_set),
                JS_CGETSET_DEF("selectedIndex", ScDropdownWidget::selectedIndex_get, ScDropdownWidget::selectedIndex_set),
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue selectedIndex_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                return JS_NewInt32(ctx, Ui::Windows::GetWidgetSelectedIndex(w, data._widgetIndex));
            }
            return JS_NewInt32(ctx, -1);
        }
        static JSValue selectedIndex_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                Ui::Windows::UpdateWidgetSelectedIndex(w, data._widgetIndex, valueInt);
            }
            return JS_UNDEFINED;
        }

        static JSValue items_get(JSContext* ctx, JSValue thisVal)
        {
            using namespace JS;

            ScopedValue arr = NewArray(ctx);
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                auto items = Ui::Windows::GetWidgetItems(w, data._widgetIndex);
                for (size_t i = 0; i < items.size(); i++)
                {
                    JS::SetPropertyInt64(ctx, arr.get(), i, JS::NewString(ctx, items[i]));
                }
            }
            return arr.release();
        }

        static JSValue items_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            if (!JS_IsArray(value))
            {
                return JS_ThrowTypeError(ctx, "Expected array");
            }

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                std::vector<std::string> items;
                JS::IterateArray(
                    ctx, value, [&items](JSContext* ctx2, JSValue val) { items.push_back(JS::ToStdString(ctx2, val)); });
                Ui::Windows::UpdateWidgetItems(w, data._widgetIndex, items);
            }
            return JS_UNDEFINED;
        }
    };

    class ScGroupBoxWidget;
    extern ScGroupBoxWidget gScGroupBoxWidget;

    class ScGroupBoxWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }
    };

    class ScLabelWidget;
    extern ScLabelWidget gScLabelWidget;

    class ScLabelWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
                JS_CGETSET_DEF("textAlign", ScLabelWidget::textAlign_get, ScLabelWidget::textAlign_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue textAlign_get(JSContext* ctx, JSValue thisVal)
        {
            auto* widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                if (widget->type == WidgetType::labelCentred)
                {
                    return JS_NewString(ctx, "centred");
                }
            }
            return JS_NewString(ctx, "left");
        }

        static JSValue textAlign_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_STR(valueStr, ctx, value);

            auto* widget = GetWidget(thisVal);
            if (widget != nullptr)
            {
                if (valueStr == "centred")
                    widget->type = WidgetType::labelCentred;
                else
                    widget->type = WidgetType::label;
            }
            return JS_UNDEFINED;
        }
    };

    class ScListViewWidget;
    extern ScListViewWidget gScListViewWidget;

    class ScListViewWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("canSelect", ScListViewWidget::canSelect_get, ScListViewWidget::canSelect_set),
                JS_CGETSET_DEF("isStriped", ScListViewWidget::isStriped_get, ScListViewWidget::isStriped_set),
                JS_CGETSET_DEF("scrollbars", ScListViewWidget::scrollbars_get, ScListViewWidget::scrollbars_set),
                JS_CGETSET_DEF(
                    "showColumnHeaders", ScListViewWidget::showColumnHeaders_get, ScListViewWidget::showColumnHeaders_set),
                JS_CGETSET_DEF("highlightedCell", ScListViewWidget::highlightedCell_get, nullptr),
                JS_CGETSET_DEF("selectedCell", ScListViewWidget::selectedCell_get, ScListViewWidget::selectedCell_set),
                JS_CGETSET_DEF("columns", ScListViewWidget::columns_get, ScListViewWidget::columns_set),
                JS_CGETSET_DEF("items", ScListViewWidget::items_get, ScListViewWidget::items_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue canSelect_get(JSContext* ctx, JSValue thisVal)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                return JS_NewBool(ctx, listView->CanSelect);
            }
            return JS_NewBool(ctx, false);
        }

        static JSValue canSelect_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value)

            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->CanSelect = valueBool;
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue isStriped_get(JSContext* ctx, JSValue thisVal)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                return JS_NewBool(ctx, listView->IsStriped);
            }
            return JS_NewBool(ctx, false);
        }

        static JSValue isStriped_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value)

            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->IsStriped = valueBool;
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue scrollbars_get(JSContext* ctx, JSValue thisVal)
        {
            auto scrollType = ScrollbarType::none;
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                scrollType = listView->GetScrollbars();
            }
            return ScrollbarTypeToJS(ctx, scrollType).release();
        }

        static JSValue scrollbars_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->SetScrollbars(ScrollbarTypeFromJS(ctx, value));
            }
            return JS_UNDEFINED;
        }

        static JSValue showColumnHeaders_get(JSContext* ctx, JSValue thisVal)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                return JS_NewBool(ctx, listView->ShowColumnHeaders);
            }
            return JS_NewBool(ctx, false);
        }

        static JSValue showColumnHeaders_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_BOOL(valueBool, ctx, value)

            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->ShowColumnHeaders = valueBool;
                WindowUpdateScrollWidgets(*GetWindow(thisVal));
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue highlightedCell_get(JSContext* ctx, JSValue thisVal)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr && listView->LastHighlightedCell.has_value())
            {
                return RowColumnToJS(ctx, listView->LastHighlightedCell.value()).release();
            }
            return JS_NULL;
        }

        static JSValue selectedCell_get(JSContext* ctx, JSValue thisVal)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr && listView->SelectedCell.has_value())
            {
                return RowColumnToJS(ctx, listView->SelectedCell.value()).release();
            }
            return JS_NULL;
        }

        static JSValue selectedCell_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->SelectedCell = RowColumnFromJS(ctx, value);
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue items_get(JSContext* ctx, JSValue thisVal)
        {
            using namespace JS;

            ScopedValue arr = NewArray(ctx);
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                auto items = listView->GetItems();
                for (size_t i = 0; i < items.size(); i++)
                {
                    ScopedValue cellArr = NewArray(ctx);
                    auto cells = items[i].Cells;
                    for (size_t j = 0; j < cells.size(); j++)
                    {
                        SetPropertyInt64(ctx, cellArr.get(), j, JS::NewString(ctx, cells[j]));
                    }
                    SetPropertyInt64(ctx, arr.get(), i, std::move(cellArr));
                }
            }
            return arr.release();
        }

        static JSValue items_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->SetItems(ListViewItemVecFromJS(ctx, value));
            }
            return JS_UNDEFINED;
        }

        static JSValue columns_get(JSContext* ctx, JSValue thisVal)
        {
            using namespace JS;

            ScopedValue result = NewArray(ctx);
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                size_t i = 0;
                for (const auto& column : listView->GetColumns())
                {
                    SetPropertyInt64(ctx, result.get(), i++, ListViewColumnToJS(ctx, column));
                }
            }
            return result.release();
        }

        static JSValue columns_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            auto listView = GetListView(thisVal);
            if (listView != nullptr)
            {
                listView->SetColumns(ListViewColumnVecFromJS(ctx, value));
            }
            return JS_UNDEFINED;
        }

        static CustomListView* GetListView(JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            WindowBase* w = GetWindow(data._class, data._number);
            if (w != nullptr)
            {
                return GetCustomListView(w, data._widgetIndex);
            }
            return nullptr;
        }
    };

    class ScSpinnerWidget;
    extern ScSpinnerWidget gScSpinnerWidget;

    class ScSpinnerWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }
    };

    class ScTextBoxWidget;
    extern ScTextBoxWidget gScTextBoxWidget;

    class ScTextBoxWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("maxLength", ScTextBoxWidget::maxLength_get, ScTextBoxWidget::maxLength_set),
                JS_CGETSET_DEF("caret", ScTextBoxWidget::caret_get, ScTextBoxWidget::caret_set),
                JS_CGETSET_DEF("text", ScWidget::text_get, ScWidget::text_set),
                JS_CGETSET_DEF("isFocused", ScTextBoxWidget::isFocused_get, nullptr),
                JS_CFUNC_DEF("focus", 0, ScTextBoxWidget::focus),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue maxLength_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (IsCustomWindow(w))
            {
                return JS_NewInt32(ctx, GetWidgetMaxLength(w, data._widgetIndex));
            }
            return JS_NewInt32(ctx, 0);
        }

        static JSValue maxLength_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT32(valueInt, ctx, value);

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (IsCustomWindow(w))
            {
                SetWidgetMaxLength(w, data._widgetIndex, valueInt);
            }
            return JS_UNDEFINED;
        }

        static JSValue caret_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (IsCustomWindow(w) && IsActive(w, data._widgetIndex))
            {
                auto* session = GetTextboxSession();
                return JS_NewInt64(ctx, session->SelectionStart);
            }
            return JS_NewInt64(ctx, 0);
        }

        static JSValue caret_set(JSContext* ctx, JSValue thisVal, JSValue value)
        {
            JS_UNPACK_INT64(valueInt, ctx, value);

            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (IsCustomWindow(w) && IsActive(w, data._widgetIndex))
            {
                SetTextboxCaret(valueInt);
                Invalidate(thisVal);
            }
            return JS_UNDEFINED;
        }

        static JSValue isFocused_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (IsCustomWindow(w))
            {
                return JS_NewBool(ctx, IsActive(w, data._widgetIndex));
            }
            return JS_NewBool(ctx, false);
        }

        static JSValue focus(JSContext* ctx, JSValue thisVal, int argc, JSValue* argv)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            auto wPtr = GetWidget(w, data._widgetIndex);
            if (IsCustomWindow(w) && wPtr)
            {
                Ui::Windows::WindowStartTextbox(
                    *w, data._widgetIndex, wPtr->string, Ui::Windows::GetWidgetMaxLength(w, data._widgetIndex));
            }
            return JS_UNDEFINED;
        }

        static bool IsActive(WindowBase* window, WidgetIndex widgetIndex)
        {
            const auto* currentTextBox = GetCurrentTextBox();
            return currentTextBox != nullptr
                && (currentTextBox->window.identifies(*window) && currentTextBox->widgetIndex == widgetIndex);
        }
    };

    class ScViewportWidget;
    extern ScViewportWidget gScViewportWidget;

    class ScViewportWidget : public ScWidget
    {
    public:
        void Register(JSContext* ctx)
        {
            static constexpr JSCFunctionListEntry kFuncs[] = {
                JS_CGETSET_DEF("viewport", ScViewportWidget::viewport_get, nullptr),
            };
            RegisterDerived(ctx, gScWidget, kFuncs);
        }

    private:
        static JSValue viewport_get(JSContext* ctx, JSValue thisVal)
        {
            WidgetData data = GetWidgetData(thisVal);
            auto w = GetWindow(data._class, data._number);
            if (IsCustomWindow(w))
            {
                auto widget = GetWidget(w, data._widgetIndex);
                if (widget != nullptr && widget->type == WidgetType::viewport)
                {
                    return gScViewport.New(ctx, w->classification, w->number);
                }
            }
            return JS_NULL;
        }
    };

    inline JSValue ScWidget::New(JSContext* ctx, WindowBase* w, WidgetIndex widgetIndex)
    {
        JSValue widgetProto = GetProto();
        switch (w->widgets[widgetIndex].type)
        {
            case WidgetType::button:
            case WidgetType::flatBtn:
            case WidgetType::imgBtn:
            case WidgetType::hiddenButton:
                widgetProto = gScButtonWidget.GetProto();
                break;
            case WidgetType::checkbox:
                widgetProto = gScCheckBoxWidget.GetProto();
                break;
            case WidgetType::colourBtn:
                widgetProto = gScColourPickerWidget.GetProto();
                break;
            case WidgetType::dropdownMenu:
                widgetProto = gScDropdownWidget.GetProto();
                break;
            case WidgetType::groupbox:
                widgetProto = gScGroupBoxWidget.GetProto();
                break;
            case WidgetType::label:
            case WidgetType::labelCentred:
                widgetProto = gScLabelWidget.GetProto();
                break;
            case WidgetType::scroll:
                widgetProto = gScListViewWidget.GetProto();
                break;
            case WidgetType::spinner:
                widgetProto = gScSpinnerWidget.GetProto();
                break;
            case WidgetType::textBox:
                widgetProto = gScTextBoxWidget.GetProto();
                break;
            case WidgetType::viewport:
                widgetProto = gScViewportWidget.GetProto();
                break;
            default:
                break;
        }
        return MakeWithOpaqueAndProto(ctx, new WidgetData{ w->classification, w->number, widgetIndex }, widgetProto);
    }

} // namespace OpenRCT2::Scripting

#endif
