#pragma once

#include "std.hpp"
#include "style.hpp"
#include "component_type.hpp"

class Theme;

// ---------------------------------------------------------------------------
// Global interned style registry (plan docs/style_registry_plan.md).
//
// GUIElement used to carry two dense per-element style buffers
// (4x optional<Style> local overrides + 4x resolved Style = ~1120 B).
// Instead, every element holds one 4-byte StyleDeltaId and all styles live
// here, shared by every widget that resolves to the same value:
//
//   base(type, state)            theme style pre-merged with the default
//                                style, rebuilt once per theme epoch.
//   delta                        immutable interned set of local overrides
//                                (100 identical custom buttons -> 1 delta).
//   composed(type, state, delta) base merged under the delta, interned too
//                                (100 identical widgets -> 1 Style).
//
// Reference stability: deltas and composed entries live in std::deque, so
// push_back never invalidates a previously returned const Style&. A
// reference stays valid until collectGarbage() frees its entry or the
// theme epoch changes (composed entries are then dropped). Never store
// one across frames.
// ---------------------------------------------------------------------------

using StyleDeltaId = uint32_t;
inline constexpr StyleDeltaId kNoStyleDelta = 0;

// Immutable snapshot of one element's local style overrides.
// `mask` bit i = state's local Style in states[i] is present; unset slots
// are never read (equality/hash ignore them).
struct LocalStyleSet {
    uint8_t mask = 0;
    Style states[4];

    [[nodiscard]] bool has(size_t idx) const { return (mask & (1u << idx)) != 0; }
    [[nodiscard]] bool empty() const { return mask == 0; }
    bool operator==(const LocalStyleSet& other) const {
        if (mask != other.mask) return false;
        for (size_t i = 0; i < 4; ++i) {
            if (has(i) && states[i] != other.states[i]) return false;
        }
        return true;
    }
    bool operator!=(const LocalStyleSet& other) const { return !(*this == other); }
};

class StyleRegistry {
public:
    explicit StyleRegistry(Theme& theme);

    StyleRegistry(const StyleRegistry&) = delete;
    StyleRegistry& operator=(const StyleRegistry&) = delete;

    // Theme base style for (type, state), already merged with the theme's
    // default style. Rebuilt lazily when the theme epoch changes.
    const Style& base(ComponentType type, ElementState state);

    // Composed (local delta merged over base) style for
    // (type, state, delta). delta == kNoStyleDelta returns base().
    const Style& composed(ComponentType type, ElementState state, StyleDeltaId delta);

    // Cached hash of the composed style (computed once when the entry is
    // created) — feeds GUIElement::buildRenderCacheKey(). Same fields and
    // mixing as the pre-registry key builder, so equal styles hash equal
    // and different styles (almost always) hash differently.
    uint64_t composedHash(ComponentType type, ElementState state, StyleDeltaId delta);

    // Hash of an arbitrary Style over exactly the fields Style::operator==
    // compares (texture by pointer identity, fontName by content).
    static uint64_t styleHash(const Style& style);

    // Interns a delta snapshot: an equal live delta is returned with refs++
    // (an empty set returns kNoStyleDelta). New deltas start with refs == 1.
    StyleDeltaId internDelta(const LocalStyleSet& set);
    void retainDelta(StyleDeltaId id);
    // refs--; at 0 the delta is queued for deferred release (collectGarbage).
    // Deferred because composed() references may be in use right now.
    void releaseDelta(StyleDeltaId id);
    // Copy of the delta snapshot (empty set for kNoStyleDelta / dead ids) —
    // the COW basis for GUIElement::editLocalStyle.
    [[nodiscard]] LocalStyleSet copyDelta(StyleDeltaId id) const;

    // Frees queued deltas with refs == 0 (their composed entries and index
    // buckets go with them) and recycles their ids. Call between frames,
    // from GUIManager::cleanup().
    void collectGarbage();

    struct Stats {
        size_t deltas = 0;       // live interned deltas
        size_t composed = 0;     // live composed entries
        size_t bytesApprox = 0;  // rough heap footprint of entries + base
    };
    [[nodiscard]] Stats stats() const;

private:
    static constexpr size_t kNumTypes = static_cast<size_t>(ComponentType::Count);
    static constexpr size_t stateIdx(ElementState s) { return static_cast<size_t>(s); }
    static constexpr size_t typeIdx(ComponentType t) { return static_cast<size_t>(t); }

    struct DeltaEntry {
        LocalStyleSet set;
        uint32_t refs = 0;
        uint64_t hash = 0;
        bool alive = false;
    };
    struct ComposedEntry {
        Style style;
        uint64_t hash = 0;
        bool alive = false;
    };
    struct ComposedKey {
        uint32_t typeState = 0;  // typeIdx << 2 | stateIdx
        StyleDeltaId delta = 0;
        bool operator==(const ComposedKey& other) const {
            return typeState == other.typeState && delta == other.delta;
        }
    };
    struct ComposedKeyHash {
        size_t operator()(const ComposedKey& k) const noexcept {
            uint64_t h = static_cast<uint64_t>(k.typeState) * 1099511628211ULL ^ k.delta;
            h ^= h >> 33;
            return static_cast<size_t>(h);
        }
    };

    static uint64_t deltaHash(const LocalStyleSet& set);

    // Rebuilds m_base/m_baseHash and drops all composed entries when the
    // theme epoch moved since the last sync. Deltas survive a theme change.
    void syncTheme();

    [[nodiscard]] bool deltaValid(StyleDeltaId id) const {
        return id != kNoStyleDelta && static_cast<size_t>(id - 1) < m_deltas.size() &&
               m_deltas[id - 1].alive;
    }
    // Index into m_composed for key, or creates the entry. Caller synced.
    uint32_t internComposed(ComponentType type, ElementState state, StyleDeltaId delta,
                            const Style& baseStyle);

    Theme& m_theme;
    uint64_t m_seenThemeEpoch = 0;

    std::array<std::array<Style, 4>, kNumTypes> m_base{};
    std::array<std::array<uint64_t, 4>, kNumTypes> m_baseHash{};

    std::deque<DeltaEntry> m_deltas;  // id = index + 1, refs stable
    std::unordered_map<uint64_t, std::vector<StyleDeltaId>> m_deltaIndex;
    std::vector<StyleDeltaId> m_freeDeltas;
    size_t m_aliveDeltas = 0;

    std::deque<ComposedEntry> m_composed;  // internal index, refs stable
    std::vector<uint32_t> m_freeComposed;
    std::unordered_map<ComposedKey, uint32_t, ComposedKeyHash> m_composedIndex;
    std::unordered_map<StyleDeltaId, std::vector<ComposedKey>> m_composedByDelta;
    size_t m_aliveComposed = 0;

    std::vector<StyleDeltaId> m_pendingRelease;
};
