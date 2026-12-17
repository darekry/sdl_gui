#pragma once

#include "style.hpp"
#include "component_type.hpp"

#include "std.hpp"

// StyleResolver (refactor plan §3):
// - ComponentType enum is the ONLY type key. String names exist solely at
//   the outer boundary (layout files via componentTypeFromString,
//   C-API via componentTypeToString).
// - O(1) array indexed by ComponentType; every mutation bumps epoch().
//   StyleRegistry (style_registry.hpp) pre-merges the (local + theme +
//   default) Style per (type, state, delta) and rebuilds its base cache
//   whenever epoch() changes.
// - The global shared render cache (TextureManager::m_renderCache) is keyed
//   by an integer hash including the type ID: identical widgets share ONE
//   cache entry / ONE texture (e.g. 100 RTS unit cards -> 1 entry).
//
// epoch() values are globally unique and monotonic: every construction,
// copy/move and mutation takes a fresh value from one shared counter.
// Copying a theme therefore never aliases the source's epoch, so a
// registry watching epoch() reliably detects setTheme() AND direct
// mutation via getTheme().setStyle(...).
class Theme {
public:
    Theme();
    Theme(const Theme& other);
    Theme(Theme&& other) noexcept;
    Theme& operator=(const Theme& other);
    Theme& operator=(Theme&& other) noexcept;
    ~Theme() = default;

    void setStyle(ComponentType type, ElementState state, Style style);
    Style getStyle(ComponentType type, ElementState state) const;

    void setStyle(ComponentType type, Style style);
    Style getStyle(ComponentType type) const;

    void setDefaultStyle(Style style);
    const Style& getDefaultStyle() const;

    // Version counter for resolved-style caches. Bumped on every mutation.
    [[nodiscard]] uint64_t epoch() const { return m_epoch; }

    static Theme createDefaultTheme();
    static Theme createWindows95Theme();

private:
    // Next globally-unique epoch value (monotonic across all Theme objects,
    // constructions and mutations alike).
    static uint64_t nextEpoch();
    static constexpr size_t stateIdx(ElementState s) { return static_cast<size_t>(s); }
    static constexpr size_t typeIdx(ComponentType t) { return static_cast<size_t>(t); }
    static constexpr size_t kNumTypes = static_cast<size_t>(ComponentType::Count);
    std::array<std::array<std::optional<Style>, 4>, kNumTypes> m_styles{};
    Style m_defaultStyle;
    uint64_t m_epoch = 0;
};
