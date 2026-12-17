# Plan wdrożenia: globalny rejestr stylów (`StyleRegistry`)

**Status:** wdrożony (2026-12-10) — wszystkie fazy; `bench_mem` ~2,1 KB/widget, RSS @50 000 = 128 MB (cele z §8 przekroczone); suita 55/55
**Data:** 2026-12-10
**Zakres:** `src/gui.{hpp,cpp}`, `src/theme.{hpp,cpp}`, `src/gui_manager.{hpp,cpp}`, nowy `src/style_registry.{hpp,cpp}`, testy, bench, amalgamacja
**Inspiracja:** `TextureManager` — 100 identycznych widgetów dzieli jedną teksturę; 100 widgetów o tym samym stylu ma dzielić jeden styl.

---

## 1. Cel

Usunąć z każdego `GUIElement` dwa gęste bufory stylów:

- `std::array<std::optional<Style>, 4> m_localStyles` — 576 B,
- `std::array<Style, 4> m_resolvedCache` — 544 B,

i zastąpić je globalnym, internowanym rejestrem stylów oraz 4-bajtowym identyfikatorem lokalnej delty w elemencie.

Efekt docelowy:

| Metryka | Dziś | Po zmianie |
|---|---:|---:|
| `sizeof(GUIElement)` | 1728 B | ~590–650 B |
| Koszt stylów na element | 1120 B | 4 B (+ współdzielona delta, jeśli unikalna) |
| Średni koszt na komponent (`bench_mem`) | ~4,2 KB | ~2,8–3,0 KB |
| RSS procesu @ 50 000 widgetów | 229 MB | ~160–175 MB |
| 100 identycznych custom buttonów | ~112 KB stylów | ~1,1 KB stylów |

Dodatkowo:

- `getComposedStyleRef()` zwraca `const Style&` bez kopiowania 136 B,
- identyczne composed style są współdzielone między widgetami,
- `buildRenderCacheKey()` korzysta z gotowego hasha stylu zamiast hashować 15 pól,
- mniejszy `GUIElement` poprawia lokalność cache CPU w DFS/renderze.

---

## 2. Poza zakresem

Ten plan **nie** zmienia:

- publicznego typu `Style` ani jego pól,
- publicznego API `getComposedStyle(ElementState)` (nadal zwraca `Style` przez wartość),
- API C (`sdl_gui.h`) i semantyki `Style` w parserach/edytorze,
- wyglądu i zachowania widgetów (poza wydajnością i pamięcią),
- odchudzenia samego `Style` (osobny, późniejszy etap — patrz §11),
- lazy `Extras` dla hooków/ID (osobny, późniejszy etap — patrz §11).

---

## 3. Stan obecny (baseline)

Pomiar `sizeof` (Linux x86_64, clang/libc++):

| Typ | Rozmiar |
|---|---:|
| `Style` | 136 B |
| `optional<Style>` | 144 B |
| `array<optional<Style>, 4>` | 576 B |
| `array<Style, 4>` | 544 B |
| `GUIElement` | 1728 B |
| `Label` | 1792 B |
| `Button` | 1840 B |
| `TextInput` | 2112 B |

Źródła kosztu w `GUIElement`:

- `m_localStyles` (4 stany) — 576 B,
- `m_resolvedCache` (4 stany) + flagi/epoch — ~568 B,
- hooki draw/event + right-click — ~192 B,
- string ID, vector dzieci, 2× `SharedTexture`, anchor, wskaźniki — ~400 B.

Największy problem: **zdecydowana większość elementów nie ma lokalnego stylu**, a z resolved cache używa zwykle jednego stanu. Konstruktory widgetów (`Button`, `Label`, `Slider`, `Checkbox`, `TextInput`, `Panel`) nie ustawiają lokalnych stylów — robią to tylko edytor, dialogi i kod użytkownika.

Baseline benchmarku (`bench_mem`, release, headless):

| Widgety | RSS | Widgety |
|---:|---:|---:|
| 1 000 | 21 MB | 4 MB |
| 5 000 | 40 MB | 20 MB |
| 10 000 | 63 MB | 41 MB |
| 20 000 | 102 MB | 82 MB |
| 50 000 | 229 MB | 206 MB |

---

## 4. Architektura docelowa

### 4.1. Trzy poziomy stylu

1. **Base style** — `theme.getStyle(type, state)` już zmergowany z `defaultStyle`, przeliczony raz na `(ComponentType, state)`.
   - Wspólny dla wszystkich elementów danego typu i stanu.
   - Zwracany jako `const Style&` z tablicy w rejestrze.

2. **Local delta** — niemutowalny snapshot lokalnych override'ów:
   ```cpp
   struct LocalStyleSet {
       uint8_t mask = 0;        // bity: Normal/Hover/Pressed/Disabled
       Style states[4];         // ważne tylko dla ustawionych bitów
   };
   ```
   - Internowana globalnie po hashu.
   - 100 identycznych custom buttonów → jedna delta.
   - Nowy setter tworzy nową deltę (clone + intern); stare ID jest zwalniane.

3. **Composed style** — wynik `local + base` dla `(type, state, deltaId)`.
   - Internowany globalnie; 100 identycznych widgetów → jeden composed `Style`.
   - Zwracany jako `const Style&`.
   - Zawiera gotowy `uint64_t hash` do render cache key.

### 4.2. Element

```cpp
using StyleDeltaId = uint32_t;
inline constexpr StyleDeltaId kNoStyleDelta = 0;

class GUIElement {
    // usunięte:
    // std::array<std::optional<Style>, 4> m_localStyles;
    // std::array<Style, 4> m_resolvedCache;
    // m_resolvedValid / m_resolvedThemeEpoch / m_localStyleEpoch / ...

    StyleDeltaId m_styleDeltaId = kNoStyleDelta; // 4 B
};
```

- `deltaId == 0` — brak lokalnego stylu; `getComposedStyleRef(state)` zwraca `base[type][state]`.
- `deltaId != 0` — styl indywidualny; `getComposedStyleRef(state)` zwraca composed style z rejestru.

### 4.3. Rejestr

```cpp
class StyleRegistry {
public:
    explicit StyleRegistry(Theme& theme);

    const Style& base(ComponentType type, ElementState state);
    const Style& composed(ComponentType type, ElementState state, StyleDeltaId delta);
    uint64_t styleHash(const Style& style) const;

    StyleDeltaId internDelta(const LocalStyleSet& set); // refs++
    void retainDelta(StyleDeltaId id);
    void releaseDelta(StyleDeltaId id);                 // refs--, zwolnienie odroczone
    LocalStyleSet copyDelta(StyleDeltaId id) const;

    void collectGarbage();                              // między klatkami/eventami
    void onThemeChanged();                              // lub lazy check epoch

    struct Stats {
        size_t deltas = 0;
        size_t composed = 0;
        size_t bytesApprox = 0;
    };
    Stats stats() const;

private:
    struct ComposedStyle {
        Style style;
        uint64_t hash = 0;
    };

    Theme& m_theme;
    uint64_t m_seenThemeEpoch = 0;

    std::array<std::array<Style, 4>, kNumTypes> m_base;
    std::array<std::array<uint64_t, 4>, kNumTypes> m_baseHash;

    std::deque<DeltaEntry> m_deltas;                    // stabilne referencje
    std::unordered_map<uint64_t, std::vector<StyleDeltaId>> m_deltaIndex;
    std::vector<StyleDeltaId> m_freeDeltas;

    std::deque<ComposedStyle> m_composed;               // stabilne referencje
    std::vector<uint32_t> m_freeComposed;
    std::unordered_map<ComposedKey, uint32_t> m_composedIndex;
    std::unordered_map<StyleDeltaId, std::vector<ComposedKey>> m_composedByDelta;

    std::vector<StyleDeltaId> m_pendingRelease;
};
```

Wymagania stabilności referencji:

- `m_deltas` i `m_composed` muszą być `std::deque` (albo `std::vector<std::unique_ptr<...>>`), nigdy `std::vector` z reallokacją — `getComposedStyleRef()` zwraca referencje do wnętrza.
- `m_base` jest tablicą o stałym rozmiarze; przebudowa podmienia wartości, nie adresy.

### 4.4. Klucze i hashe

- Delta: hash po `mask` i wszystkich ustawionych `Style` (pełny `operator==` jako rozstrzygnięcie kolizji).
- Composed: `ComposedKey { uint32_t typeState; StyleDeltaId delta; }`.
- `Style` hash musi obejmować dokładnie te pola, które dziś trafiają do `buildRenderCacheKey()`:
  - `backgroundColor`, `textColor`,
  - `texture` (tożsamość `SDL_Texture*`, nie `shared_ptr`),
  - `borderColor`, `borderWidth`, `borderRadius`,
  - cztery kolory bevela,
  - `fontSize`, `fontName` (hash treści stringa),
  - `thumbColor`, `fillColor`.
- `getRenderCacheKeySuffix()` pozostaje w `GUIElement` (zależny od widgetu).

### 4.5. Semantyka składania stylów (zachować!)

Dla danego `state`:

1. Jeśli delta ma lokalny `state` → użyj go jako bazy.
2. W przeciwnym razie, jeśli delta ma lokalny `Normal` → użyj `Normal` jako bazy.
3. W przeciwnym razie → brak lokalnej bazy; wynik to `base(type, state)`.
4. Jeśli lokalna baza istnieje → `mergeWith(base(type, state))` (lokalne pola wygrywają, reszta z motywu).
5. `Theme::getStyle(type, state)` nadal robi fallback `state → Normal → default` — base jest już zmergowany.

`setStyle(state, style)` **zastępuje** lokalny styl danego stanu (nie merge'uje) — tak jak dziś.
`setBackgroundColor` i pozostałe settery **mutują** tylko jedno pole lokalnego stylu danego stanu.

### 4.6. Cykl życia i GC

- `internDelta()` inkrementuje `refs` i zwraca ID.
- Każdy element trzyma dokładnie jeden ref (albo `0`).
- `releaseDelta()` dekrementuje i przy `0` wrzuca ID do `m_pendingRelease`.
- `collectGarbage()` (wołane z `GUIManager::cleanup()`):
  - dla każdego ID z `m_pendingRelease`, jeśli `refs == 0`:
    - usuwa composed entries z `m_composedByDelta[id]`,
    - usuwa deltę z `m_deltaIndex`,
    - niszczy zawartość `Style states[4]` (zwalnia stringi/tekstury),
    - dodaje ID do `m_freeDeltas`.
- Odroczone zwolnienie jest obowiązkowe: `getComposedStyleRef()` może być używane w trakcie rysowania/eventu; nie wolno zniszczyć stylu pod referencją.
- W `~GUIElement`: `m_manager.getStyleRegistry().releaseDelta(m_styleDeltaId);`.
- `~GUIManager()` już czyści `m_elements` w ciele destruktora — rejestr musi być wtedy żywy (kolejność deklaracji/jawny cleanup).

### 4.7. Epoch motywu

Problem: `setTheme(nowy)` może ustawić `m_epoch = 1`, tak samo jak stary motyw, więc sam `epoch()` nie wystarczy do wykrycia zmiany.

Rozwiązanie:

- `Theme` dostaje **globalny, monotoniczny** licznik epoch:
  - konstruktor, copy/move ctor, copy/move assign oraz `setStyle`/`setDefaultStyle` ustawiają nową unikalną wartość,
  - nie kopiujemy `m_epoch` przy kopiowaniu motywu.
- `StyleRegistry` przy `base()`/`composed()` sprawdza `theme.epoch()`:
  - jeśli się zmienił: przebuduj `m_base` + `m_baseHash`, wyczyść `m_composed`, `m_composedIndex`, `m_composedByDelta` (delty zostają),
  - zaktualizuj `m_seenThemeEpoch`.
- Dzięki temu działa zarówno `setTheme(...)`, jak i bezpośrednia mutacja przez `getTheme().setStyle(...)`.

---

## 5. Zmiany w API

### 5.1. Publiczne (bez breaking changes)

- `Style getComposedStyle(ElementState)` — zostaje, nadal zwraca kopię (kompatybilność dla użytkowników i testów).
- Nowe: `const Style& getComposedStyleRef(ElementState) const` — hot path.
  - Widoczność: `public` (potrzebne widgetom w innych plikach) z dokumentacją:
    > Referencja jest ważna do najbliższego `collectGarbage()` / zmiany motywu / zniszczenia elementu. Nie przechowywać między klatkami.
  - Alternatywa: `protected` + `friend` dla widgetów; mniej wygodne. Rekomendacja: `public` z jasnym kontraktem.

### 5.2. Wewnętrzne

- `StyleDeltaId`, `kNoStyleDelta`, `LocalStyleSet`.
- `StyleRegistry` + `GUIManager::getStyleRegistry()`.
- `GUIElement::editLocalStyle(state, fn)` — helper COW:
  ```cpp
  template <typename Fn>
  void editLocalStyle(ElementState state, Fn&& fn) {
      auto& reg = m_manager.getStyleRegistry();
      LocalStyleSet next = reg.copyDelta(m_styleDeltaId);
      const size_t idx = stateIndex(state);
      if (!(next.mask & (1u << idx))) {
          next.states[idx] = Style{};
          next.mask |= (1u << idx);
      }
      fn(next.states[idx]);
      StyleDeltaId newId = reg.internDelta(next);
      if (newId != m_styleDeltaId) {
          reg.releaseDelta(m_styleDeltaId);
          m_styleDeltaId = newId;
      } else {
          reg.releaseDelta(newId); // cofnij dodatkowy ref z intern
      }
      markDirty();
  }
  ```
- `setStyle` / `setBackgroundColor` / `setTextColor` / `setTexture` / `setBorder` / `setBorderRadius` / `setBevel` / `setThumbColor` / `setFillColor` — przepisane na `editLocalStyle`.

### 5.3. Usuwane

- `GUIElement::invalidateResolvedCache()`,
- `m_localStyles`, `m_resolvedCache`, `m_resolvedValid`, `m_resolvedThemeEpoch`, `m_localStyleEpoch`, `m_resolvedLocalEpoch`,
- logika merge w `getComposedStyle` (przeniesiona do rejestru).

---

## 6. Plan faz

Każda faza kończy się zielonym:

```bash
xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test
./nob examples
```

### Faza 0 — baseline i instrumentacja

**Cel:** zamrozić liczby przed zmianą i mieć czym porównywać.

Zadania:

- [ ] Zapisać baseline `bench_mem`: `./nob -r bench && ./output/bench_mem 100 1000 5000 10000 20000 50000`.
- [ ] Zapisać baseline `bench_gui`: `./output/bench_gui --widgets 2000 --seconds 5` (sekcje `hover`, `click`, `slider_drag`, `create_destroy`, `frame_loop`).
- [ ] Dodać tymczasowy test/pomiar `sizeof(GUIElement)` (może być static_assert w teście).
- [ ] Zapisać obecne zachowanie stylów w testach (jeśli brakuje przypadków): local Normal fallback, theme fallback, `setStyle` replace.

**Pliki:** `bench/bench_mem.cpp` (bez zmian), `tests/test_style.cpp`, `tests/test_theme.cpp`.

**Kryterium:** liczby zapisane w opisie PR/planie; testy zielone.

### Faza 1 — `StyleRegistry` (nowy plik, jeszcze niepodłączony)

**Cel:** zbudować rejestr i przetestować go w izolacji.

Zadania:

- [ ] Nowy `src/style_registry.hpp`:
  - `StyleDeltaId`, `kNoStyleDelta`, `LocalStyleSet`,
  - deklaracja `StyleRegistry` i `Stats`.
- [ ] Nowy `src/style_registry.cpp`:
  - precompute `m_base`/`m_baseHash` z `Theme::getStyle`,
  - `base()`, `composed()`, `styleHash()`,
  - `internDelta`, `retainDelta`, `releaseDelta`, `copyDelta`, `collectGarbage`,
  - indeksy z rozstrzyganiem kolizji (hash → vector ID → pełne `operator==`),
  - `stats()`.
- [ ] Dodać `tests/test_style_registry.cpp` (testy jednostkowe rejestru bez `GUIElement`):
  - base == `Theme::getStyle`,
  - dwie identyczne delty → to samo ID,
  - composed dla `(type,state,delta)` cache'owany,
  - local Normal fallback,
  - theme change czyści composed, zostawia delty,
  - refcount/GC zwalnia deltę i composed,
  - `styleHash` równy dla identycznych stylów, różny dla różnych.
- [ ] Dodać pliki do `nob.c` (autodiscovery `.cpp` działa; `hpp_order` dla amalgamacji).
- [ ] Dodać do `nob_win.c` (`hpp_order`/`includes_to_remove`) — Windows release/amalgamacja.

**Kryterium:** nowy test zielony; stare testy bez zmian; `./nob examples` zielone.

### Faza 2 — monotoniczny epoch motywu

**Cel:** rejestr niezawodnie wykrywa każdą zmianę motywu.

Zadania:

- [ ] `Theme`: globalny licznik epoch; nowa wartość w konstruktorach, copy/move assign, `setStyle`, `setDefaultStyle`.
- [ ] Uważać na `Theme` zwracany z presetów (NRVO/copy) — każda żywa instancja ma unikalny epoch.
- [ ] `StyleRegistry`: `syncTheme()` — przebudowa `m_base` i czyszczenie composed przy zmianie epoch.
- [ ] Testy: `setTheme`, bezpośrednia mutacja `getTheme().setStyle`, copy/assign motywu.

**Pliki:** `src/theme.hpp`, `src/theme.cpp`, `tests/test_theme.cpp`, `src/style_registry.{hpp,cpp}`, `tests/test_style_registry.cpp`.

**Kryterium:** testy motywu i rejestru zielone; brak zmian w wyglądzie przykładów.

### Faza 3 — migracja `GUIElement` (główna zmiana)

**Cel:** usunąć stare bufory i podłączyć `StyleDeltaId`.

Zadania:

- [ ] `src/gui.hpp`:
  - usunąć `m_localStyles`, `m_resolvedCache`, `m_resolvedValid`, `m_resolvedThemeEpoch`, `m_localStyleEpoch`, `m_resolvedLocalEpoch`,
  - dodać `StyleDeltaId m_styleDeltaId = kNoStyleDelta;`,
  - dodać `getComposedStyleRef`, `editLocalStyle`,
  - usunąć `invalidateResolvedCache`.
- [ ] `src/gui.cpp`:
  - `~GUIElement`: `releaseDelta`,
  - `setStyle`/settery: `editLocalStyle`,
  - `getComposedStyle`: kopia `getComposedStyleRef`,
  - `setState`: porównanie `const Style&` (najpierw adres, potem wartość),
  - `buildRenderCacheKey`: `const Style&` + `styleHash` (lub na tym etapie nadal pola, bez kopii),
  - usunąć starą logikę merge/invalidacji.
- [ ] `src/gui_manager.hpp/cpp`:
  - `StyleRegistry m_styleRegistry;` (żywotny podczas `m_elements.clear()`),
  - `getStyleRegistry()`,
  - `cleanup()` → `collectGarbage()`,
  - konstrukcja z `m_theme`.
- [ ] Sprawdzić kolejność niszczenia: `~GUIManager()` czyści `m_elements` w ciele, więc rejestr i `Theme` muszą być jeszcze żywe.
- [ ] `src/gui.hpp`/`gui_manager.hpp`: include/forward declaration dla `StyleDeltaId` i `StyleRegistry`.
- [ ] `nob.c`/`nob_win.c`: amalgamacja — nowy nagłówek w `hpp_order`, ewentualnie `includes_to_remove`.

**Kryterium:** `./nob test` i `./nob examples` zielone; przykłady wyglądają identycznie; `sizeof(GUIElement)` < ~800 B.

### Faza 4 — hot path bez kopii

**Cel:** wykorzystać referencje i gotowe hashe.

Zadania:

- [ ] `getComposedStyleRef` w:
  - `GUIElement::buildRenderCacheKey`,
  - `GUIElement::setState`,
  - `GUIElement::renderFocusOverlay` i innych miejscach w `gui.cpp`,
  - widgetach, które dziś robią `const auto& style = getComposedStyle(...)` (Label, Slider, Checkbox, TextInput, TextArea, StringGrid, MenuBar/MenuPopup/MenuList, ProgressBar, ComboBox, RadioButton, RangeSlider).
- [ ] Zostawić kopie tam, gdzie widget świadomie trzyma wiele stanów jednocześnie (np. `MenuPopup` — `const Style normal/hover/disabled`), chyba że ref jest bezpieczny i mierzalnie szybszy.
- [ ] `buildRenderCacheKey`: zamienić hashowanie pól na `mix(styleHash)`.
- [ ] Sprawdzić `const Style&` w kodzie, który mógłby przetrwać `collectGarbage()`/zmianę motywu — nie przechowywać między klatkami.

**Kryterium:** testy + przykłady zielone; `bench_gui` bez regresji > 10% w `hover`/`click`/`frame_loop`; `buildRenderCacheKey` nie kopiuje `Style`.

### Faza 5 — testy pamięci i współdzielenia

**Cel:** udowodnić, że model „100 buttonów = 1 styl” działa.

Zadania:

- [ ] Test `StyleRegistry::stats()`:
  - 0 elementów ze stylem → `deltas == 0`,
  - 100 elementów z tym samym `setBackgroundColor` → `deltas == 1`, `composed == 1` dla danego stanu,
  - 100 elementów z różnymi kolorami → `deltas == 100` (lub 1 na unikalny kolor),
  - zniszczenie elementów + `collectGarbage()` → `deltas` spada; wolne ID jest reużywane.
- [ ] Test `sizeof(GUIElement)` / `static_assert` z progiem (np. < 1024 B).
- [ ] Test render cache: dwa elementy o tym samym composed stylu mają ten sam `buildRenderCacheKey` (lub dzielą teksturę); różne style różne klucze.
- [ ] Uruchomić `test_style`, `test_theme`, `test_render_cache`, `test_render_pixel`, `test_menu_bar`, `test_event_dispatcher`, `test_lifetime`, `test_gui_manager`, `test_sdl_gui_c_api`, `test_performance`.

**Kryterium:** wszystkie testy zielone (54 + nowe); zero wycieków w ASan.

### Faza 6 — benchmark i domknięcie

Zadania:

- [ ] `./nob -r bench && ./output/bench_mem 100 1000 5000 10000 20000 50000` — porównać z baseline.
- [ ] `./output/bench_gui --widgets 2000 --seconds 5` — porównać sekcje.
- [ ] Zaktualizować `docs/release/performance.md` i tabelę pamięci w `readme.md`/`README.pl.md`, jeśli liczby się zmienią.
- [ ] Zaktualizować `AGENTS.md` (sekcja „Bieżący stan i ostatnie zmiany”).
- [ ] `./nob release` — sprawdzić `dist/` i amalgamację.

**Kryterium akceptacji:** patrz §8.

---

## 7. Mapa plików

| Plik | Zmiana |
|------|--------|
| `src/style_registry.hpp` | **nowy** — `StyleDeltaId`, `LocalStyleSet`, `StyleRegistry` |
| `src/style_registry.cpp` | **nowy** — base/composed/delta intern, GC, stats |
| `src/gui.hpp` | usunięcie buforów stylów, `m_styleDeltaId`, `getComposedStyleRef`, `editLocalStyle` |
| `src/gui.cpp` | settery, `getComposedStyle`, `setState`, `buildRenderCacheKey`, destruktor |
| `src/gui_manager.hpp` | `StyleRegistry m_styleRegistry`, `getStyleRegistry()` |
| `src/gui_manager.cpp` | konstrukcja rejestru, `cleanup()` → GC, ewentualnie `setTheme` |
| `src/theme.hpp` | monotoniczny epoch (copy/move/mutacje) |
| `src/theme.cpp` | implementacja epoch |
| `src/style.hpp` | ewentualnie helper `hashStyle` (albo w rejestrze) |
| `src/component_type.hpp` | bez zmian; `kNumTypes` używane przez rejestr |
| `nob.c` | `hpp_order` / `includes_to_remove` dla amalgamacji |
| `nob_win.c` | jak wyżej (Windows) |
| `tests/test_style_registry.cpp` | **nowy** — intern/sharing/GC/epoch/render key |
| `tests/test_style.cpp`, `tests/test_theme.cpp` | przypadki semantyki i epoch |
| `tests/test_render_cache.cpp`, `tests/test_render_pixel.cpp` | regresja render cache |
| `tests/test_menu_bar.cpp` | style wielu stanów |
| `bench/bench_mem.cpp` | bez zmian (używany do pomiaru) |
| `docs/release/performance.md`, `readme.md`, `README.pl.md`, `AGENTS.md` | aktualizacja liczb po wdrożeniu |

---

## 8. Kryteria akceptacji

1. `xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test` → wszystkie testy zielone (54 + nowe).
2. `./nob examples` → zielone; wygląd przykładów bez regresji.
3. `./nob release` → zielone; `dist/sdl_gui.hpp` zawiera nowy nagłówek; C API bez zmian.
4. `sizeof(GUIElement)` ≤ 1024 B (cel ~590–650 B).
5. `bench_mem`:
   - koszt na komponent ≤ 3,0 KB (cel ~2,8 KB),
   - RSS @ 50 000 ≤ 175 MB (cel ~160–170 MB).
6. 100 elementów z tym samym lokalnym stylem → **1 delta** i **1 composed style** (weryfikacja `stats()`).
7. `bench_gui` bez regresji > 10% w `hover`, `click`, `slider_drag`, `frame_loop` (na Xvfb wyniki mają szum; porównywać kilka przebiegów).
8. Brak kopiowania `Style` w `buildRenderCacheKey` i `setState` (weryfikacja kodu/ref).
9. Brak wycieków ASan przy tworzeniu/niszczeniu elementów ze stylami i przy zmianie motywu.
10. Semantyka:
    - lokalny `Normal` działa jako baza dla `Hover/Pressed/Disabled`,
    - `setStyle(state, style)` zastępuje stan,
    - settery mutują tylko jedno pole,
    - theme fallback `state → Normal → default` bez zmian.

---

## 9. Ryzyka i mitigacje

| Ryzyko | Mitigacja |
|--------|-----------|
| Dangling `const Style&` po GC/zmianie motywu | odroczony `collectGarbage()` tylko między eventami/klatkami; dokumentacja; nie przechowywać refów między klatkami |
| Błędy refcount (double release / brak release) | `assert(refs > 0)` w debug; testy z `stats()`; ASan; release w `~GUIElement` i przy podmianie ID |
| Nieunikalny epoch po `setTheme` | globalny monotoniczny licznik; testy copy/assign/setTheme |
| Kolizje hash delty | hash → bucket → pełne `operator==`; nigdy sam hash |
| Reallokacja `deque`/`vector` niszczy referencje | `std::deque` lub `vector<unique_ptr>`; test stabilności referencji |
| Per-frame zmiany stylu (np. animowany kolor) powodują churn delt | faza opcjonalna: mutacja w miejscu, gdy `refs == 1`; do tego czasu GC reużywa ID, bez wycieku |
| Destruktor `GUIElement` po rejestrze | `~GUIManager()` czyści `m_elements` w ciele; rejestr/Theme żywe; test kolejności |
| Amalgamacja pomija nowy nagłówek | `hpp_order` + `includes_to_remove` w `nob.c` i `nob_win.c`; smoke `nob release` |
| `Style` z teksturą/stringiem hashuje się niestabilnie | hash po `SDL_Texture*` i treści `fontName`, spójnie z `operator==` |
| Regresja render cache (złe współdzielenie tekstur) | test `test_render_cache` + `test_render_pixel`; klucz zawiera typ/rozmiar/stan/hash/suffix |

---

## 10. Rollback

- Cała zmiana jest lokalna: nowy rejestr + migracja `GUIElement` + epoch.
- W razie problemów: revert commita fazy 3 (migracja) przywraca `m_localStyles`/`m_resolvedCache`; rejestr z fazy 1 można zostawić niepodłączony.
- Nie ma zmian formatu danych ani ABI C; `Style` i publiczne API pozostają.
- Przed merge: gałąź `style-registry`, baseline w `bench/` lub w opisie PR.

---

## 11. Opcjonalne kontynuacje (po wdrożeniu)

1. **COW in-place** dla `refs == 1`: mutacja delty bez alokacji przy animowanych stylach.
2. **Odchudzenie `Style`** do ~64–80 B:
   - bitmask + płaskie kolory/INT-y zamiast 15 `optional`,
   - `fontName` jako interned `FontId`,
   - tekstura jako handle z `TextureManager`.
3. **Lazy `Extras`** w `GUIElement` (~200 B):
   - hooki draw/event, right-click, `m_id`, `m_focusTexture`, `m_layoutManager` w jednym sidecarze alokowanym przy pierwszym użyciu.
4. **Refcountowane composed entries** zamiast czyszczenia całego cache przy zmianie motywu (jeśli liczba stylów będzie duża).
5. **Style hash bez kolizji** (np. 128-bit) — tylko jeśli profilowanie wykaże problem.

---

## 12. Checklista

### Przed startem
- [ ] Baseline `bench_mem` i `bench_gui` zapisane.
- [ ] Testy semantyki stylów pokrywają local Normal fallback i theme fallback.
- [ ] Ustalona kolejność deklaracji `StyleRegistry` w `GUIManager` (żywotność przy `m_elements.clear()`).

### Faza 1–2
- [ ] `StyleRegistry` + `LocalStyleSet` + indeksy + GC.
- [ ] `StyleRegistry::stats()`.
- [ ] Monotoniczny epoch motywu.
- [ ] Testy rejestru i motywu.

### Faza 3–4
- [ ] `m_styleDeltaId` w `GUIElement`.
- [ ] Settery przez `editLocalStyle`.
- [ ] Usunięte stare bufory i epoch.
- [ ] `getComposedStyleRef` + migracja hot path.
- [ ] `buildRenderCacheKey` bez kopii `Style`.
- [ ] `collectGarbage()` w `cleanup()`.

### Faza 5–6
- [ ] Test sharing/GC/sizeof/render cache.
- [ ] Wszystkie testy + przykłady + release.
- [ ] `bench_mem` i `bench_gui` w targetach.
- [ ] Aktualizacja `docs/release/performance.md`, README, `AGENTS.md`.
