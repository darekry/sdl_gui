#include "widget_factory.hpp"

#include "animated_image.hpp"
#include "arc_container.hpp"
#include "button.hpp"
#include "canvas.hpp"
#include "canvas2d.hpp"
#include "checkbox.hpp"
#include "combobox.hpp"
#include "composite/list_dialog.hpp"
#include "constants.hpp"
#include "gui_manager.hpp"
#include "image.hpp"
#include "label.hpp"
#include "list_view.hpp"
#include "menu_bar.hpp"
#include "panel.hpp"
#include "progress_bar.hpp"
#include "radio_button.hpp"
#include "radio_group.hpp"
#include "range_slider.hpp"
#include "scroll_area.hpp"
#include "world_view.hpp"
#include "slider.hpp"
#include "string_grid.hpp"
#include "tab_control.hpp"
#include "text_area.hpp"
#include "text_input.hpp"

#include "std.hpp"

namespace {

std::pair<int, int> fallbackSize(ComponentType t) {
    switch (t) {
        case ComponentType::Button:        return {120, 40};
        case ComponentType::Label:         return {100, 25};
        case ComponentType::Checkbox:      return {150, 25};
        case ComponentType::RadioButton:   return {150, 25};
        case ComponentType::RadioGroup:    return {150, 100};
        case ComponentType::Slider:        return {150, 20};
        case ComponentType::RangeSlider:   return {150, 20};
        case ComponentType::TextInput:     return {150, 30};
        case ComponentType::TextArea:      return {200, 150};
        case ComponentType::TabControl:    return {300, 200};
        case ComponentType::Panel:         return {300, 200};
        case ComponentType::AnimatedImage: return {100, 100};
        case ComponentType::Image:         return {100, 100};
        case ComponentType::ComboBox:      return {150, 30};
        case ComponentType::Canvas:        return {200, 200};
        case ComponentType::Canvas2D:      return {320, 240};
        case ComponentType::StringGrid:    return {400, 300};
        case ComponentType::ListView:      return {200, 200};
        case ComponentType::ProgressBar:   return {200, 30};
        case ComponentType::ScrollArea:    return {300, 200};
        case ComponentType::WorldView:    return {300, 200};
        case ComponentType::ArcContainer:  return {200, 200};
        case ComponentType::MenuBar:       return {800, 24};
        case ComponentType::ListDialog:    return {ListDialog::kDefaultWidth, ListDialog::kDefaultHeight};
        default:                           return {100, 50};
    }
}

bool constructible(ComponentType t) {
    switch (t) {
        case ComponentType::Panel:
        case ComponentType::Button:
        case ComponentType::Label:
        case ComponentType::Checkbox:
        case ComponentType::RadioButton:
        case ComponentType::RadioGroup:
        case ComponentType::Slider:
        case ComponentType::RangeSlider:
        case ComponentType::StringGrid:
        case ComponentType::ListView:
        case ComponentType::TextInput:
        case ComponentType::TextArea:
        case ComponentType::ComboBox:
        case ComponentType::TabControl:
        case ComponentType::AnimatedImage:
        case ComponentType::Image:
        case ComponentType::Canvas:
        case ComponentType::Canvas2D:
        case ComponentType::ProgressBar:
        case ComponentType::ScrollArea:
        case ComponentType::WorldView:
        case ComponentType::ArcContainer:
        case ComponentType::MenuBar:
        case ComponentType::ListDialog:
            return true;
        default:
            return false;
    }
}

Orientation toOrientation(bool vertical) {
    return vertical ? Orientation::Vertical : Orientation::Horizontal;
}

}  // namespace

std::pair<int, int> WidgetFactory::defaultSize(std::string_view type) {
    return fallbackSize(componentTypeFromString(type));
}

bool WidgetFactory::isKnownType(std::string_view type) {
    return constructible(componentTypeFromString(type));
}

std::vector<std::string_view> WidgetFactory::knownTypes() {
    return {"Panel", "Button",     "Label",      "Checkbox",    "RadioButton",
            "RadioGroup", "Slider", "RangeSlider", "StringGrid", "ListView",
            "TextInput",  "TextArea", "ComboBox",  "TabControl", "AnimatedImage",
            "Image",      "Canvas",   "Canvas2D",  "ProgressBar", "ScrollArea", "WorldView",
            "ArcContainer", "MenuBar", "ListDialog"};
}

std::unique_ptr<GUIElement> WidgetFactory::createBare(GUIManager& manager,
                                                      std::string_view type,
                                                      int x, int y, int w, int h) {
    return createBare(manager, componentTypeFromString(type), x, y, w, h);
}

std::unique_ptr<GUIElement> WidgetFactory::createBare(GUIManager& manager,
                                                      ComponentType type,
                                                      int x, int y, int w, int h) {
    WidgetProps props;
    props.x = x;
    props.y = y;
    props.w = w;
    props.h = h;
    return create(manager, type, props);
}

std::unique_ptr<GUIElement> WidgetFactory::create(GUIManager& manager,
                                                  std::string_view type,
                                                  const WidgetProps& props) {
    return create(manager, componentTypeFromString(type), props);
}

std::unique_ptr<GUIElement> WidgetFactory::create(GUIManager& manager,
                                                  ComponentType type,
                                                  const WidgetProps& p) {
    const int x = p.x, y = p.y;
    switch (type) {
        case ComponentType::Panel: {
            auto panel = std::make_unique<Panel>(manager, x, y, p.w, p.h);
            panel->setDraggable(p.draggable);
            return panel;
        }
        case ComponentType::Button: {
            return std::make_unique<Button>(manager, x, y, p.w, p.h, p.text);
        }
        case ComponentType::Label: {
            auto label = std::make_unique<Label>(manager, x, y, p.text, p.fontSize);
            if (p.wrapWidth != 0) label->setWrapWidth(p.wrapWidth);
            if (!p.autoHeight) label->setAutoHeight(false);
            return label;
        }
        case ComponentType::Checkbox: {
            auto c = std::make_unique<Checkbox>(manager, x, y, p.w, p.h);
            c->setChecked(p.checked);
            return c;
        }
        case ComponentType::RadioButton: {
            auto rb = std::make_unique<RadioButton>(manager, x, y, p.w, p.h);
            rb->setSelected(p.selected);
            return rb;
        }
        case ComponentType::RadioGroup: {
            auto rg = std::make_unique<RadioGroup>(manager, x, y, p.w, p.h);
            if (p.hasOptionSpacing) rg->setOptionSpacing(p.optionSpacing);
            if (p.hasOptionMargins) rg->setOptionMargins(p.buttonX, p.labelX, p.startY);
            if (p.hasOptionSizes) rg->setOptionSizes(p.buttonSize, p.labelFontSize);
            for (const auto& opt : p.options) {
                if (!opt.text.empty()) rg->addOption(opt.text, opt.selected);
            }
            return rg;
        }
        case ComponentType::Slider: {
            auto s = std::make_unique<Slider>(manager, x, y,
                                              p.w > 0 ? p.w : 100, p.h > 0 ? p.h : 20,
                                              p.minVal, p.maxVal, p.value,
                                              toOrientation(p.vertical));
            s->setWheelStep(p.wheelStep);
            return s;
        }
        case ComponentType::RangeSlider: {
            auto rs = std::make_unique<RangeSlider>(manager, x, y,
                                                    p.w > 0 ? p.w : 100, p.h > 0 ? p.h : 20,
                                                    p.minVal, p.maxVal, p.lowerVal, p.upperVal,
                                                    toOrientation(p.vertical));
            rs->setWheelStep(p.wheelStep);
            return rs;
        }
        case ComponentType::StringGrid: {
            auto g = std::make_unique<StringGrid>(manager, x, y,
                                                  p.w > 0 ? p.w : 400, p.h > 0 ? p.h : 300,
                                                  p.hasGridRows ? 0 : p.rowCount,
                                                  p.hasGridRows ? 0 : p.colCount);
            g->setShowRowHeaders(p.showRowHeaders);
            g->setShowColumnHeaders(p.showColumnHeaders);
            g->setEditable(p.editable);
            if (p.rowHeight >= 0) g->setRowHeight(p.rowHeight);
            if (p.headerHeight >= 0) g->setHeaderHeight(p.headerHeight);
            if (p.rowHeaderWidth >= 0) g->setRowHeaderWidth(p.rowHeaderWidth);
            if (p.hasHScroll) g->setHorizontalScrollEnabled(p.hScrollEnabled);
            if (p.hasVScroll) g->setVerticalScrollEnabled(p.vScrollEnabled);
            if (p.hasGridRows) {
                std::vector<GridRow> rows;
                rows.reserve(p.gridRows.size());
                for (const auto& spec : p.gridRows) {
                    GridRow row;
                    row.cells = spec.cells;
                    row.metadata.id = spec.id;
                    row.metadata.enabled = spec.enabled;
                    row.metadata.selected = spec.selected;
                    row.metadata.current = spec.current;
                    row.metadata.backgroundColor = spec.backgroundColor;
                    row.metadata.textColor = spec.textColor;
                    row.metadata.icon = spec.icon;
                    rows.push_back(std::move(row));
                }
                g->setRows(std::move(rows));
                size_t selectedRow = SIZE_MAX;
                for (size_t i = 0; i < p.gridRows.size(); ++i) {
                    if (p.gridRows[i].current && p.gridRows[i].enabled) { selectedRow = i; break; }
                }
                if (selectedRow == SIZE_MAX) {
                    for (size_t i = 0; i < p.gridRows.size(); ++i) {
                        if (p.gridRows[i].selected && p.gridRows[i].enabled) { selectedRow = i; break; }
                    }
                }
                if (selectedRow != SIZE_MAX && selectedRow < g->getRowCount()) {
                    g->setRowSelected(selectedRow, true);
                }
            }
            return g;
        }
        case ComponentType::ListView: {
            auto lv = std::make_unique<ListView>(manager, x, y,
                                                 p.w > 0 ? p.w : 200, p.h > 0 ? p.h : 200);
            if (p.rowHeight >= 0) lv->setRowHeight(p.rowHeight);
            if (!p.listItems.empty()) {
                std::vector<ListView::Item> items;
                items.reserve(p.listItems.size());
                for (const auto& spec : p.listItems) {
                    ListView::Item item;
                    item.text = spec.text;
                    item.metadata.id = spec.id;
                    item.metadata.enabled = spec.enabled;
                    item.metadata.selected = spec.selected;
                    item.metadata.current = spec.current;
                    item.metadata.backgroundColor = spec.backgroundColor;
                    item.metadata.textColor = spec.textColor;
                    item.metadata.icon = spec.icon;
                    items.push_back(std::move(item));
                }
                lv->setItems(std::move(items));
            } else {
                for (const auto& item : p.items) {
                    if (!item.empty()) lv->addItem(item);
                }
            }
            if (p.hasSelectedIndex) {
                if (p.selectedIndex >= 0) {
                    lv->setSelectedRow(static_cast<size_t>(p.selectedIndex));
                }
            } else {
                size_t selectedRow = SIZE_MAX;
                for (size_t i = 0; i < p.listItems.size(); ++i) {
                    if (p.listItems[i].current && p.listItems[i].enabled) { selectedRow = i; break; }
                }
                if (selectedRow == SIZE_MAX) {
                    for (size_t i = 0; i < p.listItems.size(); ++i) {
                        if (p.listItems[i].selected && p.listItems[i].enabled) { selectedRow = i; break; }
                    }
                }
                if (selectedRow != SIZE_MAX && selectedRow < lv->getItemCount()) {
                    lv->setSelectedRow(selectedRow);
                }
            }
            return lv;
        }
        case ComponentType::TextInput: {
            auto ti = std::make_unique<TextInput>(manager, x, y,
                                                  p.w > 0 ? p.w : 100, p.h > 0 ? p.h : 30);
            if (!p.text.empty()) ti->setText(std::string_view(p.text));
            ti->setLocked(p.locked);
            return ti;
        }
        case ComponentType::TextArea: {
            const std::string& fontPath =
                p.fontPath.empty() ? constants::kDefaultFontPath : p.fontPath;
            const int fontSize = p.fontSize >= 0 ? p.fontSize : 16;
            const int width = p.w > 0 ? p.w : 200;
            const int height = p.h > 0 ? p.h : 150;
            std::unique_ptr<TextArea> ta;
            if (p.useThemeFont) {
                ta = std::make_unique<TextArea>(manager, x, y, width, height);
            } else {
                ta = std::make_unique<TextArea>(manager, x, y, width, height,
                                                fontPath, fontSize);
            }
            if (!p.text.empty()) ta->setText(std::string_view(p.text));
            ta->setWordWrap(p.wordWrap);
            ta->setLocked(p.locked);
            if (!p.scrollbarVisible) ta->setScrollbarVisible(false);
            return ta;
        }
        case ComponentType::ComboBox: {
            auto cb = std::make_unique<ComboBox>(manager, x, y,
                                                 p.w > 0 ? p.w : 150, p.h > 0 ? p.h : 30);
            for (const auto& item : p.items) cb->addItem(item);
            if (p.hasSelectedIndex) cb->setSelectedIndex(p.selectedIndex);
            return cb;
        }
        case ComponentType::TabControl: {
            auto tc = std::make_unique<TabControl>(manager, x, y,
                                                   p.w > 0 ? p.w : 200, p.h > 0 ? p.h : 200,
                                                   p.tabHeight);
            for (const auto& tab : p.tabs) {
                tc->addTab(tab.title, tab.width, tab.height);
            }
            return tc;
        }
        case ComponentType::AnimatedImage: {
            auto ai = std::make_unique<AnimatedImage>(manager, x, y,
                                                      p.w > 0 ? p.w : 100, p.h > 0 ? p.h : 100);
            if (!p.path.empty()) {
                ai->setSpriteSheet(p.path, p.frames, p.rows, p.frameW, p.frameH);
            }
            if (p.frameDuration >= 0.0f) {
                ai->setFrameDuration(p.frameDuration);
            } else {
                ai->setFPS(p.fps);
            }
            ai->setLoop(p.loop);
            ai->setUseCache(p.useCache);
            ai->setPreserveAspect(p.preserveAspect);
            if (p.scaleMode == "Center") {
                ai->setScaleMode(AnimatedImage::ScaleMode::Center);
            } else if (p.scaleMode == "None") {
                ai->setScaleMode(AnimatedImage::ScaleMode::None);
            } else {
                ai->setScaleMode(AnimatedImage::ScaleMode::Fit);
            }
            if (p.autoplay) ai->play();
            return ai;
        }
        case ComponentType::Image: {
            auto img = std::make_unique<Image>(manager, x, y,
                                               p.w > 0 ? p.w : 100, p.h > 0 ? p.h : 100);
            if (!p.path.empty()) {
                img->setImage(p.path);
            }
            if (p.scaleMode == "Stretch") {
                img->setScaleMode(Image::ScaleMode::Stretch);
            } else if (p.scaleMode == "Center") {
                img->setScaleMode(Image::ScaleMode::Center);
            } else if (p.scaleMode == "None") {
                img->setScaleMode(Image::ScaleMode::None);
            } else {
                img->setScaleMode(Image::ScaleMode::Fit);
            }
            img->setNearestScaling(p.nearestScaling);
            return img;
        }
        case ComponentType::Canvas: {
            return std::make_unique<Canvas>(manager, x, y,
                                            p.w > 0 ? p.w : 100, p.h > 0 ? p.h : 100);
        }
        case ComponentType::Canvas2D: {
            return std::make_unique<Canvas2D>(manager, x, y,
                                              p.w > 0 ? p.w : 320, p.h > 0 ? p.h : 240);
        }
        case ComponentType::ProgressBar: {
            auto pb = std::make_unique<ProgressBar>(manager, x, y,
                                                    p.w > 0 ? p.w : 200, p.h > 0 ? p.h : 30);
            pb->setRange(p.minF, p.maxF);
            pb->setValue(p.valueF);
            pb->setOrientation(toOrientation(p.vertical));
            pb->setShowText(p.showText);
            if (p.hasTextFormat) pb->setTextFormat(p.textFormat);
            return pb;
        }
        case ComponentType::ScrollArea: {
            auto sa = std::make_unique<ScrollArea>(manager, x, y,
                                                   p.w > 0 ? p.w : 300, p.h > 0 ? p.h : 200);
            if (p.contentWidth >= 0 || p.contentHeight >= 0) {
                sa->setContentSize(p.contentWidth >= 0 ? p.contentWidth : sa->getWidth(),
                                   p.contentHeight >= 0 ? p.contentHeight : sa->getHeight());
            }
            if (p.hasVScroll) sa->setVerticalScroll(p.vScrollEnabled);
            if (p.hasHScroll) sa->setHorizontalScroll(p.hScrollEnabled);
            return sa;
        }
        case ComponentType::ArcContainer: {
            return std::make_unique<ArcContainer>(manager, x, y, p.radius,
                                                  p.startAngle, p.endAngle);
        }
        case ComponentType::MenuBar: {
            return std::make_unique<MenuBar>(manager, x, y,
                                             p.w > 0 ? p.w : 800, p.h);
        }
        case ComponentType::ListDialog: {
            const int width = p.w > 0 ? p.w : ListDialog::kDefaultWidth;
            const int height = p.h > 0 ? p.h : ListDialog::kDefaultHeight;
            auto dialog = std::make_unique<ListDialog>(manager, x, y, width, height,
                                                       p.title, p.prompt);
            std::vector<ListDialogItem> items;
            if (!p.listItems.empty()) {
                items.reserve(p.listItems.size());
                for (const auto& spec : p.listItems) {
                    ListDialogItem item;
                    item.id = spec.id;
                    item.text = spec.text;
                    item.enabled = spec.enabled;
                    item.current = spec.current;
                    items.push_back(std::move(item));
                }
            } else if (!p.items.empty()) {
                items.reserve(p.items.size());
                for (const auto& text : p.items) {
                    if (text.empty()) continue;
                    ListDialogItem item;
                    item.text = text;
                    items.push_back(std::move(item));
                }
            }
            if (p.hasSelectedIndex && p.selectedIndex >= 0 &&
                static_cast<size_t>(p.selectedIndex) < items.size()) {
                const size_t target = static_cast<size_t>(p.selectedIndex);
                if (items[target].enabled) {
                    for (auto& item : items) item.current = false;
                    items[target].current = true;
                }
            }
            if (!items.empty()) dialog->setItems(std::move(items));
            return dialog;
        }
        case ComponentType::WorldView: {
            auto wv = std::make_unique<WorldView>(manager, x, y,
                                                  p.w > 0 ? p.w : 300, p.h > 0 ? p.h : 200);
            if (p.contentWidth >= 0 || p.contentHeight >= 0) {
                wv->setWorldSize(p.contentWidth >= 0 ? p.contentWidth : wv->getWidth(),
                                   p.contentHeight >= 0 ? p.contentHeight : wv->getHeight());
            }
            return wv;
        }
        default:
            return nullptr;
    }
}
