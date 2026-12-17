#include "style_registry.hpp"
#include "theme.hpp"

#include <cassert>

namespace {

void mixInto(uint64_t& h, uint64_t v) {
    h ^= v;
    h *= 1099511628211ULL;
}

void mixColorInto(uint64_t& h, const std::optional<SDL_Color>& c) {
    mixInto(h, c.has_value() ? 1ULL : 0ULL);
    if (c) {
        const SDL_Color& v = *c;
        mixInto(h, (static_cast<uint64_t>(v.r) << 24) | (static_cast<uint64_t>(v.g) << 16) |
                       (static_cast<uint64_t>(v.b) << 8) | static_cast<uint64_t>(v.a));
    }
}

template<typename T>
void mixOptionalInt(uint64_t& h, const std::optional<T>& v) {
    mixInto(h, v.has_value() ? 1ULL : 0ULL);
    if (v) {
        mixInto(h, static_cast<uint64_t>(*v));
    }
}

}  // namespace

uint64_t StyleRegistry::styleHash(const Style& style) {
    // Field-for-field the mixing GUIElement::buildRenderCacheKey() used to
    // do inline (presence flags included), so equal styles hash equal and
    // the render-cache sharing behaviour is unchanged.
    uint64_t h = 1469598103934665603ULL;
    mixColorInto(h, style.backgroundColor);
    mixColorInto(h, style.textColor);
    mixInto(h, style.texture.has_value() ? 1ULL : 0ULL);
    if (style.texture) {
        mixInto(h, reinterpret_cast<uint64_t>(style.texture->get()));
    }
    mixColorInto(h, style.borderColor);
    mixOptionalInt(h, style.borderWidth);
    mixColorInto(h, style.borderColorOuterTopLeft);
    mixColorInto(h, style.borderColorOuterBottomRight);
    mixColorInto(h, style.borderColorInnerTopLeft);
    mixColorInto(h, style.borderColorInnerBottomRight);
    mixOptionalInt(h, style.borderRadius);
    mixOptionalInt(h, style.fontSize);
    mixInto(h, style.fontName.has_value() ? 1ULL : 0ULL);
    if (style.fontName) {
        mixInto(h, std::hash<std::string_view>{}(*style.fontName));
    }
    mixColorInto(h, style.thumbColor);
    mixColorInto(h, style.fillColor);
    return h;
}

uint64_t StyleRegistry::deltaHash(const LocalStyleSet& set) {
    uint64_t h = 1469598103934665603ULL;
    mixInto(h, set.mask);
    for (size_t i = 0; i < 4; ++i) {
        if (set.has(i)) {
            mixInto(h, styleHash(set.states[i]));
        }
    }
    return h;
}

StyleRegistry::StyleRegistry(Theme& theme)
    : m_theme(theme) {
}

void StyleRegistry::syncTheme() {
    const uint64_t epoch = m_theme.epoch();
    if (epoch == m_seenThemeEpoch) {
        return;
    }
    m_seenThemeEpoch = epoch;
    for (size_t t = 0; t < kNumTypes; ++t) {
        for (size_t s = 0; s < 4; ++s) {
            const auto type = static_cast<ComponentType>(t);
            const auto state = static_cast<ElementState>(s);
            m_base[t][s] = m_theme.getStyle(type, state);
            m_baseHash[t][s] = styleHash(m_base[t][s]);
        }
    }
    // Composed entries embed the old base: drop them all (deltas survive).
    // References handed out before this point dangle — the documented
    // contract is that they must not be held across a theme change.
    m_composed.clear();
    m_freeComposed.clear();
    m_composedIndex.clear();
    m_composedByDelta.clear();
    m_aliveComposed = 0;
}

const Style& StyleRegistry::base(ComponentType type, ElementState state) {
    syncTheme();
    return m_base[typeIdx(type)][stateIdx(state)];
}

uint32_t StyleRegistry::internComposed(ComponentType type, ElementState state,
                                       StyleDeltaId delta, const Style& baseStyle) {
    const ComposedKey key{static_cast<uint32_t>((typeIdx(type) << 2) | stateIdx(state)), delta};
    if (auto it = m_composedIndex.find(key); it != m_composedIndex.end()) {
        return it->second;
    }

    Style result;
    const LocalStyleSet* set = nullptr;
    if (deltaValid(delta)) {
        set = &m_deltas[delta - 1].set;
    }
    if (set != nullptr) {
        const size_t idx = stateIdx(state);
        const size_t normalIdx = stateIdx(ElementState::Normal);
        if (set->has(idx)) {
            result = set->states[idx];
            result.mergeWith(baseStyle);
        } else if (set->has(normalIdx)) {
            result = set->states[normalIdx];
            result.mergeWith(baseStyle);
        } else {
            result = baseStyle;
        }
    } else {
        result = baseStyle;
    }

    uint32_t idx;
    if (!m_freeComposed.empty()) {
        idx = m_freeComposed.back();
        m_freeComposed.pop_back();
        m_composed[idx].style = std::move(result);
        m_composed[idx].hash = styleHash(m_composed[idx].style);
        m_composed[idx].alive = true;
    } else {
        idx = static_cast<uint32_t>(m_composed.size());
        ComposedEntry entry;
        entry.style = std::move(result);
        entry.hash = styleHash(entry.style);
        entry.alive = true;
        m_composed.push_back(std::move(entry));
    }
    ++m_aliveComposed;
    m_composedIndex.emplace(key, idx);
    m_composedByDelta[delta].push_back(key);
    return idx;
}

const Style& StyleRegistry::composed(ComponentType type, ElementState state, StyleDeltaId delta) {
    syncTheme();
    const Style& baseStyle = m_base[typeIdx(type)][stateIdx(state)];
    if (delta == kNoStyleDelta || !deltaValid(delta)) {
        return baseStyle;
    }
    const uint32_t idx = internComposed(type, state, delta, baseStyle);
    return m_composed[idx].style;
}

uint64_t StyleRegistry::composedHash(ComponentType type, ElementState state, StyleDeltaId delta) {
    syncTheme();
    if (delta == kNoStyleDelta || !deltaValid(delta)) {
        return m_baseHash[typeIdx(type)][stateIdx(state)];
    }
    const Style& baseStyle = m_base[typeIdx(type)][stateIdx(state)];
    const uint32_t idx = internComposed(type, state, delta, baseStyle);
    return m_composed[idx].hash;
}

StyleDeltaId StyleRegistry::internDelta(const LocalStyleSet& set) {
    if (set.empty()) {
        return kNoStyleDelta;
    }
    const uint64_t h = deltaHash(set);
    if (auto bucketIt = m_deltaIndex.find(h); bucketIt != m_deltaIndex.end()) {
        for (const StyleDeltaId id : bucketIt->second) {
            DeltaEntry& entry = m_deltas[id - 1];
            if (entry.alive && entry.hash == h && entry.set == set) {
                ++entry.refs;  // also resurrects a pending-release delta
                return id;
            }
        }
    }

    StyleDeltaId id;
    if (!m_freeDeltas.empty()) {
        id = m_freeDeltas.back();
        m_freeDeltas.pop_back();
        DeltaEntry& entry = m_deltas[id - 1];
        entry.set = set;
        entry.refs = 1;
        entry.hash = h;
        entry.alive = true;
    } else {
        id = static_cast<StyleDeltaId>(m_deltas.size() + 1);
        DeltaEntry entry;
        entry.set = set;
        entry.refs = 1;
        entry.hash = h;
        entry.alive = true;
        m_deltas.push_back(std::move(entry));
    }
    ++m_aliveDeltas;
    m_deltaIndex[h].push_back(id);
    return id;
}

void StyleRegistry::retainDelta(StyleDeltaId id) {
    if (deltaValid(id)) {
        ++m_deltas[id - 1].refs;
    }
}

void StyleRegistry::releaseDelta(StyleDeltaId id) {
    if (!deltaValid(id)) {
        return;
    }
    DeltaEntry& entry = m_deltas[id - 1];
    assert(entry.refs > 0 && "StyleRegistry::releaseDelta: unbalanced release");
    if (entry.refs == 0) {
        return;  // already queued (or a past double-release bug): never underflow
    }
    if (--entry.refs == 0) {
        m_pendingRelease.push_back(id);
    }
}

LocalStyleSet StyleRegistry::copyDelta(StyleDeltaId id) const {
    if (!deltaValid(id)) {
        return LocalStyleSet{};
    }
    return m_deltas[id - 1].set;
}

void StyleRegistry::collectGarbage() {
    if (m_pendingRelease.empty()) {
        return;
    }
    std::vector<StyleDeltaId> pending;
    pending.swap(m_pendingRelease);
    for (const StyleDeltaId id : pending) {
        if (!deltaValid(id)) {
            continue;  // duplicate queue entry, already freed
        }
        DeltaEntry& entry = m_deltas[id - 1];
        if (entry.refs > 0) {
            continue;  // resurrected by internDelta since the release
        }
        // Drop every composed entry built from this delta.
        if (auto byIt = m_composedByDelta.find(id); byIt != m_composedByDelta.end()) {
            for (const ComposedKey& key : byIt->second) {
                if (auto it = m_composedIndex.find(key); it != m_composedIndex.end()) {
                    const uint32_t cidx = it->second;
                    m_composedIndex.erase(it);
                    ComposedEntry& ce = m_composed[cidx];
                    if (ce.alive) {
                        ce.style = Style{};
                        ce.hash = 0;
                        ce.alive = false;
                        --m_aliveComposed;
                        m_freeComposed.push_back(cidx);
                    }
                }
            }
            m_composedByDelta.erase(byIt);
        }
        // Unlink from the hash bucket, then recycle the id.
        if (auto bucketIt = m_deltaIndex.find(entry.hash); bucketIt != m_deltaIndex.end()) {
            auto& bucket = bucketIt->second;
            std::erase(bucket, id);
            if (bucket.empty()) {
                m_deltaIndex.erase(bucketIt);
            }
        }
        entry.set = LocalStyleSet{};
        entry.refs = 0;
        entry.hash = 0;
        entry.alive = false;
        --m_aliveDeltas;
        m_freeDeltas.push_back(id);
    }
}

StyleRegistry::Stats StyleRegistry::stats() const {
    Stats s;
    s.deltas = m_aliveDeltas;
    s.composed = m_aliveComposed;
    s.bytesApprox = m_aliveDeltas * sizeof(DeltaEntry) + m_aliveComposed * sizeof(ComposedEntry) +
                    sizeof(m_base) + sizeof(m_baseHash);
    return s;
}
