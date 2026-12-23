#pragma once

#include <SDL3/SDL.h>

#include "std.hpp"

// Row/cell metadata types shared by StringGrid, ListView, ListDialog and
// WidgetFactory/LayoutParser (kept in a light header so widget_factory.hpp
// does not need the full StringGrid declaration).
struct CellMetadata {
    std::optional<SDL_Color> backgroundColor = std::nullopt;
    std::optional<SDL_Color> textColor = std::nullopt;
    std::optional<std::string> icon = std::nullopt;
};

struct RowMetadata {
    std::string id{};
    bool enabled = true;
    bool selected = false;
    bool current = false;
    std::optional<SDL_Color> backgroundColor = std::nullopt;
    std::optional<SDL_Color> textColor = std::nullopt;
    std::optional<std::string> icon = std::nullopt;
};

struct GridRow {
    std::vector<std::string> cells;
    RowMetadata metadata;
};
