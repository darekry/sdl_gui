#include "theme.hpp"
#include "theme_presets.hpp"

#include <atomic>

uint64_t Theme::nextEpoch() {
    static std::atomic<uint64_t> counter{1};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

Theme::Theme()
    : m_epoch(nextEpoch()) {
}

Theme::Theme(const Theme& other)
    : m_styles(other.m_styles)
    , m_defaultStyle(other.m_defaultStyle)
    , m_epoch(nextEpoch()) {
}

Theme::Theme(Theme&& other) noexcept
    : m_styles(std::move(other.m_styles))
    , m_defaultStyle(std::move(other.m_defaultStyle))
    , m_epoch(nextEpoch()) {
}

Theme& Theme::operator=(const Theme& other) {
    if (this != &other) {
        m_styles = other.m_styles;
        m_defaultStyle = other.m_defaultStyle;
        m_epoch = nextEpoch();
    }
    return *this;
}

Theme& Theme::operator=(Theme&& other) noexcept {
    if (this != &other) {
        m_styles = std::move(other.m_styles);
        m_defaultStyle = std::move(other.m_defaultStyle);
        m_epoch = nextEpoch();
    }
    return *this;
}

void Theme::setStyle(ComponentType type, ElementState state, Style style) {
    m_styles[typeIdx(type)][stateIdx(state)] = std::move(style);
    m_epoch = nextEpoch();
}

Style Theme::getStyle(ComponentType type, ElementState state) const {
    const auto& styles = m_styles[typeIdx(type)];
    size_t idx = stateIdx(state);
    if (styles[idx].has_value()) {
        Style result = *styles[idx];
        result.mergeWith(m_defaultStyle);
        return result;
    }
    size_t normalIdx = stateIdx(ElementState::Normal);
    if (styles[normalIdx].has_value()) {
        Style result = *styles[normalIdx];
        result.mergeWith(m_defaultStyle);
        return result;
    }
    return m_defaultStyle;
}

void Theme::setStyle(ComponentType type, Style style) {
    setStyle(type, ElementState::Normal, std::move(style));
}

Style Theme::getStyle(ComponentType type) const {
    return getStyle(type, ElementState::Normal);
}

// === Default style ===

void Theme::setDefaultStyle(Style style) {
    m_defaultStyle = std::move(style);
    m_epoch = nextEpoch();
}

const Style& Theme::getDefaultStyle() const {
    return m_defaultStyle;
}

// === Factory ===

Theme Theme::createDefaultTheme() {
    return ThemePresets::createWindows95Theme();
}

Theme Theme::createWindows95Theme() {
    return ThemePresets::createWindows95Theme();
}
