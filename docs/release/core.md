# Core — fundamenty biblioteki

Ten dokument opisuje warstwę bazową, na której opierają się wszystkie widgety.
Po przeczytaniu go będziesz w stanie zrozumieć dokumentację każdego widgetu
(w `widgets/`), bo wszystkie dziedziczą po `GUIElement` i żyją w `GUIManager`.

## GUIElement

`GUIElement` jest abstrakcyjną bazą wszystkich widgetów. Zapewnia: pozycję
i rozmiar, hierarchię rodzic–dziecko, style per stan, tooltipy, anchor
(responsywny layout), rotację, fokus klawiatury i cykl życia (usuwanie).

### Pozycja i rozmiar

Pozycja i rozmiar elementu są dostępne jako **publiczne pola**:

```cpp
int m_x, m_y;           // pozycja (względem rodzica lub okna dla elementów top-level)
int m_width, m_height;  // rozmiar
bool m_enabled = true;  // czy element reaguje na zdarzenia
bool m_visible = true;  // czy element jest rysowany
```

Oraz przez metody:

| Metoda | Opis |
|--------|------|
| `int getX() const` / `int getY() const` | Pozycja względna (względem rodzica) |
| `int getWidth() const` / `int getHeight() const` | Rozmiar |
| `void getSize(int& width, int& height) const` | Rozmiar przez referencje |
| `void setPosition(int x, int y)` | Ustawia pozycję (względem rodzica) |
| `void setSize(int width, int height)` | Ustawia rozmiar |
| `SDL_Point getAbsolutePosition() const` | Pozycja absolutna w oknie (suma pozycji rodziców; cache'owana) |
| `SDL_Point getRelativePosition() const` | Pozycja względna `{m_x, m_y}` |
| `SDL_Point toLocalCoords(int globalX, int globalY) const` | Konwersja współrzędnych okna na lokalne |
| `virtual bool contains(int x, int y) const` / `bool contains(float x, float y) const` | Czy punkt (okno) leży wewnątrz elementu |

### Hierarchia

Każdy element może mieć dzieci — ich współrzędne są **względem rodzica**,
a renderowanie jest przycinane do obszaru rodzica.

```cpp
GUIElement* addChild(std::unique_ptr<GUIElement> child);  // zwraca surowy wskaźnik dziecka
void clearChildren();
GUIElement* getParent() const;
const std::vector<std::unique_ptr<GUIElement>>& getChildren() const;
size_t countDescendants() const;
GUIElement* findElementAt(int x, int y);   // najgłębszy element pod punktem (okno)
```

Wzorce tworzenia dzieci — patrz [patterns.md](patterns.md).

### Style per stan

Każdy element ma cztery stany wizualne (`ElementState`) i dla każdego z nich
osobny styl. Style ustawia się setterami (wygodnie) lub przez `Style`
(bezpośrednio):

| Metoda | Opis |
|--------|------|
| `void setStyle(ElementState state, Style style)` | Ustawia cały styl dla stanu |
| `void setBackgroundColor(ElementState state, SDL_Color color)` | Kolor tła |
| `void setTextColor(ElementState state, SDL_Color color)` | Kolor tekstu |
| `void setTexture(ElementState state, SharedTexture texture)` | Tekstura tła |
| `void setBorder(ElementState state, SDL_Color color, int width)` | Obramowanie |
| `void setBorderRadius(ElementState state, int radius)` | Zaokrąglenie rogów (0 = ostre) |

Efektywny styl elementu wyliczany jest kaskadowo (przez publiczne
`getComposedStyle(state)`):

1. styl lokalny dla stanu (`m_localStyles[state]`),
2. motyw dla typu widgetu i stanu (`Theme`),
3. motyw dla typu widgetu i stanu `Normal`,
4. styl domyślny motywu.

Dzięki `std::optional` w `Style` niezdefiniowane pole jest dziedziczone z niższej
warstwy kaskady.

### Stany

```cpp
void setState(ElementState newState);
ElementState getState() const;
```

`ElementState` to `Normal`, `Hover`, `Pressed`, `Disabled`. Stan zmienia się
automatycznie (hover, kliknięcie, wyłączenie), ale można go też ustawić ręcznie.
Zmiana stanu ponownie składa style i oznacza element jako brudny.

### Tooltip

```cpp
void setTooltip(const std::string& text);
```

Tooltip pojawia się po najechaniu kursorem (wymaga `GUIManager::update()`
w pętli zdarzeń).

### ID

```cpp
void setID(std::string_view id);
std::string_view getID() const;
```

Identyfikator do identyfikacji elementów w hierarchii (np. przy parsowaniu
layoutów); nie ma wpływu na renderowanie.

```cpp
void setControlId(int id);   int getControlId() const;   // Win16 dialog id; -1 = brak (C API waliduje 0..0xffff)
GUIElement* findById(std::string_view id) const;          // DFS, też ten element; nullptr gdy brak
GUIElement* findByControlId(int control_id) const;        // DFS po control id
bool isEffectivelyVisible() const;   // m_visible AND wszyscy przodkowie widoczni
size_t getChildCount() const;  GUIElement* getChild(size_t index) const;
```

`findById`/`findByControlId` przeszukują poddrzewo tego elementu
(włącznie z nim). `isEffectivelyVisible()` używają fokus i kryteria
eligibility — dziecko ukrytego rodzica nie łapie fokusu.

### Hooki draw/event i komendy

```cpp
void setDrawHook(DrawPhase phase, DrawHook::Callback callback, void* userdata = nullptr);
void clearDrawHooks();  bool hasDrawHooks() const;
void setEventHook(EventHook::Callback callback, void* userdata = nullptr);
void clearEventHook();
void notifyCommand(int command_id);   // do najbliższego przodka FormDialog (no-op poza formem)
```

`DrawPhase::{Before,Replace,After}` + `EventHook` (`bool(SDL_Event, local_x,
local_y, userdata)`, `true` konsumuje) — owner-draw bez podklasy: element
z draw-hookiem renderuje się direct do lokalnego targetu (`{0,0,w,h}`,
clip przodków w lokalnych współrzędnych, rotacja ignorowana, brak cache).
Hooki to podstawa `CustomControl` — patrz [widgets/CustomControl.md](widgets/CustomControl.md).

### Modalność, overlaye i role dialogowe

```cpp
virtual bool isOverlay() const;   // warstwa renderowania (menu, dialogi, edytor siatki)
virtual bool isModal() const;     // blokuje interakcję poza swoim poddrzewem
enum class DialogButtonRole : uint8_t { None = 0, Default, Cancel };
void setDialogButtonRole(DialogButtonRole role);
DialogButtonRole getDialogButtonRole() const;
```

- `isOverlay()` decyduje wyłącznie o warstwie rysowania: overlaye są rysowane
  w osobnym przebiegu `renderOverlay` nad zwykłymi elementami. Domyślnie
  `true` tylko dla `ContextMenu`; `ModalDialog` nadpisuje na zawsze `true`.
- `isModal()` to osobna cecha interakcji: domyślnie `false`; `ModalDialog`
  zwraca `true` tylko gdy jest otwarty, widoczny i nie jest oznaczony do
  usunięcia. Menu, `ContextMenu` i edytor `StringGrid` są overlayami, ale nie
  modalne.
- `DialogButtonRole` (`Default`/`Cancel`) jest konsumowana przez
  `ModalDialog::handleModalKey()`: Enter/KP_ENTER aktywuje przycisk `Default`
  przez `Button::performClick()` (albo `onConfirm()` gdy brak), Esc aktywuje
  przycisk `Cancel` (albo `onCancel()`). Role można nadawać dowolnemu
  elementowi, ale aktywacja dotyczy przycisków.
- `Button::performClick()` (alias `click()`) programowo odpala `onClick`
  dokładnie raz, tylko gdy przycisk jest włączony, efektywnie widoczny,
  nieskasowany i nie ma wyłączonego/znaczącego do usunięcia przodka; zwraca
  `true` gdy klik dostarczono.
- Szczegóły blokady tła, focus trapu, zapisu/przywracania fokusu i scrimu:
  [composites.md](composites.md#modaldialog).

### Widoczność i enabled

```cpp
void setEnabled(bool enabled);   bool isEnabled() const;
void setVisible(bool visible);   bool isVisible() const;
bool isHovered() const;
```

- `setEnabled(false)` — element nie reaguje na zdarzenia (i zwykle otrzymuje
  stan `Disabled` wizualnie).
- `setVisible(false)` — element nie jest rysowany ani nie odbiera zdarzeń.

### Anchor (responsive layout)

```cpp
void setAnchor(const Anchor& anchor);
const Anchor& getAnchor() const;
bool hasAnchor() const;
void updateLayout(int parentWidth, int parentHeight);   // własny rect + layoutChildren()
void invalidateLayout();   // oznacza poddrzewo do automatycznego relayoutu (flush w update/render)
virtual void layoutChildren();   // aranżacja dzieci (LayoutPass)
void setLayoutManager(std::unique_ptr<ILayoutManager> manager);   // null = AnchorLayout
void setDock(Dock dock);   // Top/Bottom/Left/Right/Fill/None (dane dla DockLayout)
Dock getDock() const;
```

Dokowanie (`Dock` + `DockLayout`): kontener z `DockLayout` układa pasy
w kolejności dzieci — `Top`/`Bottom` = pełna szerokość i własna wysokość,
`Left`/`Right` = pełna wysokość i własna szerokość, `Fill` = reszta po
poprzednikach (zwykle ostatni); `None` jest pomijany przez `DockLayout`
(anchor nadal działa), niewidoczne dzieci nie zjadają przestrzeni,
a anchor dzieci dokowanych jest ignorowany. Kontener instaluje layout
przez `setLayoutManager(std::make_unique<DockLayout>(spacing, padL, padT,
padR, padB))`; parser layoutu czyta `dock="top|bottom|left|right|fill"`
per węzeł i `layout="dock"` na kontenerze.

**Automatyczny relayout**: zmiany widoczności, rozmiaru, kotwicy (`setAnchor`),
dokowania (`setDock`), menedżera layoutu lub dzieci (`addChild`,
`clearChildren`) wołają `invalidateLayout()`; dirty propaguje się do przodków,
a top-level trafia do kolejki `GUIManager`. `GUIManager::update()` i `render()`
wykonują `flushLayout()` (ograniczony liczbą przebiegów, re-entrancy safe),
a `relayoutNow()` wymusza natychmiastowy przebieg po wszystkich top-levelach.
Szczegóły i przykład: [layouts.md](layouts.md).

### Opacity i fade

```cpp
void setOpacity(float opacity);   // 0–1, clampowane; stan animacji, nie Style/Theme
float getOpacity() const;
float getEffectiveOpacity() const;   // iloczyn po łańcuchu rodziców
void fadeOut(uint32_t durationMs,
             std::function<void()> onComplete = nullptr,
             std::function<float(float)> easing = Easing::linear);
void fadeOutAndDelete(uint32_t durationMs,
                      std::function<float(float)> easing = Easing::linear);
```

Opacity aplikowana jest w czasie blitu (bez przebudowy cache'a), więc
fade kontenera gaśnie też dzieci. `fadeOutAndDelete` wyłącza input
z góry i oznacza element do usunięcia po zakończeniu animacji
(usunięcie jak zwykle w `cleanup()`); ticki trzymają `ElementRef`,
więc usunięcie elementu w trakcie fade to bezpieczny no-op.
Ograniczenie: widgety direct-render (`Canvas`, `StringGrid`,
`ShaderPanel`…) rysują poza cache'em i centralna modulacja ich nie
obejmuje — ich `drawDirect()` musiałby sam pytać `getEffectiveOpacity()`.

`Anchor` definiuje pozycję/rozmiar elementu względem rodzica: tryb per oś
(`HAnchor::{None,Left,Center,Right,Stretch}`,
`VAnchor::{None,Top,Center,Bottom,Stretch}`) + marginesy w pikselach (int).
Brak magicznych floatów: `1px` jest osiągalne, a center to osobny wariant
(dawne `0.5` znaczyło naraz `50%` i „centruj").

Presety statyczne: `Anchor::none()`, `at(x, y)`, `pinned(h, v, l, t, r, b)`,
`topLeft(m)`, `topRight(m)`, `bottomLeft(m)`, `bottomRight(m)`,
`bottomRightAt(r, b)`, `center()`, `topCenter(m)`, `fill(m)`,
`horizontalStretch(l, r)`, `verticalStretch(t, b)`, `topBar(h, l, r)`,
`bottomBar(h, l, r)`, `leftSidebar(t, b)`, `rightSidebar(t, b)`.
Aranżacją zajmuje się `AnchorLayout` (domyślny menedżer layoutu);
kontenery o własnej geometrii nadpisują `layoutChildren()`.
Pełny opis — [resources.md](resources.md).

### Rotacja

```cpp
void setRotation(double angleDegrees);
double getRotation() const;
void setRotationCenter(int cx, int cy);
SDL_Point getRotationCenter() const;
```

Obraca zawartość elementu wokół środka (`{-1, -1}` = środek elementu).
Rotacja dotyczy tylko blita tekstury: dzieci zwykłe są wpiekane w teksturę
rodzica, a dzieci direct-render (`wantsDirectRender`, np. Canvas) rysują się
osobno bez rotacji. Obrys fokusu rotuje się razem z treścią, ale trzymany jest
w osobnej teksturze poza cache'em treści — zmiana fokusu go nie unieważnia.
(Nierotowane rysują obrys bezpośrednio, bez tekstur.)

### Fokus klawiatury

```cpp
void setCanGetKeyboardFocus(bool canFocus);
bool canGetKeyboardFocus() const;
bool hasKeyboardFocus() const;
virtual void onFocusGained();
virtual void onFocusLost();
```

Element z fokusem rysuje obwódkę fokusu; `Tab`/`Shift+Tab` przesuwa fokus
między elementami (patrz `GUIManager`). Gdy aktywny jest modal, Tab/Shift+Tab
cykl tylko wewnątrz jego poddrzewa (focus trap), a fokus spoza modala jest
ściągany z powrotem. Aktywacja modala zapisuje poprzedni fokus i przenosi go
na pierwszy fokusowalny element dialogu (albo sam dialog); zamknięcie,
ukrycie, odłączenie lub zniszczenie modala przywraca zapisany fokus
(warstwowo dla zagnieżdżonych dialogów). `onFocusGained`/`onFocusLost` to
hooki do własnych reakcji (np. odświeżenie).

### Cykl życia — usuwanie

```cpp
void markForDeletion();
bool isMarkedForDeletion() const;
void cleanup();
```

Element nie jest usuwany od razu: `markForDeletion()` oznacza go do usunięcia,
a rzeczywiste usunięcie następuje w `GUIManager::cleanup()` (po zakończeniu
przetwarzania zdarzeń — bezpieczne dla callbacków). `cleanup()` na elemencie
wykonuje to samo dla pojedynczego elementu.

### Brudzenie (dirty) i cache renderowania

```cpp
void markDirty(bool cascadeToParents = true);
void markDirtyRecursively();
```

Elementy renderują się do cache'a tekstury; `markDirty()` wymusza ponowne
przerysowanie. Settery robią to automatycznie, ale **bezpośrednia modyfikacja
pól `Style` już nie** — patrz [patterns.md](patterns.md#4-style).

Dirty jest precyzyjne: tekstura elementu zależy tylko od jego własnych danych
(rozmiar, stan, styl), więc `markDirty()` brudzi element i wyłącznie
**rotowanych przodków** (oni wpiekają dzieci we własną teksturę) — zwykli
przodkowie renderują dzieci osobno i ich cache zostaje ważny. Z tego samego
powodu `setPosition()` nie brudzi w ogóle (pozycja nie jest częścią cache'a),
a `setSize()` o tych samych wymiarach jest no-opem.

## GUIManager

`GUIManager` to kontekst, w którym żyją wszystkie elementy: przetwarza
zdarzenia, aktualizuje timery/animacje/tooltipy, usuwa oznaczone elementy
i renderuje hierarchię. Szczegółowy opis: [managers.md](managers.md).

### Cykl życia aplikacji

Kolejność wołania w pętli zdarzeń jest obowiązkowa:

1. `bool processEvent(const SDL_Event& e)` — dystrybucja zdarzeń do elementów
   (kliknięcia, klawiatura, hover, fokus).
2. `void update()` — timery, animacje, tooltipy, animowane elementy.
3. `void cleanup()` — usuwa elementy oznaczone `markForDeletion()`.
4. `void render()` — rysuje całą hierarchię (elementy top-level + overlay).

Zachowanie między `update()` a `cleanup()` nie jest przypadkowe: callbacki
i animacje mogą w trakcie `update()` oznaczyć elementy do usunięcia, a
`cleanup()` wykonuje się dopiero po ich zakończeniu.

### Tworzenie elementów

```cpp
GUIElement* addElement(std::unique_ptr<GUIElement> element);

template<typename T, typename... Args>
T* create(Args&&... args);                       // top-level

template<typename T, typename... Args>
T* create(GUIElement* parent, Args&&... args);   // dziecko parenta
```

`create<T>` tworzy widget przez `make_unique`, od razu dodaje do managera
(lub rodzica) i zwraca surowy wskaźnik `T*` — najwygodniejszy wzorzec.

### Fokus i przechwytywanie myszy

```cpp
void setKeyboardFocus(GUIElement* element);   // mechaniczne: przypisuje bezwarunkowo (nullptr czyści)
bool requestFocus(GUIElement* element);       // polityka fokusu: tylko zarejestrowane, focusowalne, enabled i widoczne (efektywnie)
GUIElement* getKeyboardFocus() const;
void focusNextElement(bool forward);   // Tab (true) / Shift+Tab (false)
void pushFocusScope();  void popFocusScope(bool restore = true);  // overlaye (menu/dialogi) zapisują i przywracają fokus

void captureMouse(GUIElement* element);   // zdarzenia myszy trafiają do elementu aż do releaseMouse()
void captureMouse(GUIElement* element, bool moveOutside, bool autoReleaseOnUp = true);
void releaseMouse();
GUIElement* getMouseCapture() const;
GUIElement* getActiveOverlay() const;   // najwyższy widoczny overlay albo nullptr
GUIElement* getActiveModal() const;     // najwyższy widoczny, nieskasowany modal (isModal()) albo nullptr
```

`getActiveModal()` wybiera tylko top-levelowe overlaye z `isModal() == true`.
Aktywny modal (najwyższy, gdy jest kilka) blokuje zdarzenia poza swoim
poddrzewem: klawiatura, skróty menu, gesty menu kontekstowego, przyciski/ruch/
kółko myszy, hover i kształt kursora tła; capture poza modalem jest zwalniany,
a stan hover tła czyszczony bez callbacków wskaźnika. Zdarzenia w poddrzewie
modala działają normalnie. Klawisze fokusa spoza modala są kierowane do
modala (dzieci mają pierwszeństwo, potem `handleModalKey()`).

`captureMouse` przydaje się w widgetach przeciąganych (np. suwaki, rozdzielacze
panelów) — mysz może wyjechać poza obszar elementu, a element nadal dostaje
zdarzenia (`moveOutside` utrzymuje `onDragMove` poza bounds; patrz
[patterns.md](patterns.md#9-zdarzenia-hover-i-fokus-dispatcher)). Widgety
powinny brać fokus przez `requestFocus` (polityka); `setKeyboardFocus`
zostało dla niskopoziomowych ścieżek (gesty menu, testy).

### Callbacki wskaźnika, gesty przeciągania i kształt kursora

```cpp
enum class PointerButton : uint8_t { None = 0, Left, Middle, Right, Other };
enum class CursorShape : uint8_t {
    Default = 0, Pointer, Text, Move, ResizeHorizontal, ResizeVertical, Crosshair, Wait
};

struct PointerEvent {
    int windowX = 0, windowY = 0;       // współrzędne okna
    int localX = 0, localY = 0;         // względem odbierającego elementu (per odbiorca)
    PointerButton button = PointerButton::None;
    int clickCount = 0;
    uint32_t modifiers = 0;             // bity SDL_Keymod
    float wheelX = 0.0f, wheelY = 0.0f; // tylko dla zdarzeń kółka, inaczej 0
};
PointerButton pointerButtonFromSDL(Uint8 button);
Uint8 pointerButtonToSDL(PointerButton button);
```

`GUIElement` udostępnia callbacki `PointerCallback = std::function<bool(GUIElement*, const PointerEvent&)>`:

```cpp
void setOnPointerDown(PointerCallback cb);   void setOnPointerUp(PointerCallback cb);
void setOnPointerMove(PointerCallback cb);   void setOnWheel(PointerCallback cb);
void setOnHoverEnter(PointerCallback cb);    void setOnHoverLeave(PointerCallback cb);
void setOnDragStart(PointerCallback cb);     void setOnDragMove(PointerCallback cb);
void setOnDragEnd(PointerCallback cb);

const PointerCallback& getOnPointerDown() const;   // analogiczne getOnPointerUp/Move/Wheel/
const PointerCallback& getOnHoverEnter() const;    // HoverEnter/HoverLeave/DragStart/DragMove/DragEnd
bool hasOnPointerDown() const;   // analogiczne hasOnPointerUp/Move/Wheel/HoverEnter/HoverLeave/Drag*
bool hasAnyDragCallback() const;   // start || move || end
bool hasPointerCallbacks() const;   // dowolny z powyższych
```

- **Bąbelkowanie**: bez aktywnego przechwycenia myszy callbacki `onPointerDown`/
  `Up`/`Move`/`onWheel` idą od najgłębszego trafionego elementu do przodków;
  biorą udział tylko elementy efektywnie widoczne i włączone (cały łańcuch
  przodków), niezaznaczone do usunięcia i zawierające punkt. `true` konsumuje
  zdarzenie i pomija dalsze bąbelkowanie oraz legacy `handleEvent()`.
- **Hover**: `onHoverEnter`/`onHoverLeave` to notyfikacje (wynik ignorowany),
  wywoływane przy zmianie stanu wskazania kursorem (wyjścia przed wejściami,
  najgłębsze pierwsze); `PointerEvent` ma wtedy pozycję i modyfikatory.
- **Drag**: LMB-down na elemencie z dowolnym callbackiem drag rozpoczyna gest
  (`onDragStart`) i przechwytuje mysz (`moveOutside = true`,
  `autoReleaseOnUp = true`). Ruchy wołają `onDragMove` także poza obszarem,
  LMB-up kończy gest `onDragEnd`; utrata/przejęcie capture anuluje gest. Przy
  aktywnym capture zdarzenia myszy trafiają bezpośrednio do właściciela, a
  legacy wirtualne `onDragMove(x, y)` nadal jest wołane.
- **Kształt kursora**: `setCursorShape(CursorShape)`/`getCursorShape()` na
  elemencie; wygrywa najgłębszy nie-`Default` kształt w łańcuchu hoverowanych,
  włączonych elementów. `GUIManager::getHoveredCursorShape()` zwraca ostatnio
  rozwiązany kształt, a `getCursorShapeAt(x, y)` liczy go dla punktu.
  Systemowy kursor jest ustawiany przy ruchu myszy, chyba że widoczny overlay
  `Cursor` (nie-systemowy) przejął fizyczny kursor.

### ElementRef — bezpieczne odniesienia

```cpp
template<typename T = GUIElement>
ElementRef<T> makeRef(T* element);
```

`ElementRef<T>` przechowuje wskaźnik i wskaźnik do managera; przy każdym
dostępie sprawdza `isElementAlive()`. Po usunięciu elementu `get()` zwraca
`nullptr` zamiast wiszącego wskaźnika:

```cpp
T* get() const;           // nullptr, gdy element usunięty
T* operator->() const;
T& operator*() const;
explicit operator bool() const;   // false, gdy element usunięty
```

Twórz referencję **przed** przekazaniem ownership (np. `std::move`) —
patrz [patterns.md](patterns.md#3-komunikacja-między-widgetami-callbacki-i-elementref).

### Pozostałe usługi

```cpp
void setTheme(Theme theme);   Theme& getTheme();
// Viewport wstrzykiwany w konstruktorze: GUIManager(renderer, Viewport{w, h})
void handleResize(int width, int height);   // po SDL_EVENT_WINDOW_RESIZED
void flushLayout();    // uruchamia oczekujące passy layoutu dla brudnych top-leveli
void relayoutNow();    // wymusza natychmiastowy layout wszystkich top-leveli
void setResizeCallback(ResizeCallback callback);   // std::function<void(int, int)>
void getWindowSize(int& width, int& height) const;
CursorShape getHoveredCursorShape() const;          // ostatnio rozwiązany kształt kursora
CursorShape getCursorShapeAt(int x, int y) const;   // kształt dla punktu okna
void showTooltip(GUIElement* target, const std::string& text);
void hideTooltip();
GUIElement* getActiveTooltip() const;               // aktywny tooltip (panel) albo nullptr
GUIElement* findElementAt(int x, int y);
SDL_Renderer* getRenderer() const;
SDL_GPUDevice* getGPUDevice() const;
FontManager& getFontManager();
TextureManager& getTextureManager();
TimerManager* getTimerManager();
AnimationManager* getAnimationManager();
std::unique_ptr<GUIElement> detachElement(GUIElement* element);  // odłącza top-level bez usuwania
bool isElementAlive(GUIElement* element) const;
```

## Wspólne typy

| Typ | Definicja | Uwagi |
|-----|-----------|-------|
| `ElementState` | `enum class ElementState { Normal, Hover, Pressed, Disabled }` | Stany wizualne widgetów |
| `Style` | Struktura pól `std::optional<...>`: `backgroundColor`, `textColor`, `texture`, `borderColor`, `borderWidth`, `borderRadius`, `fontSize`, `fontName`, 4x bevel, `thumbColor`, `fillColor` | Brak wartości = dziedziczenie z motywu |
| `ComponentType` | `enum class ComponentType : uint8_t` | ID typu widgetu (klucz themu i render-cache; stringi tylko na granicy) |
| `SDL_Color` | Typ SDL3 `{r, g, b, a}` (0–255) | Porównywalny `operator==` |
| `SharedTexture` | `std::shared_ptr<SDL_Texture>` | Współdzielona tekstura z automatycznym usuwaniem |
| `SharedFont` | `std::shared_ptr<TTF_Font>` | Współdzielony font z automatycznym usuwaniem |
| `Orientation` | `enum class Orientation { Horizontal, Vertical }` | Dla suwaków, pasków postępu itd. |
| `Anchor` | Struktura `{HAnchor h, VAnchor v, int left/top/right/bottom}` + presety | Responsywny layout — pełny opis w [resources.md](resources.md) |
| `Dock` | `enum class Dock { None, Top, Bottom, Left, Right, Fill }` | Dokowanie do krawędzi kontenera z `DockLayout` |
| `PointerEvent` | Struktura `{windowX/Y, localX/Y, button, clickCount, modifiers, wheelX/Y}` | Zdarzenie w callbackach wskaźnika; `local` liczone per odbiorca |
| `PointerButton` | `enum class PointerButton : uint8_t { None, Left, Middle, Right, Other }` | Przycisk w `PointerEvent`; konwersje `pointerButtonFromSDL`/`pointerButtonToSDL` |
| `CursorShape` | `enum class CursorShape : uint8_t { Default, Pointer, Text, Move, ResizeHorizontal, ResizeVertical, Crosshair, Wait }` | Kształt kursora hoverowanego elementu |
| `DialogButtonRole` | `enum class DialogButtonRole : uint8_t { None, Default, Cancel }` | Rola przycisku dla Enter/Esc w `ModalDialog` |
| `ViewTransform` | Struktura `{float scale, offsetX, offsetY}` + `worldToScreen`/`screenToWorld`/`compose`/`inverted` | Transformacja świata/widoku (`screen = world * scale + offset`); wspólna dla `WorldView` i `Canvas2D` — patrz [resources.md](resources.md) i [widgets/Canvas2D.md](widgets/Canvas2D.md) |

### Theme i ThemePresets

- `Theme::createDefaultTheme()` — domyślny motyw: autentyczny Win95/98 z fazami 3D (bevel).
- `Theme::createWindows95Theme()` — ten sam motyw, jawna nazwa (kanon).
- `ThemePresets::createWindows95Theme()`, `createLightTheme()`,
  `createDarkTheme()`, `createHighContrastTheme()` — gotowe motywy (patrz [managers.md](managers.md)).
  `ThemePresets::createWin9xTheme()` to deprecated alias dla `createWindows95Theme()`.

### SDLApp i GUIContext

- `SDLApp` — RAII: inicjalizacja SDL3, okno, renderer; dostęp przez
  `getRenderer()`, `getWindow()`, `getGPUDevice()`. Wariant GPU:
  `SDLApp(title, w, h, resizable, GPU_VULKAN)`.
- `GUIContext` — `SDLApp` + `GUIManager` + motyw w jednym; `run()` uruchamia
  pętlę zdarzeń (patrz [getting_started.md](getting_started.md)).

## Podsumowanie cyklu życia elementu

1. Utwórz: `make_unique<T>` + konfiguracja → `addElement(std::move(...))`
   albo `manager.create<T>(...)`.
2. Użyj: `processEvent` dostarcza zdarzenia, `update()` animuje,
   `cleanup()` usuwa oznaczone elementy, `render()` rysuje.
3. Usuń: `markForDeletion()` w dowolnym momencie (też z callbacka) — faktyczne
   usunięcie nastąpi w najbliższym `cleanup()`.
