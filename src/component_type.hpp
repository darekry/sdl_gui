#pragma once

// ComponentType: interned widget type ID — the ONLY type key inside the lib.
// String names ("Button", ...) exist solely at the outer boundary:
// layout files (componentTypeFromString) and the C-API
// (componentTypeToString).
//
// The global render cache (TextureManager::m_renderCache) is keyed by an
// integer hash that includes this ID — so N identical widgets (e.g. 100 unit
// cards in an RTS game) share ONE cache entry / ONE texture.

#include "std.hpp"

enum class ComponentType : uint8_t {
    Unknown = 0,
    GUIElement,
    Panel,
    Button,
    Label,
    Checkbox,
    RadioButton,
    RadioGroup,
    Slider,
    RangeSlider,
    StringGrid,
    ListView,
    TextInput,
    TextArea,
    ComboBox,
    TabControl,
    AnimatedImage,
    Image,
    Canvas,
    ContextMenu,
    MenuBar,
    MenuPopup,
    Cursor,
    ArcContainer,
    ProgressBar,
    ScrollArea,
    WorldView,
    ShaderPanel,
    DialogBox,
    FileDialog,
    ColorDialog,
    FormDialog,
    CustomControl,
    MenuList,
    Canvas2D,
    ListDialog,
    Count
};

inline std::string_view componentTypeToString(ComponentType t) {
    switch (t) {
        case ComponentType::GUIElement:    return "GUIElement";
        case ComponentType::Panel:         return "Panel";
        case ComponentType::Button:        return "Button";
        case ComponentType::Label:         return "Label";
        case ComponentType::Checkbox:      return "Checkbox";
        case ComponentType::RadioButton:   return "RadioButton";
        case ComponentType::RadioGroup:    return "RadioGroup";
        case ComponentType::Slider:        return "Slider";
        case ComponentType::RangeSlider:   return "RangeSlider";
        case ComponentType::StringGrid:    return "StringGrid";
        case ComponentType::ListView:      return "ListView";
        case ComponentType::TextInput:     return "TextInput";
        case ComponentType::TextArea:      return "TextArea";
        case ComponentType::ComboBox:      return "ComboBox";
        case ComponentType::TabControl:    return "TabControl";
        case ComponentType::AnimatedImage: return "AnimatedImage";
        case ComponentType::Image:         return "Image";
        case ComponentType::Canvas:        return "Canvas";
        case ComponentType::ContextMenu:   return "ContextMenu";
        case ComponentType::MenuBar:       return "MenuBar";
        case ComponentType::MenuPopup:     return "MenuPopup";
        case ComponentType::Cursor:        return "Cursor";
        case ComponentType::ArcContainer:  return "ArcContainer";
        case ComponentType::ProgressBar:   return "ProgressBar";
        case ComponentType::ScrollArea:    return "ScrollArea";
        case ComponentType::WorldView:    return "WorldView";
        case ComponentType::ShaderPanel:   return "ShaderPanel";
        case ComponentType::DialogBox:     return "DialogBox";
        case ComponentType::FileDialog:    return "FileDialog";
        case ComponentType::ColorDialog:   return "ColorDialog";
        case ComponentType::FormDialog:    return "FormDialog";
        case ComponentType::CustomControl: return "CustomControl";
        case ComponentType::MenuList:      return "MenuList";
        case ComponentType::Canvas2D:      return "Canvas2D";
        case ComponentType::ListDialog:    return "ListDialog";
        default:                           return "GUIElement";
    }
}

inline ComponentType componentTypeFromString(std::string_view s) {
    if (s == "Panel")         return ComponentType::Panel;
    if (s == "Button")        return ComponentType::Button;
    if (s == "Label")         return ComponentType::Label;
    if (s == "Checkbox")      return ComponentType::Checkbox;
    if (s == "RadioButton")   return ComponentType::RadioButton;
    if (s == "RadioGroup")    return ComponentType::RadioGroup;
    if (s == "Slider")        return ComponentType::Slider;
    if (s == "RangeSlider")   return ComponentType::RangeSlider;
    if (s == "StringGrid")    return ComponentType::StringGrid;
    if (s == "ListView")      return ComponentType::ListView;
    if (s == "TextInput")     return ComponentType::TextInput;
    if (s == "TextArea")      return ComponentType::TextArea;
    if (s == "ComboBox")      return ComponentType::ComboBox;
    if (s == "TabControl")    return ComponentType::TabControl;
    if (s == "AnimatedImage") return ComponentType::AnimatedImage;
    if (s == "Image")         return ComponentType::Image;
    if (s == "Canvas")        return ComponentType::Canvas;
    if (s == "ContextMenu")   return ComponentType::ContextMenu;
    if (s == "MenuBar")       return ComponentType::MenuBar;
    if (s == "MenuPopup")     return ComponentType::MenuPopup;
    if (s == "Cursor")        return ComponentType::Cursor;
    if (s == "ArcContainer")  return ComponentType::ArcContainer;
    if (s == "ProgressBar")   return ComponentType::ProgressBar;
    if (s == "ScrollArea")    return ComponentType::ScrollArea;
    if (s == "WorldView")     return ComponentType::WorldView;
    if (s == "ShaderPanel")   return ComponentType::ShaderPanel;
    if (s == "DialogBox")     return ComponentType::DialogBox;
    if (s == "FileDialog")    return ComponentType::FileDialog;
    if (s == "ColorDialog")   return ComponentType::ColorDialog;
    if (s == "FormDialog")    return ComponentType::FormDialog;
    if (s == "CustomControl") return ComponentType::CustomControl;
    if (s == "MenuList")      return ComponentType::MenuList;
    if (s == "Canvas2D")      return ComponentType::Canvas2D;
    if (s == "ListDialog" || s == "ChoiceDialog") return ComponentType::ListDialog;
    if (s == "GUIElement")    return ComponentType::GUIElement;
    return ComponentType::Unknown;
}
