# AGENTS.md — SDL GUI

## Build system (nob)

```
./nob test          # build + run all tests
./nob test <filter> # run tests matching substring
./nob examples      # build all examples (default)
./nob bench         # build synthetic benchmark (output/bench_gui, real window)
./nob release       # build release artifacts (.a, .so, combined header)
./nob clean         # clean output directories
./nob non_unity     # compile each .cpp separately (for IDE)
```

Po buildzie testy można uruchomić bezpośrednio:
```
./output/test_slider
./output/test_slider "Value Initialization"
./output/test_slider "[slider]"
```

## Projekt w pigułce

SDL GUI to lekka biblioteka GUI oparta na SDL3. Cel: ułatwić tworzenie narzędzi i prototypów desktopowych w C++.

### Kluczowe komponenty

| Warstwa | Elementy |
|---------|----------|
| **Core** | GUIManager (kontekst, renderowanie, focus/modalność, kolejka relayoutu), GUIElement (hierarchia + cache tekstur, callbacki wskaźnika, role dialogowe), TextEditable (selekcja, clipboard) |
| **Widgety (28)** | Panel, Button, Label, Checkbox, RadioButton, RadioGroup, Slider, RangeSlider, StringGrid, ListView, TextInput, TextArea, ComboBox, TabControl, AnimatedImage, Image, Canvas, Canvas2D, ContextMenu, MenuBar, MenuList, CustomControl, Cursor, ArcContainer, ProgressBar, ScrollArea, WorldView, ShaderPanel |
| **Composite** | ModalDialog (baza), DialogBox, MessageBox, FileDialog, ColorDialog, FormDialog, ListDialog/ChoiceDialog (`src/composite/`) |
| **Editor** | EditorWindow, EditorState, PreviewWindow, LayoutImporter, LayoutExporter (`src/editor/`) |
| **Ekrany/okna** | ScreenManager (gry), WindowManager (wiele okien systemowych) |
| **Zasoby** | TextureManager, FontManager, TimerManager, AnimationManager |
| **Parsery** | JsonParser, SGMLParser, LayoutParser — definicja GUI z JSON/XML |
| **Style** | Style + Theme — tablica `[ComponentType][stan]` (`array<optional<Style>, 4>`) per typ per stan (Normal/Hovered/Pressed/Disabled); internowany `StyleRegistry` per GUIManager (base/composed/delta, GC w `cleanup()`, monotoniczny epoch motywu) — element trzyma tylko 4-bajtowy `StyleDeltaId`, hot path przez `getComposedStyleRef()` (ref ważny do GC/zmiany motywu) |
| **Layout** | Viewport (NonZero w ctorze GUIManagera) + Anchor (`HAnchor`/`VAnchor` enum + marginesy px) + Dock (`Dock` enum) + LayoutPass Measure/Arrange (`ILayoutManager`: `AnchorLayout` domyślny, `StackLayout`, `DockLayout`; `layoutChildren()` per widget) + automatyczny relayout (`invalidateLayout()`/`flushLayout()` w `update()`/`render()`, `relayoutNow()` tylko jawnie) |
| **Interakcja** | EventDispatcher (jeden hit-test + własny łańcuch hover, bubbling pointer callbacks `onPointer*`/`onWheel`/`onHover*`, `PointerCapture` + wirtualny `onDragMove`/`onMouseCaptureLost`, legacy `handleEvent`), `CursorShape`, `DialogButtonRole` (Default/Cancel + `Button::performClick()`), modalność `isOverlay` vs `isModal` (blokada tła, `FocusManager` owner-tagged scope + focus trap, zapis/przywracanie fokusu, scrim), `ViewTransform` (`world = screen / zoom` dla `WorldView`/`Canvas2D`) |

### Źródła

```
src/           — implementacja (C++23, moduły)
src/composite/ — gotowe dialogi
src/editor/    — edytor wizualny GUI
examples/      — 73 przykłady (00–72); examples/c/ — 17 przykładów C
tests/         — 61 binarek testowych w runnerze (Catch2; w tym pomocniczy test_zz_bisect.cpp)
docs/          — release/ (kanon end-user → dist/docs/), refactor_plan.md, archive/ (nieaktualne)
skills/sdl-gui/ — skill agenta (SKILL.md + references/); `./nob release` kopiuje do dist/skills/
lib/           — Catch2 amalgamated, tinyxml2
```

## Wzorce użycia

### SDLApp — helper RAII

`SDLApp` (`src/sdl_app.hpp`) inicjalizuje SDL3 i tworzy okno + renderer. Dwa konstruktory:

```cpp
// CPU renderer (standardowy)
SDLApp app("Tytuł", 800, 600);

// GPU renderer (dla ShaderPanel / Vulkan)
SDLApp app("Tytuł", 800, 600, false, GPU_VULKAN);
```

Dostęp: `app.getRenderer()`, `app.getWindow()`, `app.getGPUDevice()` (tylko GPU).  
Destruktor automatycznie sprząta — nie trzeba ręcznie niszczyć.

### Struktura każdego przykładu (boilerplate)

```cpp
#include "sdl_app.hpp"
#include "gui_manager.hpp"
#include "theme.hpp"
#include "std.hpp"          // zamiast <iostream>, <memory> itd.

int main(int, char**) {
    try {
        // 1. Inicjalizacja
        SDLApp app("Tytuł", 800, 600);
        SDL_Renderer* renderer = app.getRenderer();

        GUIManager guiManager(renderer, Viewport{800, 600});   // viewport NonZero w ctorze
        guiManager.setTheme(Theme::createDefaultTheme());   // KONIECZNE

        // 2. Tworzenie widgetów
        auto widget = std::make_unique<Panel>(guiManager, x, y, w, h);
        widget->setBackgroundColor(ElementState::Normal, {45, 48, 58, 255});
        // ... konfiguracja ...
        guiManager.addElement(std::move(widget));

        // 3. Pętla główna — KOLEJNOŚĆ MA ZNACZENIE
        bool quit = false;
        SDL_Event e;
        while (!quit) {
            Uint64 frameStart = SDL_GetTicks();   // do limitowania FPS (patrz app.endFrame)
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) quit = true;
                guiManager.processEvent(e);
            }
            guiManager.update();    // timery, animacje, tooltipy
            guiManager.cleanup();   // usuwa elementy z markForDeletion()
            SDL_SetRenderDrawColor(renderer, 40, 42, 54, 255);
            SDL_RenderClear(renderer);
            guiManager.render();
            SDL_RenderPresent(renderer);
            app.endFrame(frameStart);   // cap ~60 FPS — BEZ TEGO pętla kręci się tysiące FPS i zjada 1 rdzeń CPU
        }

    } catch (const std::runtime_error& e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    return 0;
}
```

**Krytyczne**: `processEvent` → `update` → `cleanup` → `render` — ta kolejność jest obowiązkowa.  
Pominięcie `update()` psuje tooltipy. Pominięcie `cleanup()` powoduje wyciek elementów z `markForDeletion()`.

### Tworzenie i dodawanie widgetów

Widgety tworzy się jako `std::unique_ptr`, konfiguruje, potem przekazuje ownership:

```cpp
// Wzorzec A: stwórz → skonfiguruj → dodaj
auto btn = std::make_unique<Button>(guiManager, 10, 10, 120, 40, "Kliknij");
btn->setBorder(ElementState::Normal, {100, 100, 255, 255}, 2);
btn->setBorderRadius(ElementState::Normal, 8);
btn->setOnClickCallback([](GUIElement*) { /* ... */ });
guiManager.addElement(std::move(btn));

// Wzorzec B: dzieci przed rodzicem
auto panel = std::make_unique<Panel>(guiManager, 0, 0, 200, 100);
panel->addChild(std::move(label));
panel->addChild(std::move(button));
guiManager.addElement(std::move(panel));
```

**Uwaga**: widgety top-level (dodane do `GUIManager`) mają współrzędne względem okna.  
Dzieci (`addChild()`) mają współrzędne względem rodzica.

### Style i Theme

`Style` ma same `optional<T>` — brak wartości = dziedziczenie z themu:

```cpp
Style s;
s.backgroundColor = {45, 48, 58, 255};
s.borderColor     = {98, 114, 164, 255};
s.borderWidth     = 2;
s.borderRadius    = 10;
widget->setStyle(ElementState::Normal, s);

// Skróty z GUIElement:
widget->setBackgroundColor(ElementState::Hover, {60, 63, 73, 255});
widget->setBorder(ElementState::Pressed, {200, 100, 100, 255}, 3);
widget->setTextColor(ElementState::Disabled, {128, 128, 128, 255});
```

Kaskada: `m_localStyles[state]` → `Theme[type][state]` → `Theme[type][Normal]` → `m_defaultStyle`.  
`ElementState`: `Normal`, `Hover`, `Pressed`, `Disabled`.

### Callbacki i ElementRef

Każdy widget ma własne callbacki. Do komunikacji między widgetami używa się `ElementRef<T>`:

```cpp
auto label = std::make_unique<Label>(guiManager, 10, 10, "0");
auto ref = guiManager.makeRef(label.get());   // PRZED std::move!

auto slider = std::make_unique<Slider>(guiManager, 10, 50, 200, 30, 0, 100, 50);
slider->setOnChangeCallback([ref](GUIElement* e) {
    auto* s = static_cast<Slider*>(e);
    if (s && ref) ref->setText(std::to_string(s->getValue()));
});

panel->addChild(std::move(label));
panel->addChild(std::move(slider));
```

`ElementRef` sprawdza `isElementAlive()` przy każdym dostępie — bezpieczny dangling pointer.

### Anchor + LayoutPass (responsywny layout)

```cpp
Anchor::center()             // centruj w rodzicu
Anchor::fill(0)              // wypełnij cały rodzic
Anchor::topBar(50, 10, 10)   // pełna szerokość, 50px od góry, 10px marginesy boczne
Anchor::bottomBar(50, 10, 10)
Anchor::leftSidebar(60, 70)   // szerokość z konstruktora elementu
Anchor::horizontalStretch(5, 5)
Anchor::bottomRightAt(12, 34)  // osobne marginesy prawa/dół
Anchor::topCenter(40)          // środek poziomy, 40px od góry
Anchor::pinned(HAnchor::Right, VAnchor::Bottom, 0, 0, 12, 34)  // escape hatch
```

Enum per oś (`HAnchor::{None,Left,Center,Right,Stretch}`, `VAnchor::{None,Top,Center,Bottom,Stretch}`) + marginesy int w px. Brak magicznych floatów: `1px` osiągalne, center to wariant (nie `0.5`). Silnik: jeden pass Measure/Arrange (`ILayoutManager`: domyślny `AnchorLayout`, `StackLayout` do pasów/kolumn); widgety z własną geometrią nadpisują `layoutChildren()` (Button: label, Slider: track, ScrollArea: viewport/slidery, TabControl: zakładki, DialogBox/FileDialog: pas przycisków). Parser czyta `anchorH/anchorV` (`none|left|center|right|stretch` / `none|top|center|bottom|stretch`) + `marginLeft/Top/Right/Bottom` (px) i tworzy od razu docelowy rect (bez dummy `(0,0)`).

Dla resize: okno z `SDLApp("Tytuł", 800, 600, true)` (resizable), w pętli obsłuż `SDL_EVENT_WINDOW_RESIZED` → `guiManager.handleResize(w, h)` (propaguje do WSZYSTKICH top-level, też bez anchorów; wymiary <= 0 ignorowane — niezmiennik NonZero).

### Najczęstsze pułapki

| Problem | Przyczyna |
|---------|-----------|
| Widget się nie rysuje | Brak `guiManager.setTheme(Theme::createDefaultTheme())` |
| Tooltip nie znika | Brak `guiManager.update()` w pętli |
| Elementy nie są usuwane | Brak `guiManager.cleanup()` w pętli |
| Crash przy callbacku | `ElementRef` nie utworzony przed `std::move()` |
| Dziwne pozycje dzieci | Dzieci mają współrzędne względem rodzica, nie okna |
| Zmiana stylu nie działa | Trzeba wywołać `markDirty()` (settery robią to automatycznie, ale bezpośrednia zmiana `Style` nie) |

## Architektura szczegółowa

### Render flow
1. `GUIManager::render()` → `GUIElement::render()`
2. `wantsDirectRender()?` → `drawDirect()` : `renderToCache()` → `m_cachedTexture`
3. Dzieci renderowane z `parent_clip_rect`
4. GPU: elementy używają SDL_gpu przez `m_gpuState`

### Memory
- Hierarchia elementów: `unique_ptr`
- SDL resources: `SharedTexture`/`SharedFont` (`shared_ptr` z custom deleterami w `sdl_deleters.hpp`)
- Render cache: `m_cachedTexture` invalidowany przez `m_isDirty`; cache w `TextureManager` jest **weak** (widget jest holderem, wpis znika z ostatnim `SharedTexture`/`TextLease` — jawny release, bez prune'a i budżetu bajtów). Path cache (assety) pozostaje strong.
- Element lifecycle tracking: sloty generacyjne (`m_slots`/`ElementHandle`) dla bezpieczeństwa `ElementRef`

### Embedded Assets
Osadzanie PNG/TTF w binarkę: tabela `g_embedded_assets[]` w `nob.c` →
`build_embedded_assets()` generuje `output/embedded_assets_data.c`
(tablice `_binary_<nazwa>_start/_size`, bez GNU `ld` — przenośne na
Windows/MinGW) → zwykły `CC` do `.o` + auto-generowany
`src/embedded_assets.hpp` (`g_embeddedAssets[]`). Ładowanie:
`loadTextureFromMemory`/`loadFontFromMemory`
(`SDL_IOFromConstMem` → `IMG_Load_IO`/`TTF_OpenFontIO`); po
`registerEmbeddedAssets` (przykład 32) przezroczyste dla
`loadTexture("assets/...")`. Shadery GPU analogicznie: `glslc` → SPIR-V
→ `output/shader_spirv_data.c` + `output/gpu_shader_spirv.hpp`.
Brak assetu/`glslc` to WARNING + skip (`example_needs()`: 32→`NEED_EMBEDDED`,
40/41→`NEED_SHADERS`), nie błąd buildu; embed/SPIR-V linkowane tylko do
binarek, które ich potrzebują (testy/bench wcale).

### Hover performance (kluczowe)
`getAbsolutePosition()` cache'owane (`m_cachedAbsPos` + `m_absPosValid`);
hover/tooltip liczone w bazie z pozycji eventu (jedno `contains()`, brak
`SDL_GetMouseState`); widgety nie nadpisują `handleEvent` (semantyka
w `handleSelf`/`onDragMove`, centralny `EventDispatcher` — patrz
[patterns.md](docs/release/patterns.md)). Efekt: tysiące elementów
z kilkuset ms → ~16 ms/klatkę (2026-06-21), drag motion O(1).

## Technologie

| Kategoria | Szczegóły |
|-----------|----------|
| **Język** | C++23 z modułami |
| **Kompilator** | `clang++-22` z `libc++` (LLVM-23) |
| **Zależności** | SDL3, SDL3_image, SDL3_ttf, tinyxml2 (wbudowany), Catch2 (amalgamated) |
| **Build** | `nob.c` + `nob.h` v3.8.0, unity build, `Nob_Procs` do równoległego linkowania |
| **Moduły** | Prekompilowane `std.pcm` i `std.compat.pcm` w `modules_cache/` |
| **Optymalizacje** | Release: `-O3 -march=native -flto`. Debug: `-g -O0 -fsanitize=address,undefined` |
| **Formatowanie** | `.clang-format` w korzeniu projektu |

### SDL3 API helpers
- `SDLRectToFRect()` — zamiast manualnych `static_cast<float>` na `SDL_Rect`
- `RenderRect()` — opakowanie `SDL_RenderRect`
- `SetDrawColor(renderer, c)` — zamiast rozwlekłego `SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a)`
- `TextureWidth()` / `TextureHeight()` — zamiast `SDL_GetTextureSize` + `static_cast<int>`
- `drawRoundedTexturedRect()` — renderowanie tekstury z zaokrąglonymi rogami (UV clipping przez `SDL_RenderGeometry`)

Zasoby muszą być dostępne przez `pkg-config sdl3 sdl3-image sdl3-ttf`. `PKG_CONFIG_PATH=/usr/local/lib/pkgconfig`.

## Testy

- **Framework**: Catch2 (amalgamated: `lib/catch_amalgamated.hpp`)
- **Helper**: `tests/test_helper.hpp/cpp` — headless SDL init (okno tworzone jako `SDL_WINDOW_HIDDEN`), `createMouseEvent()`, `createKeyboardEvent()`
- **Uruchamianie**: `./nob test` uruchamia binarki testowe **równolegle** (dynamiczna kolejka, domyślnie `min(16, nprocs)` zadań; `NOB_TEST_JOBS=<n>` zmienia limit). Output każdego testu trafia do `output/test_logs/<nazwa>.log` — przy porażce wypisywany jest ogon logu. Okna SDL w testach są ukrywane przez zmienną `SDL_GUI_HIDDEN=1` (ustawianą przez runnera; respektują ją `SDLApp`, `Window` i `WindowManager`).
- **Widgety testowane (25)**: Button, Checkbox, ComboBox, Canvas, Canvas2D, ContextMenu, MenuBar, Label, ListView, Panel, RadioButton, RadioGroup, Slider, RangeSlider, StringGrid, TabControl, TextArea, TextInput, AnimatedImage, Cursor, ArcContainer, ProgressBar, ScrollArea, WorldView, ShaderPanel (CPU)
- **Composite (5)**: ModalDialog, ModalCore (modalność/focus/role/scrim), DialogTheme (style/autoSize/wiersze przycisków), ColorDialog, ListDialog
- **Menedżery (4)**: FontManager, TextureManager, TimerManager, AnimationManager
- **Systemy (14)**: GUIElement, GUIManager, Theme, StyleRegistry, Easing, UTF8, Anchor (enum H/V + marginesy px, presety, Viewport NonZero, LayoutPass, StackLayout, DockLayout), Style, TextEditable (bazowa klasa przez podklasę testową), RenderCache, RenderPixel (pikselowa walidacja renderowania), Performance, PointerEvents (callbacki wskaźnika/drag/kursor), Relayout (inwalidacja + flush)
- **Layout/helpery/lifetime (3)**: DockLayout (+fixture'y JSON/XML), UI helpers (`ui_helpers`), Lifetime (SlotMap/Handle + WidgetFactory + diff edytora)
- **Screen/Window (2)**: ScreenManager, WindowManager
- **Parsery (3)**: JsonParser, SGMLParser, LayoutParser (fixture'y w `tests/data/` — `layout.json`, `layout.xml`, `widgets.json`, `win95_bevel.json/xml`, `bad.*`)
- **C API (1)**: test_sdl_gui_c_api (Phase 0+1+2+3; + pixel test renderowania kursora — pozycja myszy ze syntetycznego motion eventu, bez warpowania wskaźnika)

Testy integracyjne: 73 przykłady (`examples/`, 00–72) + 17 przykładów C (`examples/c/`) do manualnej weryfikacji wizualnej.

## Powtarzalne zadania

### Jak dodać nowy widget

1. Stwórz `src/nazwa_widgetu.hpp` + `src/nazwa_widgetu.cpp`, klasa dziedziczy po `GUIElement`
2. Zaimplementuj `draw()` (rysowanie do cache) lub `wantsDirectRender()` + `drawDirect()`
3. Nob.c automatycznie wykrywa nowe pliki w `src/`, `src/composite/`, `src/editor/`
4. Stwórz `examples/example_nazwa_widgetu.cpp`, uruchom `./nob` i przetestuj
5. (Opcjonalnie) Stwórz `tests/test_nazwa_widgetu.cpp` z `TestHelper`, uruchom `./nob test`

### Jak dodać test jednostkowy

```cpp
#define CATCH_CONFIG_MAIN
#include "lib/catch_amalgamated.hpp"
#include "tests/test_helper.hpp"
#include "nazwa_widgetu.hpp"

TEST_CASE("NazwaWidget - opis", "[tag]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    SECTION("nazwa sekcji") {
        REQUIRE(warunek);
    }
}
```

Uruchom: `./nob test`

### Debugowanie

- **Problemy z zasobami**: sprawdź ścieżki i logi `SDL_LogError` z menedżerów
- **Widget się nie rysuje**: sprawdź flagę `m_isDirty`
- **Skomplikowany build**: `./nob non_unity` — kompiluje każdy `.cpp` osobno, łatwiej znaleźć błędy

## Bieżący stan i ostatnie zmiany

<!--
  ═══════════════════════════════════════════════════════════════════
  Ta sekcja jest NAJWAŻNIEJSZA dla ciągłości pracy między sesjami.
  Po KAŻDEJ znaczącej zmianie (nowy widget, optymalizacja, bugfix,
  refactor) dopisz zwięzły wpis z datą. Format:

  ### Krótki tytuł (YYYY-MM-DD)
  - Co zmieniono i dlaczego
  - Efekt: X/Y testów przechodzi, wszystkie przykłady się budują
  - Zmienione pliki: lista najważniejszych

  Nie duplikuj wpisów. Stare wpisy też mają wartość — pokazują
  historię decyzji projektowych. Jeśli lista staje się za długa
  (>10 wpisów), przenieś najstarsze do osobnego pliku CHANGELOG.md.
  ═══════════════════════════════════════════════════════════════════
-->

### De-bloat ostatniego commita (e1df758) — 7 etapów (2026-12-23)
- **Co**: domknięto przegląd jakościowy ostatniego commita bez zmiany kontraktów behawioralnych: (1) usunięto równoległy system callbacków drag i `getOn*`/`hasOn*`; pointer callbacki w jednym prywatnym `std::array`, hover liczony w `EventDispatcher` z jednego hit-testu (usunięte `m_pointerHovered`/rejestr hover), wspólny `hitElementAt`/`cursorShapeForHit`, `isInteractive()` w dispatchu/hoverze/kursorze/`performClick`/`findRoleButton`; (2) modalne scope'y w `FocusManager` (owner-tagged `pushScope`/`popScopeFor`/`pruneScopes`, ContextMenu i ModalDialog wspólnie), jedna rekurencja zbierania focusowalnych, ListDialog bez event-hooków/fokusu w konstruktorze; (3) `invalidateLayout` bez pętli po przodkach i `m_layoutDirty`, `flushLayout`/`relayoutNow` na wspólnym `runLayoutBatch` z generacyjnymi handle'ami; (4) wspólny `text_layout` (split/wrap/hard-break, `resolveStyleFont`) dla Label/TextArea/Canvas2D/FormDialog, `DialogBox::autoSize(SizeLimits)` + MessageBox bez sond `Label`, jeden helper paska tytułu z motywu (`drawDialogTitleBar`/`drawDialogTitleText`/`syncLabelTextColor`) w DialogBox/FormDialog/FileDialog/ColorDialog/ListDialog, usunięte aliasy `fitToContent`/`setPadding`/`setDefaultButtonId`/`setCancelButtonId`/`autoLayoutButtons`; (5) StringGrid: jeden `RowRecord` (teksty, metadata, cell-meta, lease'y tekstur) z atomowym sort/insert/remove, `selected`/`current` wyliczane przy odczycie, wyodrębniony `emitSelectionChanged`; ListView bez `setOnRowSelectionChange*` i z jedną ścieżką dispatchu; ListDialog bez `m_items`/`m_syncingSelection` (źródłem prawdy ListView, `getItems()` po wartości); parser/fabryka na `WidgetRowSpec` + `row_types.hpp`; (6) wspólne `render_helpers.hpp` (`ScopedTextureAlpha`, `ScopedRenderClip`, `ScopedBlendMode`, opakowanie `drawBackgroundAndBorder` z opacity) w Canvas2D/StringGrid/TextArea/ModalDialog; `CanvasTransform` w `view_transform.hpp`, `ViewTransform` bez `apply`/`inverse`/`compose`/`inverted`/`isIdentity`; WorldView `commitViewChange` + `syncCanvasContent` + `clearChrome`; TextArea `ScrollbarMode`/`computeScrollbarGeometry` bez `m_locked_hovered`; (7) C API: usunięte łamiące aliasy (`sdlgui_choice_dialog_create`, `sdlgui_canvas2d_set_on_rebuild`, `sdlgui_element_set_on_drag_*`) i zbędne wrappery `checked_*` (jeden `checked_elem<T>`), naprawione podwójne wypełnianie metadata wiersza; `nob.c`/`nob_win.c` zsynchronizowane (`row_types.hpp`, brakujące widżety/transformacje), dokumentacja/skill przykłady zaktualizowane.
- **Efekt**: `xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test` → **61/61** (w tym pixel testy StringGrid/TextArea/Canvas2D/WorldView); `./nob examples` → **72 zbudowane, 0 pominiętych**; `./nob release` zielone (dist + wszystkie 17 przykładów C). Na tym stanowisku bez Xvfb 2 testy pikselowe StringGrid nie przechodzą również na czystym `HEAD` (weryfikacja w `/tmp/sdl_baseline`), więc pełna walidacja przez Xvfb.
- Zmienione pliki: src/{event_dispatcher,focus_manager,gui,gui_manager,label,text_area,string_grid,list_view,widget_factory,canvas2d,world_view,view_transform,sdl_gui.h,sdl_gui_c_api}.{hpp,cpp}, src/composite/{modal_dialog,dialog_box,message_box,form_dialog,file_dialog,color_dialog,list_dialog}.{hpp,cpp}, src/{row_types,text_layout,render_helpers}.hpp, src/text_layout.cpp, src/layout_parser.cpp, src/context_menu.cpp, src/button.cpp, nob.c, nob_win.c, tests/{test_pointer_events,test_dialog_theme,test_lifetime,test_list_view,test_canvas2d,test_sdl_gui_c_api}.cpp, docs/release/{core,resources,patterns,composites,c_api}.md, docs/release/widgets/{Canvas2D,StringGrid,ListView,ListDialog,FormDialog,TextArea,WorldView}.md, skills/sdl-gui/{SKILL.md,references/gui-app.md,references/rts-game.md}, examples/{71_list_dialog.cpp,c/17_game_features.c}

### Dokumentacja game-features (2026-12-23)
- **Co**: uzupełniono release docs i skill dla funkcji gier/interakcji: nowy `docs/release/widgets/ListDialog.md` (ListDialog/ChoiceDialog), rozbudowane `widgets/WorldView.md` (zoom/kamera, gesty, `ViewTransform`, `Canvas2D` w koordynatach świata) i `widgets/Canvas2D.md` (`ViewTransform`), `composites.md`/`core.md` (modalność `isOverlay` vs `isModal`, focus trap/zapis fokusu, `DialogButtonRole`, `performClick`, scrim, role DialogBox/FormDialog, autoSize), `c_api.md` (nowe symbole: Label/TextArea/StringGrid/ListView metadata+callbacki, Canvas2D, ListDialog, WorldView, pointer/cursor, relayout, role/modalność/scrim), `patterns.md`, wskaźniki w `widgets/README.md`/`index.md`/`resources.md`; skill `SKILL.md` + `references/{rts-game,gui-app}.md` (liczby 73 C++/17 C, automatyczny relayout, modal/pointer/Canvas2D/WorldView/ListDialog). Zaktualizowano liczby w AGENTS.md (28 widgetów, 61 binarek testowych). Zmiany wyłącznie w dokumentacji/skillu — bez uruchamiania builda.

### StyleRegistry — internowane style, `GUIElement` bez buforów stylów (2026-12-10)
- **Co**: wdrożony `docs/style_registry_plan.md`. Nowy `src/style_registry.{hpp,cpp}`: per-`GUIManager` rejestr — base (`Theme::getStyle` pre-mergowany z defaultem, przebudowywany przy zmianie epocha), internowane delty lokalnych override'ów (`LocalStyleSet`, refcount + odroczone zwolnienie, GC w `GUIManager::cleanup()`), internowane composed (`(type,state,delta)` z gotowym hashem). `GUIElement` stracił `m_localStyles` + `m_resolvedCache` (~1120 B) na rzecz 4-bajtowego `StyleDeltaId`; settery idą przez COW `editLocalStyle` (impl w `gui.cpp` — `GUIManager` jest niekompletny w `gui.hpp`); `getComposedStyleRef()` to hot path (kontrakt: ref ważny do GC/zmiany motywu), `getComposedStyle()` zostaje kompatybilnie. `buildRenderCacheKey()` używa `composedHash()` zamiast kopiować `Style` i hashować 15 pól; `setState` porównuje referencje. `Theme::epoch()` jest globalnie monotoniczny (nowa wartość także przy copy/move — `setTheme` i mutacja przez `getTheme()` wykrywane niezawodnie).
- **Efekt**: `xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test` → **55/55** (nowy `tests/test_style_registry.cpp`: epoch, internowanie/GC/hashe w izolacji + integracja — 100 paneli = 1 delta i 1 composed, `sizeof(GUIElement) < 1024`); `./nob examples` 69/69; `./nob release` zielone (rejestr w amalgamacji `dist/sdl_gui.hpp`, C API bez zmian). `bench_mem` (release): **~2,1 KB/widget** (było ~4,2), RSS @50 000 **128 MB** (było 229). ASan leak-check (`detect_leaks=1`) czysto dla `test_style_registry` i `test_sdl_gui_c_api`.
- Zmienione pliki: src/style_registry.{hpp,cpp} (nowe), src/gui.{hpp,cpp}, src/gui_manager.{hpp,cpp}, src/theme.{hpp,cpp}, src/{label,slider,checkbox,radio_button,progress_bar,range_slider,text_input,text_area,combobox,string_grid,menu_bar,menu_popup,menu_list,composite/form_dialog}.cpp (hot path na `getComposedStyleRef`), nob.c, nob_win.c, tests/test_style_registry.cpp (nowy), docs/release/performance.md, readme.md, README.pl.md, AGENTS.md

### Porządek AGENTS.md — archiwizacja changelog (2026-12-10)
- **Co**: 13 najstarszych wpisów (2026-10-17 … 2026-09-07) przeniesiono z AGENTS.md do `CHANGELOG.md` (zachowana kolejność malejąca); w AGENTS.md zostaje 8 poprzednich wpisów. Skrócone sekcje Embedded Assets i Hover performance. Poprawione nieaktualne liczby w stanie bieżącym (70 przykładów 00–69 + 16 C, 54 binarki testowe, widgety 27 + FormDialog w composite) i błędny przykład `Label(manager,x,y,w,h,…)` w sekcji ElementRef.
- Zmienione pliki: AGENTS.md, CHANGELOG.md

### Audyt dokumentacji + skill — domknięcie luk (2026-12-10)
- **Co**: porównano `src/component_type.hpp` + publiczne API nagłówków z `docs/release/` i `skills/sdl-gui/`. Brakujące strony/sekcje: nowa `docs/release/widgets/ColorDialog.md` (+ sekcja w `composites.md`, wpisy w `widgets/README.md`, `docs/index.md`, `docs/release/index.md`); `ModalDialog` opisany we wstępie `composites.md` (`closeWithResult`/`centerInViewport`, Esc/Enter). Uzupełnione API w stronach widgetów: Label (`setAlignment`/`setFontSize` — usunięte fałszywe „tylko w konstruktorze”), Cursor (`setCursorSurface`/`setSystemCursor`, pozycja z `MousePositionService` bez `SDL_GetMouseState`), TextEditable (`setMaxLength`/`setCharFilter`), TextInput (`setOnKey`/`setCursorPos`), MenuBar (stan paska, `setCommandIdHandler`, kolejność action→id→string), MenuList (pełna tabela metod), TabControl (`getTabCount`/`getTabContent`), ContextMenu (introspekcja; usunięte fałszywe 800×600 — clamp do viewportu), FormDialog (`setTitle`/`getTitle`). `core.md`/`resources.md`: Dock/`DockLayout`, opacity/`fadeOut*`, control-id/`findBy*`/`isEffectivelyVisible`, hooki draw/event, `requestFocus` vs `setKeyboardFocus`; poprawione nieistniejące `applyAnchor` i floatowy `Anchor`. `c_api.md`: 10 brakujących nazw (`sdlgui_element_set/get_dock`, `set_dock_layout`, `sdlgui_form_add_button/edit/custom`, `set_item_enabled/text/rect`, `sdlgui_menu_item_set_shortcut_display`) — pokrycie C API 340/340 nazw. Naprawione niekompilujące się przykłady `Label(manager,x,y,w,h,"…")` (TextInput/TextEditable/TextArea/managers). Skill: zakres przykładów 00–64→00–69, mapa docs +ColorDialog/FormDialog/performance, tabela widgetów +Image/Cursor/ShaderPanel/MenuBar/WorldView, dialogi +ColorDialog/FormDialog.
- **Celowo bez osobnej strony**: `MenuPopup` (wewnętrzny, dokumentowany w `MenuBar.md`), `GUIElement` (w `core.md`), `DialogBox`/`FileDialog` (w `composites.md`).
- Efekt: re-audyt pokrycia czysty (wszystkie `ComponentType` z dokumentacją, 0 brakujących nazw C API); zmiany wyłącznie docs/skill, bez kodu — builda nie wymagały.
- Zmienione pliki: docs/release/widgets/ColorDialog.md (nowy), docs/release/{core,resources,c_api,composites,index,patterns,managers}.md, docs/release/widgets/{Label,Cursor,TextInput,TextArea,TextEditable,TabControl,ContextMenu,MenuBar,MenuList,FormDialog,README}.md, docs/index.md, skills/sdl-gui/{SKILL.md,references/gui-app.md,references/rts-game.md}, AGENTS.md

### Nowy README (front page) + bench_mem + docs (2026-12-10)
- **README**: `readme.md` (EN) i `README.pl.md` (PL) przepisane z technicznej ściągi na stronę marketingową: hero (animowany webp), „Why SDL GUI", tabela pamięci, galeria screenów/animacji, szybki start i linki do docs. Szczegóły techniczne przeniesione do `docs/release/getting_started.md` (nowa sekcja budowania z repo przez `nob` + ściąga SDL3 vs SDL2) oraz nowego `docs/release/performance.md` (metodologia + tabela 100–50 000 widgetów + benchmarki zdarzeń).
- **Nowy benchmark**: `bench/bench_mem.cpp` — headless (`SDL_VIDEODRIVER=dummy`), mierzy `VmRSS` z `/proc/self/status` przed/po budowie i po jednej klatce; domyślne county 100…50 000. Wpięty w `./nob bench` obok `bench_gui` (wspólny helper `build_bench_binary`).
- **Obrazy**: `docs/images/` — 7 screenów (20 widgets, 28 theme, 48 Win95, 49 arc, 60 saper, 67 ColorDialog, 68 menu bar) + 3 animacje webp (widgets-demo/interakcja, equalizer, breakout) nagrane pod Xvfb; łącznie ~216 KB.
- **Pomiar release**: ~4 KB/widget, RSS procesu 21 MB @1k, 40 MB @5k, 63 MB @10k, 229 MB @50k (baza ~9 MB: SDL3 + font + renderer).
- Efekt: `xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test` → **54/54**; `./nob examples` zielone; `./nob -r bench` buduje `bench_gui` + `bench_mem`.
- Zmienione pliki: readme.md, README.pl.md, nob.c, bench/bench_mem.cpp (nowy), docs/release/performance.md (nowy), docs/release/getting_started.md, docs/release/index.md, docs/index.md, docs/images/* (nowe), AGENTS.md

### Punkt 1 — EventDispatcher + FocusManager + PointerCapture (2026-12-10)
- **Core**: nowe `src/event_dispatcher.{hpp,cpp}` (`EventDispatcher`, `PointerCapture`) i `src/focus_manager.{hpp,cpp}`. `GUIManager::processEvent` deleguje do dispatchera: jeden pipeline (mouse position → capture short-circuit → keyboard context gesture → menu accelerators → focus routing → propagation → focus policy). Jeden `hitTest`/`findElementAt` wybiera cel polityki fokusu i gestu menu; `EventScope` dalej drenuje `m_pendingElements`. Focus/capture przeniesione z managerowych handle'i do `FocusManager` (handle + `FocusScope`) i `PointerCapture` (owner handle, `autoReleaseOnUp`, `moveOutside`); API `captureMouse/releaseMouse/getMouseCapture`, `requestFocus`, `setKeyboardFocus`, `pushFocusScope/popFocusScope` bez zmian.
- **Widgety**: usunięte wszystkie override'y `handleEvent()` (TextInput, TextArea, StringGrid, ListView, ComboBox, ScrollArea, Slider, RangeSlider, Canvas, CanvasPanel, ContextMenu, ModalDialog) — semantyka w `handleSelf()`, drag w nowym `onDragMove(x,y)` (wołany przez capture także poza bounds). Base `handleEvent` blokuje propagację do dzieci, gdy rodzic disabled (disabled Slider nie łapie kliknięć +/-). Hover/tooltip liczone w bazie z pozycji każdego eventu myszy (`contains()`), `m_isHovered` zostaje tylko dla kółka. Button/Checkbox nie robią już `requestFocus` na BUTTON_DOWN; RadioButton jawnie kończy klik na LMB-up (nie wnioskuje z Pressed→Hover).
- **Gesture menu**: `hasContextMenu()`/`requestContextMenu(x,y)` w bazie; RMB-down i klawisz Menu (`SDLK_APPLICATION`) / Shift+F10 idą przez jeden gest z hit-testem pod kursorem (`dispatchContextMenuAt`). `setOnRightClickCallback`/`hasOnRightClickCallback` zachowane; TextInput/TextArea (`TextEditable::requestContextMenu`) i StringGrid/ListView mają własne menu (Copy itd.). `ContextMenu` używa `FocusScope` (push na show, pop z auto-restore na hide).
- **PointerCapture lifecycle**: `setVisible(false)`/`setEnabled(false)`/`markForDeletion()` zwalniają capture natychmiast, `onMouseCaptureLost` dokładnie raz (idempotentny release + auto-release na LMB-up). RangeSlider zachowuje drag poza widgetem z clampem. `Cursor` nie ma już `m_mouseX/Y` ani fallbacku `SDL_GetMouseState` — `MousePositionService` w `GUIManager` (zasilany w dispatcherze) jest jedynym źródłem prawdy.
- **Efekt**: `xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test` → **54/54** (nowy `tests/test_event_dispatcher.cpp`: brak focus-steal, hover po dragu, drag poza widget, capture lost bez podwójnego callbacku, menu z klawiatury, własne menu TextInput); `./nob examples` → **69/69**; `./nob release` zielone. Bez Xvfb (samo `SDL_VIDEODRIVER=dummy`) zostają 3 pre-existing porażki sterownika dummy (test_image, test_render_pixel alpha, C API system cursor) — identyczne jak w baseline.
- Zmienione pliki: src/event_dispatcher.{hpp,cpp} (nowe), src/focus_manager.{hpp,cpp} (nowe), src/gui.{hpp,cpp}, src/gui_manager.{hpp,cpp}, src/cursor.{hpp,cpp}, src/button.{hpp,cpp}, src/checkbox.{hpp,cpp}, src/radio_button.{hpp,cpp}, src/slider.{hpp,cpp}, src/range_slider.{hpp,cpp}, src/text_input.{hpp,cpp}, src/text_area.{hpp,cpp}, src/text_editable.{hpp,cpp}, src/string_grid.{hpp,cpp}, src/list_view.{hpp,cpp}, src/combobox.{hpp,cpp}, src/scroll_area.{hpp,cpp}, src/context_menu.{hpp,cpp}, src/panel.{hpp,cpp}, src/canvas.{hpp,cpp}, src/editor/preview_window.{hpp,cpp}, src/composite/modal_dialog.{hpp,cpp}, nob.c, tests/test_event_dispatcher.cpp (nowy), tests/test_context_menu.cpp, tests/test_gui_manager.cpp, tests/test_render_pixel.cpp, docs/release/patterns.md, docs/release/widgets/{Button,Checkbox,RadioButton,Slider,RangeSlider,TextInput,TextArea,StringGrid}.md
### Layout kotwic ustawianych po create + pending w eventach (2026-11-30)
- **Fix**: `GUIElement::setAnchor()` aplikuje kotwicę od razu. Top-level (nowa flaga `m_isTopLevel`, utrzymywana przez `addElement`/`addChild`/`detachElement`) jest pozycjonowany względem viewportu przez `updateLayout()`; dziecko przez `m_parent->layoutChildren()` (respektuje `DockLayout`/`StackLayout`). `GUIManager::drainPendingElements()` po przeniesieniu z `m_pendingElements` robi `updateLayout(m_windowWidth, m_windowHeight)` dla nowych top-leveli. Naprawia oba przypadki: `create<T>()` → `setAnchor()` bez resize oraz ekran tworzony w callbacku GUI (`ScreenManager::changeScreen` w `processEvent`) renderujący widgety w (0,0).
- Efekt: **53/53 testów** (nowe regresje w `test_anchor.cpp` i `test_screen_manager.cpp`; Xvfb), `nob release` zielone. Workaround w CivLin (`relayout_now` + odroczony `apply_pending_screen`) zweryfikowany niecommitowanym patchem na ścieżce mouse OK → New game jako zbędny.
- Zmienione pliki: src/gui.{hpp,cpp}, src/gui_manager.cpp, tests/test_anchor.cpp, tests/test_screen_manager.cpp

### Cache weak + cleanup/capture/clip dedupe (2026-11-22)
- **A. Cache lifetime**: `TextureManager` render/text cache zmienione na `weak_ptr` (widget jest holderem). Usunięte `CacheEntry`/LRU/budżet bajtów/`pruneUnused()`/`enforceByteBudget()`/`setByteBudget()`/`getBytesUsed()`/`kRenderCachePruneThreshold` i blok prune z `GUIManager::update()`. Path cache (assety) pozostaje strong. Nowy `TextureManager::TextLease` (move-only; dtor dropuje strong ref, potem `releaseTextCache`) + `acquireTextTexture()` (współdzielenie po tekście/fońcie/kolorze). `createTextureFromText` (oba overloady) jest **uncached**. `GUIElement` dostał `releaseCachedRenderTexture()`: `~GUIElement`, early-out i przejście shared→private zwalniają klucz; zmiana klucza najpierw acquiruje nową teksturę, potem drop/release starej. `~GUIManager` resetuje też `m_tooltipPanel` (nie jest w `m_elements`, a deklarowany przed `TextureManager` — inaczej UAF przy weak release). Trwałe holdery tekstu (TextInput, TextArea, StringGrid/ListView, MenuList, MenuPopup, MenuBar) trzymają lease per tekst; StringGrid przycina tekst `src_rect` zamiast clipa per komórka.
- **B. Cleanup**: `m_pendingDeletionCount` + `notifyDeletionPending()` (friend `GUIElement`); `cleanup()` early-return przy 0 i reset licznika po pełnym passie; `detachElement()` zdejmuje flagę i decrementuje. Diagnostyczny `getPendingDeletionCount()`.
- **C. Mouse capture**: `GUIElement::{captureMouse,releaseMouse,hasMouseCapture}`; `processEvent` zwalnia capture gdy owner `!isVisible() || !isEnabled()` (release idempotentny — brak podwójnego `onMouseCaptureLost`). Zmigrowane Button/Checkbox/Panel/Canvas/CanvasPanel/Slider/RangeSlider/TextInput/TextArea/StringGrid; `onMouseCaptureLost` zeruje stan dragu. RangeSlider: drag poza widgetem **kontynuuje** i clampuje (zmiana zachowania). Slider/StringGrid opuszczają pętlę DFS na motion — drag jest O(1).
- **D. Clip dedupe**: `GUIElement::render(renderer, clip)` nie przywraca już clipa bezwarunkowo; każda gałąź zmieniająca clip przywraca **stan wejściowy** (nie `parent_clip` — cached przodek nie ustawia clipa). Publiczny `render(renderer)` przywraca viewport; `GUIManager::render()` woła dwuargumentowy wariant dla top-leveli i robi jeden reset przed tooltipem/overlayami oraz przed kursorem. StringGrid: clip cell-area raz, tekst komórek przez `src_rect`, nagłówki poza cell-area, koniec = clip wejściowy.
- Efekt: **53/53 testów**, **69/69 przykładów**, `nob release` zielone. Bench (release, GL, 1280×800): `cleanup @4000` bez oznaczeń 82–100 µs → **~0.002 µs**; `update @4000` 11.9–13.6 µs → **~0.08 µs**; StringGrid 40×8 + 300 labeli `render+update` 8.76 ms → **182.7 µs vs 176.1 µs render** (bez prune'a i re-rasteryzacji); `clipChildren` on/off w renderze praktycznie bez różnicy (wcześniej ~35%); `slider_drag @4000` 42.8 µs/event → **3.76 µs/op** (reszta to DFS na down/up, motion już O(1)).
- Zmienione pliki: src/texture_manager.{hpp,cpp}, src/gui.{hpp,cpp}, src/gui_manager.{hpp,cpp}, src/text_input.{hpp,cpp}, src/text_area.{hpp,cpp}, src/string_grid.{hpp,cpp}, src/menu_list.{hpp,cpp}, src/menu_popup.{hpp,cpp}, src/menu_bar.{hpp,cpp}, src/slider.{hpp,cpp}, src/range_slider.{hpp,cpp}, src/button.{hpp,cpp}, src/checkbox.{hpp,cpp}, src/panel.cpp, src/canvas.{hpp,cpp}, src/editor/preview_window.{hpp,cpp}, tests/test_texture_manager.cpp, tests/test_render_cache.cpp, tests/test_gui_manager.cpp, tests/test_slider.cpp, tests/test_range_slider.cpp, tests/test_text_input.cpp, tests/test_text_area.cpp, tests/test_string_grid.cpp, tests/test_menu_bar.cpp, tests/test_render_pixel.cpp, docs/release/managers.md

### Image — cienki wrapper tekstury (2026-11-15)
- **Nowość**: `src/image.{hpp,cpp}` — `Image : GUIElement`, minimalny statyczny obrazek nad `TextureManager` (`setImage(path)`/`setImageFromMemory(data,size,key)`/`setImage(SharedTexture)`/`clearImage`, `hasImage/getTexture/getImagePath/getImageSize`, `sizeToImage`, `setNearestScaling`). `ScaleMode::{Fit (default), Stretch, Center, None}`; rysowanie przez wspólny cache, a `getRenderCacheKeySuffix()` miesza wskaźnik tekstury + tryb + próbkowanie, więc widgety dzielące teksturę/rozmiar reużywają jednej tekstury cache'u. Tło/obramowanie z `Style` (domyślnie przezroczyste), `supportsBevel=false`; `borderRadius` nie przycina tekstury.
- **Wpięcie**: `ComponentType::Image` (+toString/fromString), `WidgetFactory` (default `100x100`, `path`/`scaleMode`/`nearest` z propsów), `LayoutParser` (`{"type":"Image","path":...,"scaleMode":"Stretch","nearest":true}`), edytor (`PreviewWindow` czyta te same propsy), `nob.c` (`hpp_order` + `includes_to_remove`), style Image we wszystkich 4 presetach (transparentne). C API: `sdlgui_image_create/set_image/set_image_from_memory/clear/has_image/set_scale_mode/get_scale_mode/set_nearest/get_image_size/size_to_image` + `sdlgui_image_scale_mode_t`.
- Efekt: **53/53 testów** (nowy `tests/test_image.cpp`: stan pusty, cache ścieżek, missing path, SharedTexture, clear, sizeToImage, nearest, 4 tryby w teście pikselowym, fabryka; wpisy w `test_lifetime.cpp` i `tests/data/widgets.json` + `test_layout_parser.cpp`; case `test_sdl_gui_c_api.cpp`), **69/69 przykładów** (`examples/69_image.cpp`, smoke headless czysty), `nob release` zielone (symbole w `dist/libsdl_gui.a` i `dist/sdl_gui.h/.hpp`).
- Zmienione pliki: src/image.{hpp,cpp} (nowe), src/component_type.hpp, src/widget_factory.{hpp,cpp}, src/layout_parser.cpp, src/editor/preview_window.cpp, src/theme_presets.hpp, src/sdl_gui.h, src/sdl_gui_c_api.cpp, nob.c, tests/test_image.cpp (nowy), tests/test_lifetime.cpp, tests/test_layout_parser.cpp, tests/test_sdl_gui_c_api.cpp, tests/data/widgets.json, examples/69_image.cpp (nowy), docs/release/widgets/Image.md (nowy), docs/release/widgets/README.md, docs/release/c_api.md, docs/index.md

### Parity C API dla portu CivLin — P0+P1 (2026-11-03)
- **P0 (geometria/API)**: `GUIElement::{isEffectivelyVisible, getChildCount, getChild, findById, findByControlId, setControlId, getControlId}`; `GUIManager::requestFocus`/`collectFocusableElements` używają widoczności efektywnej (dziecko ukrytego rodzica nie łapie fokusu). C API: `sdlgui_rect_t`, `sdlgui_element_get_rect/get_absolute_rect/get_visible/is_shown/get_enabled/get_parent/get_child_count/get_child/find_by_id/request_focus`, `sdlgui_get_focused_element/focus_next/get_window_rect`, `set/get/find control id` (zakres 0..0xffff). `FontManager::getFontMetrics` + `sdlgui_measure_text/get_font_metrics` (wiele linii, pusty tekst bez TTF). `Label` z `TextHAlign/TextVAlign` i `setFontSize` (suffix cache rozszerzony; auto-size bez zmian) + `sdlgui_label_set_alignment/set_font_size`, `sdlgui_button_get_label_buf`. MenuBar: `commandId/hasCommandId`, `MenuItem::onChanged` → `MenuBar::refreshMenus()` (popup przelicza metryki), `setCommandIdHandler`, kolejność action→id→string, C API `add_item_id/set_on_command_id/set_text/get_text_buf/find_by_id`. Cursor: `setCursorSurface` (kopiuje piksele, surface caller-owned), `setSystemCursor`/`isSystemCursor`, powrót do overlay przy texture/surface.
- **P1 (dialogi/widżety)**: hooki `DrawPhase::{Before,Replace,After}` + `EventHook` w `GUIElement`; element z hookiem renderuje się direct do lokalnego targetu (callback: prawdziwy renderer, rect `{0,0,w,h}`, clip przodków w lokalnych współrzędnych; brak cache; rotacja ignorowana). `dispatchEventHook` wołany z każdego `handleEvent` (base, TextInput, TextArea, StringGrid, ListView, ModalDialog). `CustomControl : Panel` (direct, focusowalny). `ModalDialog::m_result/getResult/closeWithResult`; nowy `FormDialog : ModalDialog` (tytuł 30 px, rejestr control-id, `addWidget/addStatic/addButton/addEdit/addCustom`, item getters/setters, `end`, `on_command`, bez draggable). `MenuList : Panel` (overlay, tytuł, siatka row-major, disabled mask, preselekcja, cancel id, timer, on_select/on_tick/row callback, klawiatura/mysz). `TextEditable::maxLength` + `charFilter` (UTF-8, paste/setText), `TextInput::setOnKey/setCursorPos`. C API: `sdlgui_custom_control_create`, `element_set/clear_draw_hook(s)`, `set/clear_event_hook`, `notify_command`, `sdlgui_form_*`, `sdlgui_dialog_close_with_result`, `sdlgui_modal_run` (+`sdlgui_modal_options_t`), `sdlgui_menu_list_*`, `sdlgui_text_input_set_max_length/char_filter/on_key/cursor_pos/selection`. Typy: `ComponentType::{FormDialog,CustomControl,MenuList}` (bez WidgetFactory).
- **Poprawka życia**: `~GUIManager()` niszczy `m_elements` w ciele (przed zniszczeniem `TimerManager`/`AnimationManager`) — destruktory widgetów mogą bezpiecznie zatrzymywać timery (MenuList).
- Efekt: **44/52 testów** (8 niezmienionych porażek z powodu braku fixture'ów `assets/fonts/*.ttf`; nowy `test_sdl_gui_c_api` 66 cases / 698 asercji zielony), `nob examples` zielone, `nob release` zielone (C smoke + 16/16 przykładów C, w tym `13_geometry_ids`, `14_form_dialog`, `15_custom_control`, `16_menu_list`); symbole obecne w `dist/libsdl_gui.a/.so` i deklaracje w `dist/sdl_gui.h`.
- Zmienione pliki: src/gui.{hpp,cpp}, src/gui_manager.cpp, src/font_manager.{hpp,cpp}, src/label.{hpp,cpp}, src/menu_item.hpp, src/menu_bar.{hpp,cpp}, src/cursor.{hpp,cpp}, src/text_editable.{hpp,cpp}, src/text_input.{hpp,cpp}, src/text_area.cpp, src/string_grid.cpp, src/list_view.cpp, src/component_type.hpp, src/composite/modal_dialog.{hpp,cpp}, src/composite/form_dialog.{hpp,cpp} (nowe), src/custom_control.{hpp,cpp} (nowe), src/menu_list.{hpp,cpp} (nowe), src/sdl_gui.h, src/sdl_gui_c_api.cpp, nob.c, tests/test_sdl_gui_c_api.cpp, examples/c/13_geometry_ids.c, 14_form_dialog.c, 15_custom_control.c, 16_menu_list.c (nowe), docs/release/c_api.md, docs/release/widgets/{FormDialog,MenuList,CustomControl}.md (nowe), docs/release/widgets/README.md, docs/index.md

### MenuBar + MenuPopup — pasek menu w stylu Win32 (2026-10-20)
- **Nowość**: `src/menu_item.hpp` (model drzewa: `text` z mnemonikami `&`, `shortcut`, `command`, `action`, `enabled`, `separator`, `MenuCheck::{None,Check,Radio}`, `submenu` na `unique_ptr` — stabilne adresy węzłów; builder chain `addItem/addSubmenu/addSeparator/setShortcut/setChecked/setRadio/setEnabled/setCommand`), `src/menu_popup.{hpp,cpp}` (jedna rozwijana lista: kolumna checkmarków, skróty wyrównane do prawej, strzałki podmenu, separator etched, hover navy, disabled gray; własne rysowanie na cache, `canShareRenderCache=false`), `src/menu_bar.{hpp,cpp}` (tytuły + otwieranie, hover-switch, Alt+mnemonik, F10 menu mode, ←/→/↑/↓/Enter/Esc, skróty globalne, mnemoniki pozycji w otwartym menu, przywracanie fokusu).
- **Z-order bez mutacji w evencie**: popupy to top-level overlaye (`isOverlay`, `renderOverlay → render`) pre-tworzone przy dodaniu pierwszego dziecka węzła (hook `MenuItem::onItemAdded`), więc otwieranie menu nie robi `addElement` w trakcie iteracji `GUIManager::processEvent`. Popup odświeża metryki przy każdym otwarciu; podmenu odwraca się przy prawej krawędzi, popupy clampują się do okna.
- **GUIManager**: `setMenuBar()/getMenuBar()` (pierwszy dodany `MenuBar` — top-level lub dziecko layoutu — rejestruje się sam; ręcznie nadpisuje), globalny hook klawiszy przed routingiem fokusu (F10/Alt/mnemoniki/skróty, pomijany gdy aktywny overlay nie jest popupem menu), `getActiveOverlay()` publiczne, nowy wirtual `GUIElement::wantsFocusOutline()` (menu bierze fokus do nawigacji, ale nie rysuje niebieskiej ramki).
- **C API**: `sdlgui_menu_bar_create/add_menu/open_menu/close/clear/get_height/set_on_command` + `sdlgui_menu_item_add_item/add_submenu/add_separator/set_shortcut/set_enabled/set_check_type/set_checked/is_checked`; komendy zamiast per-pozycja callbacków (`sdlgui_menu_command_callback_t`, tekst ważny w trakcie callbacku); przykład `examples/c/12_menu_bar.c`.
- **Theme/Factory/Parser**: `ComponentType::{MenuBar,MenuPopup}`, style we wszystkich 4 presetach (Win95: face/white/navy + disabled gray), `WidgetFactory` (`MenuBar`, default 800×auto), JSON: `{"type":"MenuBar","menus":[{"text":"&File","items":[{"text":"…","shortcut":"Ctrl+S","command":"…","checked":true,"radio":true,"enabled":false,"separator":true,"items":[…]}]}]}` + `parseMenuItems()` i `MenuBar::setCommandHandler` dla `command`.
- **Po review (crash/UAF)**: `GUIManager` kolejkuje `addElement` wywołane w trakcie `processEvent` (`m_eventDepth` + `m_pendingElements`, drain po powrocie z pętli propagacji) — budowa menu z akcji nie invaliduje reverse-iteratorów `m_elements`; `MenuPopup::detachItems()` przed `clearMenus()`/dtorem zeruje wskaźnik modelu (popupy żyją do `cleanup()`); parser skrótów odrzuca `F>12` przed przepełnieniem `int`.
- Efekt: **52/52 testów** (nowy `tests/test_menu_bar.cpp`: model/mnemoniki/skróty, mysz, check/radio, podmenu + flip, klawiatura, Alt/F10/Ctrl+S, focus restore, command handler, deferred menu mutation, clearMenus detach, pixel test paska i popupu; `tests/test_layout_parser.cpp` + fixture `tests/data/menu.json`), **68/68 przykładów** (`examples/68_menu_bar.cpp` — Civilization-like: File/Options z checkami, Edit/Orders/... , content Panel pod paskiem), smoke headless czysty.
- Ograniczenia v1: brak ikon w pozycjach, brak przewijania długich menu, podmenu otwiera się natychmiast (bez delay), brak eksportera edytora dla drzewa menu, brak globalnego content-insetu (panel treści anchored pod paskiem).
- Zmienione pliki: src/menu_item.hpp (nowy), src/menu_popup.{hpp,cpp} (nowe), src/menu_bar.{hpp,cpp} (nowe), src/gui.{hpp,cpp}, src/gui_manager.{hpp,cpp}, src/component_type.hpp, src/theme_presets.hpp, src/widget_factory.cpp, src/layout_parser.{hpp,cpp}, nob.c, tests/test_menu_bar.cpp (nowy), tests/test_layout_parser.cpp, tests/data/menu.json (nowy), examples/68_menu_bar.cpp (nowy), examples/c/12_menu_bar.c (nowy), docs/release/widgets/MenuBar.md (nowy), docs/release/widgets/README.md, docs/index.md, docs/release/c_api.md, src/sdl_gui.h, src/sdl_gui_c_api.cpp, tests/test_sdl_gui_c_api.cpp

### nob_win.c — build pod Windows na llvm-mingw (2026-10-14)
- **Co**: nowy `nob_win.c` (port `nob.c`: te same targety `examples/test/bench/release/non_unity/clean`) na toolchainu llvm-mingw (clang + sysroot + libc++ w jednym zipie, bez VS/MSYS2): brak modułów (klasyczne includy przez `_WIN32` w `std.hpp`), brak sanitizerów/`-march`/`-flto` w v1, toolchain wykrywany z `%LLVM_MINGW%` → `vendor/llvm-mingw/` → PATH (`x86_64-w64-mingw32-clang++`, fail-fast przez `--version`), flagi SDL z auto-detekcji układu mingw `vendor/win64/*/<triple>/{include,lib,bin}` (`-I/-L`, link `-lSDL3... -lwinmm -limm32 -lversion -lsetupapi`, bez `pkg-config`), wyjścia `.obj/.exe`, `dist/sdl_gui_static.lib` (llvm-ar) + `dist/sdl_gui.dll` z jawnym `--out-implib dist/sdl_gui.lib`, DLL kopiowane obok exe, testy bez wrappera `env` (`SDL_GUI_HIDDEN` przez `SetEnvironmentVariableA`), `rm -rf/cp/mkdir -p` zastąpione `rm_rf_win()` + API `nob.h`, NEED_MIXER/SQLITE jako skip (nie fatal). Nowy `tools/install_win_deps.ps1` (GitHub API latest → llvm-mingw `ucrt-x86_64` do `vendor/llvm-mingw/` + `*-devel-*-mingw.zip` do `vendor/win64/`, zastępuje martwy skrypt SDL2; VS Build Tools niepotrzebne). Budowa toola: `vendor/llvm-mingw/bin/x86_64-w64-mingw32-clang.exe -o nob_win.exe nob_win.c` (bez `NOB_GO_REBUILD_URSELF`, bo woła nieistniejący `cc`).
- Efekt: **zweryfikowany na tej maszynie — `nob_win.exe test` 50/50, `examples` 61/61 (+6 skipów na brakujące opt-dependencje), `release` zielone** (dist: `sdl_gui_static.lib`, `sdl_gui.dll` + import `sdl_gui.lib`, `sdl_gui.hpp/h`, docs, skill; smoke standalone + C API + 10 przykładów C). Po drodze naprawione: (1) brak `EXAMPLES_DIR`/fwd-decl `rm_rf_win`/ogon pliku po uciętym zapisie, (2) `discover_toolchain`: `candidates[0]==NULL` kończył pętlę gdy brak `%LLVM_MINGW%`, (3) llvm-mingw linkuje libc++/libunwind dynamicznie — `collect_toolchain_dlls()` kopiuje je obok exe (bez nich `0xC0000139` w starcie), (4) brak 2 wpisów w `includes_to_remove` (`radio_button`, `range_slider` → podwójne definicje w `dist/sdl_gui.hpp`), (5) generator nagłówka nie znosił CRLF (`#else`/`#endif` ze `\r` nie matchowały `strcmp` — ten sam latentny bug jest w `nob.c`), (6) fala serialna w runnerze: `test_text_area/_input/_editable` dzielą globalny schowek systemowy, pod `jobs=16` `Set("")` jednego procesu lądował w paście drugiego (`"HNEWo"`→`"Ho"`; flake też na Linuksie). Poprawki w testach (winne na obu platformach): `test_modal_dialog.cpp` porównuje `fs::path` zamiast stringów (`/` vs `\`), nowy `readbackPixel()` w `test_helper.hpp` przez `SDL_ReadSurfacePixel` (readback D3D11 to BGRA, OpenGL RGBA — surowe `p[0..3]` kłamało we wszystkich testach pikselowych; renderowanie było poprawne).
- **Uwaga o fixture'ach**: suita wymaga nietrackowanych plików `assets/fonts/{font,DejaVuSans,DejaVuSansMono}.ttf` (+ `button_bg.png` dla przykładu 32) — w tym checkoucie ich nie było, do walidacji podłożono lokalnie (gitignored) prawdziwe DejaVu 2.37 + systemowy Arial jako `font.ttf`. Do decyzji: zvendorować font testowy do repo albo udokumentować. `button_bg.png` nadal brak → przykład 32 skipuje się zgodnie z projektem.
- Zmienione pliki: nob_win.c (nowy), tools/install_win_deps.ps1 (nowy), tests/test_helper.hpp, tests/test_render_pixel.cpp, tests/test_world_view.cpp, tests/test_modal_dialog.cpp

Starsza historia zmian: [CHANGELOG.md](CHANGELOG.md).

---

## Zasady utrzymania pliku

Po każdej **znaczącej** zmianie (nowa funkcjonalność, optymalizacja, istotny bugfix, refactor) zaktualizuj sekcję „Bieżący stan i ostatnie zmiany". Wpis powinien być zwięzły i zawierać: datę, co zmieniono, efekt (testy/examples), listę zmienionych plików.

**Nie aktualizuj** przy zmianach kosmetycznych (formatowanie, nazwy zmiennych bez zmiany logiki) ani tymczasowych branchach eksperymentalnych.

**Nie commituj sam** — agent nigdy nie woła `git commit` z własnej inicjatywy. Zmiany zostają w working tree do decyzji użytkownika; commit tylko na wyraźną prośbę.

Jeśli zmieniono architekturę (nowy wzorzec, nowy menedżer, nowa warstwa abstrakcji), zaktualizuj również odpowiednie sekcje powyżej.
