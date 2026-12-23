# Debloat pass po commicie e1df758

## Cel i zakres

Cel: usunąć zdublowane mechanizmy i nadmiarowe API wprowadzone w `e1df758` (`feat(core): add Canvas2D, ListDialog, modal/pointer/relayout systems`), komponując istniejące elementy zamiast utrzymywać równoległe systemy.

Ustalenia:
- Nowe publiczne API z tego commita **można upraszczać/usuwać** (C++, C API, docs, testy, przykłady) — potwierdzone przez użytkownika.
- Starsze publiczne API (sprzed commita) zostaje kompatybilne; wyjątkiem są tylko wewnętrzne zmiany, jeśli testy i dokumentacja zostaną zaktualizowane.
- Zachowujemy wszystkie testowane zachowania funkcji: kolejność hover enter/leave, focus trap i zapisywanie fokusu modalności, key handling Enter/Esc, wrapping, sort/metadata StringGrid, pixel testy Canvas2D/dialogów/Theme, C API i przykładów.
- Nie zmieniamy niepowiązanych widgetów ani nie robimy osobnego refaktoru stylów/theme ponad to, co wynika z usuwanych duplikatów.

## Kolejność prac

### 1. Pointer / gesty / hover / kursor

Pliki: `src/gui.hpp`, `src/gui.cpp`, `src/event_dispatcher.hpp`, `src/event_dispatcher.cpp`, `src/gui_manager.hpp`, `src/gui_manager.cpp`, `src/button.cpp`, `src/button.hpp`, testy `test_pointer_events`, `test_modal_core`, `test_world_view`.

- Usunąć równoległy system drag callbacków: `setOnDragStart/Move/End`, pola `PointerCallbacks::onDrag*`, `m_pointerDragOwner`, `m_lastDragEvent`, `startPointerDrag/finishPointerDrag/cancelPointerDrag/findDragTarget/pointerDragActive`, `hasAnyDragCallback`, odpowiedniki C API `sdlgui_element_set_on_drag_*` i sekcje testów/docs. Zostaje jeden mechanizm dragu: istniejący `PointerCapture` + `onDragMove()` + `onMouseCaptureLost()`. `WorldView` ma nadal własny pan na pointer down/move/up + capture (bez trzeciego systemu).
- Pointer callbacks sprowadzić do jednego kontenera: `enum class PointerCallbackKind` + `std::array<PointerCallback, N>` w prywatnym bloku (alokowanym tylko gdy ustawiono callback). Usunąć publiczne gettery `getOnPointer*`, `getOnWheel`, `getOnHover*` i `hasOn*` (używane wyłącznie wewnętrznie), zostawić tylko settery dla 6 callbacków: down/up/move/wheel/hoverEnter/hoverLeave. `EventDispatcher` dostaje prywatny dostęp przez `friend`. Usunąć aliasy typów `PointerEventType`, `CursorShapeType` i zagnieżdżone aliasy w `GUIElement`.
- Hover callbacki przenieść do `EventDispatcher` jako jedno źródło prawdy: `std::vector<ElementHandle> m_hoveredElements`; przy każdym zdarzeniu myszy wylicz łańcuch hover z jednego hit-testu (z uwzględnieniem modalności i `isInteractive()`), wyślij leaves najgłębiej, potem enters najgłębiej. Usunąć `GUIElement::m_pointerHovered`, `isPointerHovered`, `updatePointerHover`, `m_pointerHoverElements`, `register/unregisterPointerHoverElement`, `clearPointerHoverRecursive` oraz duplikujące `clearHoverStateRecursive`/`clearHoverStateSilently`; zostaje jeden pomocnik czyszczący legacy `m_isHovered`/tooltip. `setVisible(false)`, `setEnabled(false)`, `markForDeletion()` i destruktor elementu wywołują odświeżenie hoveru (natychmiastowe leave), a aktywacja modala czyści hover pointerów bez callbacków. Zachować testowane: enter child-before-parent, leave dziecka przed rodzicem, natychmiastowy leave po hide/disable/delete, brak podwójnego leave po cleanup.
- Ujednolicić hit-test i cursor shape: dodać jeden prywatny helper `hitElementAt(x, y, modal)` / odpowiednik w `GUIManager`; `EventDispatcher` liczy z niego hover, cursor shape i routing zamiast osobnego `getCursorShapeAt()` z drugim przejściem drzewa. `GUIManager::getCursorShapeAt` zostaje jako publiczne query z tym samym helperem.
- Zastąpić `isPointerInputEligible()` jedną predykacją (np. `isInteractive()`) sprawdzającą łańcuch `visible && enabled && !marked`; użyć jej w dispatchu, hoverze, cursor shape, `Button::performClick()` i `findRoleButton()` (usunąć ręczne pętle sprawdzeń).

### 2. Modalność i fokus

Pliki: `src/focus_manager.{hpp,cpp}`, `src/gui_manager.{hpp,cpp}`, `src/event_dispatcher.cpp`, `src/composite/modal_dialog.{hpp,cpp}`, `src/composite/list_dialog.cpp`, `src/context_menu.cpp`.

- Usunąć równoległy stos `GUIManager::m_modalScopes` (`ModalScope`, `notifyModalActivated/Closed/Destroyed`, `removeModalScope`, `hasModalScope`, `restoreModalFocus`, `pruneModalScopes`). Rozszerzyć istniejący `FocusManager` o scope'y oznaczone właścicielem (`owner` handle + zapisany fokus): `pushScope(owner)`, `popScopeFor(owner, restore)`, `pruneScopes()`. `ContextMenu` i `ModalDialog` korzystają z tego samego mechanizmu. Politykę przywracania (żywy, focusowalny, widoczny, włączony; inaczej wyczyść) przenieść do `FocusManager`. `GUIManager` wykonuje tylko efekty aktywacji modala (zwolnienie cudzego capture, wyczyszczenie hoveru, fokus na pierwszym focusowalnym dziecku).
- Scalić trzy implementacje zbierania focusowalnych elementów: `firstFocusableDescendant`, `collectFocusableDescendants` i lambdę w `collectFocusableElements` w jeden helper `collectFocusableSubtree(root, includeRoot, out)`. Zachować brak duplikatu roota modala w Tab trap.
- W `EventDispatcher` zastąpić powtarzane `modal ? modal->findElementAt(...) : hitTest(...)` i sprawdzanie poddrzewa jednym helperem `targetElementAt(x, y, modal)`; dotyczy pointer bubbling, wheel, context menu, klawiatury i polityki fokusu. Zachować dotychczasowe blokowanie tła i routingu klawiszy.
- `ListDialog`: usunąć `escapeHook` i `setEventHook` na trzech dzieciach (Esc/Enter obsługuje już `ModalDialog::handleModalKey` + dispatcher), usunąć podwójne ustawianie fokusu (`setKeyboardFocus` w konstruktorze i `create` — aktywacja modala ustawia pierwszy focusowalny element); zostawić wyłączenie fokusu wewnętrznych scrollbarów ListView. Ustawić role Default/Cancel na OK/Cancel, żeby korzystały z jednej ścieżki `performClick`.

### 3. Automatyczny relayout

Pliki: `src/gui.{hpp,cpp}`, `src/gui_manager.{hpp,cpp}`, `tests/test_relayout.cpp`.

- Usunąć write-only stan `m_layoutDirty` oraz `clearLayoutDirtyRecursive()` (nigdzie nie jest odczytywany poza czyszczeniem). `invalidateLayout()` ma tylko znaleźć root i zgłosić go do kolejki top-level; bez pętli po przodkach.
- Uprościć `layoutChildren()` i `setSize()` po usunięciu `m_layoutDirty`; zostawić pojedynczy guard reentrancy (albo RAII) i kolejkę dirty top-leveli. Utrzymać cap liczby przejść w `flushLayout()` i semantykę „layout z callbacku jest odroczony”.
- Scalić wspólną logikę `flushLayout()` / `relayoutNow()` (jedna funkcja wykonująca pass dla podanych top-leveli); usunąć duplikaty pętli po `m_elements`/`m_pendingElements`. Zachować generacyjne handle, więc zniszczony/detachowany top-level jest bezpiecznie pomijany.

### 4. Tekst, pomiar i dialogi

Pliki: `src/label.{hpp,cpp}`, `src/text_area.{hpp,cpp}`, nowy wewnętrzny helper np. `src/text_layout.{hpp,cpp}`, `src/composite/{dialog_box,message_box,form_dialog,file_dialog,color_dialog}.{hpp,cpp}`, `src/gui.{hpp,cpp}`, `src/theme_presets.hpp`.

- Wydzielić wspólny text layout z `Label` i `TextArea`: dzielenie akapitów (CRLF), greedy word wrap, hard-break długich słów i pomiar szerokości. `Label::computeMetrics()/getPreferredSize()/recalculateSize()` oraz `TextArea::recalculateLines()` mają używać jednego helpera zamiast trzech kopii algorytmu (Label ma własną kopię, TextArea ma dodatkowo zdublowany blok hard-break dla dwóch gałęzi). Zachować testowe zachowania zawijania; jeśli różnice (taby, trailing spaces) są nieistotne, ujednolicić je i zaktualizować testy.
- Wydzielić wspólne rozwiązywanie fontu ze stylu (`resolveFont`/`resolveEffectiveFont` używane przez Label, TextArea, Canvas2D text i FormDialog title); usunąć podwójne cache/fallbacki fontu w TextArea tam, gdzie wystarczy wspólny resolver.
- `MessageBox`: usunąć `calculateWidth/calculateHeight` i tworzenie tymczasowego `Label`-probe. Rozszerzyć `DialogBox::autoSize()` (lub `getPreferredSize`) o opcjonalne min/max szerokości i wysokości, a `MessageBox` ma tworzyć dialog i wołać auto-size z dotychczasowymi limitami (info/error/warning/custom/question). Usunąć aliasy `DialogBox::fitToContent`, `setPadding` (zostawić `autoSize`, `setPaddings`) oraz `FormDialog::setDefaultButtonId/setCancelButtonId/autoLayoutButtons`; zaktualizować testy/docs.
- Usunąć dokładnie zdublowany kod paska tytułu: `scaleChannel/shadeColor/dialogBoxTitleFill/dialogBoxTitleLine/drawDialogBoxTitleBar` w `dialog_box.cpp` i bliźniacze `form*` w `form_dialog.cpp` + stary hardcoded `drawTitleBar` z `gui.hpp`. Jeden helper rysujący pasek z `Style` (fillColor/borderColor) używany przez DialogBox i FormDialog; zdecydować spójnie dla FileDialog/ColorDialog/ListDialog: albo wszystkie korzystają z helpera (wtedy `fillColor`/`textColor` z theme presetów faktycznie działają), albo usunąć nieużywane pola z ich stylów. Uprościć `DialogBox::syncTitleLabelStyle` (jeden cache ostatnio ustawionego koloru zamiast flagi + wielokrotnego porównywania).
- `FormDialog`: wydzielić helper zmiany roli Default/Cancel (dziś `setDefaultButton` i `setCancelButton` duplikują czyszczenie starej roli); w `addButtonRow` nie ustawiać wstępnych pozycji przycisków, skoro `layoutButtonRow` od razu je nadpisuje.

### 5. StringGrid / ListView / ListDialog — jeden model danych

Pliki: `src/string_grid.{hpp,cpp}`, `src/list_view.{hpp,cpp}`, `src/composite/list_dialog.{hpp,cpp}`, `src/widget_factory.{hpp,cpp}`, `src/layout_parser.cpp`.

- Zastąpić równoległe tablice `m_data`, `m_rowMetadata`, `m_cellMetadata`, `m_cellTextures` jednym rekordem wiersza (`struct Row { std::vector<std::string> cells; RowMetadata meta; std::vector<CellMetadata> cellMeta; std::vector<TextManager::TextLease> textures; }` lub równoważnym). Dzięki temu `setRows/setRow/insertRow/removeRow/sortByColumn/resize` przenoszą cały wiersz atomowo; usunąć ręczne resize’y, `resetRowCellTextures` i ręczne przebudowy tablic w sortowaniu. Metadata wiersza/komórki i tekstury muszą zostać w jednym rekordzie.
- `RowMetadata::selected/current` to stan pochodny od zaznaczenia gridu, a nie dane wiersza. Usunąć zapisywanie ich w każdym wierszu (`updateSelectionMetadata()` i pętle O(n) przy każdej zmianie zaznaczenia). `isRowSelected/isRowCurrent` liczyć z `m_selectedCell`/zakresu zaznaczenia, a `getRowMetadata` (i C API) wypełniać te pola przy odczycie. `setRowSelected/setCurrentRow` delegują do istniejącego API zaznaczenia. Pola w strukturach zostają jako wejście/wyjście dla parsera/C API.
- Ujednolicić powiadamianie o zaznaczeniu: jeden prywatny `emitSelectionChanged(range, rowId)` (plus ścieżka clear) wołający bazowe callbacki i wirtualny hook dokładnie raz. Zastąpić nim ręczne, niespójne wywołania w `setSelectedCell`, `setSelectionRange`, `removeRow`, `onDragMove`, `clearSelection`.
- `ListView`: usunąć nowe callbacki `setOnRowSelectionChange*` oraz override `onSelectionDidChange`, jeśli `ListDialog` używa bazowego callbacku zaznaczenia (ma już indeks wiersza i własne id); dla istniejących `*WithId` zostawić jedną wewnętrzną ścieżkę dispatchu zamiast kopiowania w kilku miejscach.
- `ListDialog`: usunąć lustrzany stan `m_items` względem ListView oraz `m_syncingSelection`/`syncCurrentFlags`/mutowanie `current`. Źródłem prawdy ma być ListView (tekst, id, enabled, zaznaczenie); `ListDialogItem` służy do wejścia/wyjścia (`getItems()` może zwracać wektor po wartości z wyliczonym `current`, dopuszczalna zmiana sygnatury). `setItems/addItem/clearItems/setSelectedId/getSelected*` budują/odczytują dane z ListView, a `confirmSelection/activateRow` biorą id/enabled z metadanych wiersza. Wspólny helper konwersji `ListItemSpec/RowMetadata → ListView::Item` używany przez ListDialog i WidgetFactory.
- `widget_factory.hpp/cpp` + `layout_parser.cpp`: zamiast trzech kopii pól metadata (`WidgetListItemSpec`, `WidgetGridRowSpec`, parsing w trzech gałęziach) wydzielić wspólny `WidgetRowMeta` (lub użyć istniejącego `RowMetadata`) i jeden parser metadata wiersza. `WidgetFactory` ma jedną funkcję konwersji specyfikacji wiersza do `RowMetadata`/`GridRow`/`ListView::Item`; Armenia obecne ręczne mapowanie pól w 3 miejscach.

### 6. Canvas2D, WorldView, TextArea — wspólne helpery zamiast kopii

Pliki: `src/canvas2d.{hpp,cpp}`, `src/view_transform.hpp`, `src/world_view.{hpp,cpp}`, `src/text_area.{hpp,cpp}`, `src/gui.cpp/hpp`, `src/sdl_rect_helpers.hpp` (lub nowy mały `render_helpers.hpp`).

- `Canvas2D`: usunąć aliasy `setOnRebuild`, `invalidateCommands` (zostają `setOnPaint`, `markCommandsDirty`); usunąć zbędne podwójne ustawianie `m_commandsDirty`/ręczny `m_inPaintCallback` na rzecz RAII. Zamiast własnego `drawChrome` + `styleWithOpacity` + duplikatu `ScopedTextureAlpha`, `opacityToAlpha`, `withOpacity` użyć wspólnych helperów renderujących: `ScopedTextureAlpha` (dziś prywatny w `gui.cpp` i skopiowany w `canvas2d.cpp`), `ScopedRenderClip` (Canvas2D, StringGrid hook, TextArea scrollbar), opcjonalnie `ScopedBlendMode` (Canvas2D, ModalDialog scrim), oraz wspólnej funkcji rysującej chrome elementu (`drawBackgroundAndBorder` z parametrem opacity / wspólny helper) używanej przez `Panel`/`GUIElement` i Canvas2D. Zachować pixel testy opacity/chrome.
- Transformy: zostawić publiczny `ViewTransform` (3 pola, kompatybilny z testami/C API), ale usunąć nieużywane metody (`compose`, `inverted`, `apply`, `inverse`, `isIdentity`) z API/docs/testów. Wewnętrznie jedna implementacja transformu 2D (`Transform2D` z scaleX/scaleY albo `CanvasTransform` jako jedyny typ) używana przez stos Canvas2D; `ViewTransform` tylko konwertuje się do niej. Usunąć duplikację `apply/compose` między `CanvasTransform` i `ViewTransform`.
- `ViewTransform::sameValue`/porównania i ręczne zapamiętywanie `oldCamX/oldCamY/oldZoom` w każdym setterze `WorldView` zastąpić jednym `commitViewChange()` porównującym bieżący stan z ostatnio zastosowanym (ostatnia transformacja lub ostatnie wartości), który clampuje, synchronizuje canvas i woła `notifyCameraChanged` raz. `layoutChildren` ma wołać tę samą ścieżkę. Usunąć duplikat `configureCanvasContent`/`syncCanvasContent`/`applyCamera` (jeden `syncCanvasContent`), a `makeTransparent` i `makeCanvasTransparent` scalić w jeden helper czyszczący style.
- `TextArea`: zastąpić parę booli `m_scrollbar_enabled`/`m_scrollbar_forced` jednym enumem trybu (`Auto/Always/Hidden`; setter bool mapuje na Always/Hidden, zachowując testy). Usunąć `m_locked_hovered` — używać jednego stanu hover/pozycji myszy, a w trybie locked nie rysować hovera/careta. Wydzielić wyliczanie geometrii paska (range, track, thumb, mapowanie Y↔offset) do jednego prywatnego helpera używanego przez gettery, rysowanie i drag; usunąć nieużywany parametr `lineHeight` z `drawScrollbar`. Opcjonalnie: menu read-only (Copy/Select All) zamiast duplikować konstrukcję menu w `TextArea::requestContextMenu` wydzielić do `TextEditable` jako wspólny helper.

### 7. C API, build, dokumentacja

Pliki: `src/sdl_gui.h`, `src/sdl_gui_c_api.cpp`, `nob.c`, `nob_win.c`, docs/skills/testy.

- Usunąć z C API symbole odpowiadające usuniętym duplikatom (drag callbacki, aliasy `sdlgui_choice_dialog_create` -> zostaje `sdlgui_list_dialog_create`, `sdlgui_canvas2d_set_on_rebuild`, ewentualne aliasy z pkt 4). Wewnętrznie zastąpić nowe `checked_grid/list/canvas2d/world_view/list_dialog/modal_dialog` istniejącym szablonem `checked_elem<T>` (lub jednym helperem); tam gdzie funkcje ListView są cienkimi aliasami API gridu, delegować do wspólnej funkcji zamiast kopiować logikę.
- Zaktualizować `src/sdl_gui.h` i testy C API; sprawdzić, że lista symboli w docs nie zawiera usuniętych funkcji. Przy dodawaniu/usuwaniu publicznych nagłówków zaktualizować `hpp_order`/`includes_to_remove` w `nob.c` **oraz** `nob_win.c` (obecnie `nob_win.c` jest już niezsynchronizowany z nowymi nagłówkami — przy okazji uzupełnić brakujące wpisy, jeśli buildu Windows ma zostać utrzymany).
- Zaktualizować dokumentację/skille wskazujące usunięte API i przykłady (`docs/release/{core,resources,composites,layouts,c_api,patterns}.md`, `docs/release/widgets/{Canvas2D,ListDialog,FormDialog,StringGrid,ListView,WorldView,TextArea,Label}.md`, `skills/sdl-gui/**`, `examples/70_canvas2d_shapes.cpp`/`71_list_dialog.cpp`/`72_world_zoom.cpp` jeśli korzystają z usuwanych aliasów). Po zakończeniu dopisać wpis w `AGENTS.md` „Bieżący stan i ostatnie zmiany” (bez commita).

## Kontrakty do zachowania (ryzyka)

- Hover: kolejność enter/leave (najgłębiej pierwszy), brak duplikatów, natychmiastowy leave na hide/disable/delete, cisza callbacków tła przy aktywnym modalu, brak pożaru callbacków podczas niszczenia managera.
- Modal: zapis/przywracanie fokusu przy close/hide/detach/destroy, zagnieżdżone modale i podwójny close bez podwójnego popu; Tab trap tylko w poddrzewie; Enter/Esc role Default/Cancel z pierwszeństwem fokusa dziecka; blokada tła i menu.
- Layout: znikanie/pojawianie dzieci w Stack/Dock, zmiana rozmiaru dziecka, reentrancja i oscylacja layoutu kończąca się w ograniczonej liczbie przejść; brak `use-after-free` na dirty handle.
- StringGrid/ListView: metadata przesuwa się z wierszami przy sort/insert/remove, disabled rows pomijane w nawigacji/typieaheadzie, zaznaczenie i callbacki spójne, ListDialog nie gubi zaznaczenia po odświeżeniu listy.
- Pixel testy: Canvas2D (clip, transform, opacity, chrome, ViewTransform), DialogBox/FormDialog theme (fillColor/textColor/padding/autoSize), WorldView (zoom/pan/Canvas2D content), TextArea scrollbar.
- Wrapping: zachować łamanie długich słów, CRLF, puste linie, taby/trailing spaces zgodnie z istniejącymi testami Label/TextArea.

## Walidacja

Po każdym etapie uruchomić celowane testy, a na końcu pełny zestaw:

```bash
xvfb-run -a env SDL_AUDIODRIVER=dummy ./nob test
./nob test test_pointer_events
./nob test test_modal_core
./nob test test_list_dialog
./nob test test_string_grid
./nob test test_list_view
./nob test test_label
./nob test test_text_area
./nob test test_canvas2d
./nob test test_world_view
./nob test test_dialog_theme
./nob test test_relayout
./nob test test_sdl_gui_c_api
./nob examples
./nob release
./nob non_unity
```

Dodatkowo: `rg` bez trafień usuniętych symboli/aliasów w `src`, `docs`, `skills`, `tests`, `examples`; smoke C API i przykładów C (17 przykładów); jeśli dostępny verifier/windows toolchain — sprawdzić `nob_win.c` po synchronizacji nagłówków.
