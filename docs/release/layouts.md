# Layouty i automatyczny relayout

System rozmieszczania elementów w SDL GUI: dane layoutu (`Anchor`, `Dock`),
jeden silnik `Measure/Arrange` (`ILayoutManager`) oraz automatyczny relayout
(Pillar 4), który przelicza układ po zmianach widoczności, rozmiaru, kotwic,
dokowania, dzieci lub menedżera layoutu.

## Model layoutu

Każdy `GUIElement` ma:

- `Anchor` (`HAnchor`/`VAnchor` + marginesy w px) — pozycjonowanie względem
  rodzica/okna; presety i pełny opis: [resources.md](resources.md#anchor),
- `Dock` (`None`, `Top`, `Bottom`, `Left`, `Right`, `Fill`) — dane dla
  `DockLayout`,
- opcjonalny `ILayoutManager` — własny algorytm ukladania dzieci kontenera
  (`nullptr` = domyślny `AnchorLayout`),
- `layoutChildren()` — wirtualna aranżacja dzieci; widgety o własnej geometrii
  wewnętrznej (Button, Slider, ScrollArea, TabControl, dialogi itd.)
  nadpisują tę metodę.

```cpp
struct LayoutConstraints {
    int maxWidth = 0;
    int maxHeight = 0;
};

struct LayoutSize {
    int width = 0;
    int height = 0;
};

class ILayoutManager {
public:
    virtual ~ILayoutManager() = default;
    virtual LayoutSize measure(GUIElement& container, LayoutConstraints constraints) = 0;
    virtual void arrange(GUIElement& container) = 0;
};
```

Dostępne menedżery:

| Klasa | Opis |
|-------|------|
| `AnchorLayout` | Domyślny (brak `setLayoutManager`): każde dziecko wg własnego `Anchor`; `static void place(GUIElement& child, int parentWidth, int parentHeight)` |
| `DockLayout` | Pasy dokowane w kolejności dzieci: `Top`/`Bottom` pełna szerokość + własna wysokość, `Left`/`Right` pełna wysokość + własna szerokość, `Fill` reszta; `DockLayout(int spacing = 0, int padLeft = 0, int padTop = 0, int padRight = 0, int padBottom = 0)` |
| `StackLayout` | Liniowe układanie dzieci w jednym kierunku; `StackLayout(Direction dir = Direction::Vertical, int spacing = 8, int padLeft = 0, int padTop = 0, int padRight = 0, int padBottom = 0, Align align = Align::Start)`; `Direction::{Vertical,Horizontal}`, `Align::{Start,Center,End}`, `void arrangeStrip(const std::vector<GUIElement*>& items, int containerWidth, int y) const` |

W `DockLayout` i `StackLayout` dzieci o `isVisible() == false` są pomijane
przy pomiarze i aranżacji — nie zajmują miejsca ani odstępów. `DockLayout`
pomija też dzieci z `Dock::None` (zachowują wtedy własny anchor).

## API layoutu na `GUIElement`

```cpp
void setAnchor(const Anchor& anchor);
const Anchor& getAnchor() const;
bool hasAnchor() const;

void setDock(Dock dock);
Dock getDock() const;

void setLayoutManager(std::unique_ptr<ILayoutManager> manager);
ILayoutManager* getLayoutManager() const;

virtual void layoutChildren();                          // aranżacja dzieci kontenera
void updateLayout(int parentWidth, int parentHeight);   // własny rect + layoutChildren()
void invalidateLayout();                                // oznacz poddrzewo do relayoutu
```

`updateLayout(parentWidth, parentHeight)` ustawia najpierw własny prostokąt
z `Anchor` względem podanego rozmiaru rodzica, a następnie aranżuje dzieci
(`layoutChildren()`). `layoutChildren()` jest też publiczne i można je wywołać
natychmiast, gdy zna się aktualny rozmiar kontenera.

## Automatyczny relayout (Pillar 4)

`GUIElement::invalidateLayout()` oznacza element i jego przodków jako brudne
do layoutu i — jeśli korzeń poddrzewa jest top-levelem — kolejkuje ten
top-level w `GUIManager`. Kolejka przechowuje generacyjne uchwyty elementów,
więc usunięte, odłączone lub ponownie użyte adresy nie powodują wiszących
wskaźników.

### Kiedy układ jest przeliczany

| Operacja | Działanie natychmiastowe | Automatyczny relayout |
|----------|--------------------------|------------------------|
| `setVisible(bool)` | czyści hover/capture, gdy ukrywany | `invalidateLayout()` — rodzic (Dock/Stack/Anchor) przeliczy się przy flushu |
| `setSize(w, h)` | `layoutChildren()` (jeśli rozmiar się zmienił), `markDirty()` | `invalidateLayout()` — rodzic/rodzeństwo przeliczy się przy flushu |
| `setAnchor(anchor)` | od razu stosuje anchor: top-level względem viewportu, dziecko przez `layoutChildren()` rodzica | `invalidateLayout()` (dodatkowo kolejka) |
| `setDock(dock)` | od razu `layoutChildren()` rodzica | `invalidateLayout()` |
| `setLayoutManager(manager)` | od razu `layoutChildren()` | `invalidateLayout()` |
| `addChild(child)` | `updateLayout()` dziecka; dla kontenera z menedżerem `layoutChildren()` | `invalidateLayout()` |
| `clearChildren()` | `markDirty(false)` | `invalidateLayout()` |
| `setPosition(x, y)` | tylko pozycja/absolutny cache (bez layoutu) | — |
| `GUIManager::handleResize(w, h)` | `updateLayout()` dla wszystkich top-leveli | — (natychmiastowa propagacja resize) |

Widgety, które zmieniają swój rozmiar treści (np. auto-size labela, zawijanie,
zmiana fontu) powinny wywołać `invalidateLayout()` po przeliczeniu rozmiaru —
dzięki temu rodzic (np. `StackLayout`/`DockLayout`) uwzględni nowy rozmiar
przy najbliższym flushu. `setSize()` samo w sobie już kolejkuje relayout, ale
jawne `invalidateLayout()` jest bezpieczne i dokumentuje intencję.

### Flush i wymuszenie relayoutu

```cpp
void GUIManager::flushLayout();    // uruchamia oczekujące passy layoutu
void GUIManager::relayoutNow();    // natychmiastowy layout wszystkich top-leveli
```

- `GUIManager::update()` woła `flushLayout()` po timerach/animacjach/tooltipach.
- `GUIManager::render()` woła `flushLayout()` przed rysowaniem.
- `flushLayout()` można też wywołać jawnie; jeśli trwa już flush
  (re-entrancja), wywołanie jest ignorowane.
- `flushLayout()` przetwarza kolejkę partiami do **8 przebiegów**. Każdy
  przebieg czyści flagi brudności poddrzewa i woła
  `updateLayout(viewport.width, viewport.height)` dla top-leveli. Po
  przekroczeniu limitu pozostałe flagi i kolejka są czyszczone — gwarantowany
  jest koniec pętli nawet dla menedżera layoutu oscylującego w nieskończoność.
- Elementy usunięte, odłączone, oznaczone `markForDeletion()` lub niebędące
  top-levelami są pomijane; nieprawidłowe uchwyty są bezpiecznie ignorowane.
- `relayoutNow()` pomija wywołanie, gdy trwa flush, a w przeciwnym razie robi
  `updateLayout()` dla wszystkich top-leveli (w tym oczekujących) i czyści
  flagi brudności oraz kolejkę. Przydaje się po serii zmian, gdy układ ma być
  gotowy natychmiast (np. przed odczytem geometrii w tym samym callbacku).
- `updateLayout()`/`layoutChildren()`/`handleResize()` pozostają dostępne jako
  ścieżki natychmiastowe; automatyczny flush jest uzupełnieniem, nie zamiennikiem.

## Przykład

Panel główny z `DockLayout`, ukrywany pasek narzędzi i automatycznym flush
w pętli:

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("Layout", 640, 480, true);
        GUIManager manager(app.getRenderer(), Viewport{640, 480});
        manager.setTheme(ThemePresets::createDarkTheme());

        auto root = std::make_unique<Panel>(manager, 0, 0, 640, 480);
        root->setLayoutManager(std::make_unique<DockLayout>(4, 8, 8, 8, 8));

        auto toolbar = std::make_unique<Panel>(manager, 0, 0, 100, 40);
        toolbar->setDock(Dock::Top);
        Panel* toolbarPtr = toolbar.get();

        auto content = std::make_unique<Panel>(manager, 0, 0, 100, 100);
        content->setDock(Dock::Fill);
        Panel* contentPtr = content.get();

        root->addChild(std::move(toolbar));
        root->addChild(std::move(content));
        manager.addElement(std::move(root));

        auto toggle = manager.create<Button>(20, 20, 120, 30, "Ukryj toolbar");
        toggle->setOnClickCallback([toolbarPtr, contentPtr](GUIElement*) {
            const bool next = !toolbarPtr->isVisible();
            toolbarPtr->setVisible(next);
            // contentPtr przesunie się po flushu (update/render) —
            // lub natychmiast po manager.relayoutNow();
            (void)contentPtr;
        });

        manager.relayoutNow();   // layout startowy bez czekania na pierwszą klatkę

        bool quit = false;
        SDL_Event e;
        while (!quit) {
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) quit = true;
                if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                    manager.handleResize(e.window.data1, e.window.data2);
                }
                manager.processEvent(e);
            }
            manager.update();    // flushLayout() automatycznie
            manager.cleanup();
            SDL_SetRenderDrawColor(app.getRenderer(), 40, 42, 54, 255);
            SDL_RenderClear(app.getRenderer());
            manager.render();    // flushLayout() przed rysowaniem
            SDL_RenderPresent(app.getRenderer());
        }
    } catch (const std::runtime_error& ex) {
        std::fprintf(stderr, "%s\n", ex.what());
        return 1;
    }
    return 0;
}
```

## Zakres zachowań (podsumowanie)

- **Anchor po zmianach**: top-level z `Anchor::center()` przesuwa się po
  `setSize()` i flushu; kotwica dziecka przelicza się po zmianie rozmiaru
  rodzica oraz po `invalidateLayout()`; `setAnchor`/`setDock` od razu stosują
  zmianę i kolejkują relayout.
- **StackLayout**: ukrycie dziecka pomija je w układzie (kolejne dzieci
  przesuwają się dopiero po flushu); ponowne pokazanie przywraca mu miejsce;
  zmiana rozmiaru dziecka przesuwa rodzeństwo; `invalidateLayout()` koryguje
  ręcznie zmienioną pozycję; `setSize` + `invalidateLayout` działa jak zmiana
  auto-size.
- **DockLayout**: ukrycie pasa dokowanego oddaje przestrzeń `Fill` dopiero po
  flushu (pomiar/aranżacja pomijają ukryte dzieci); pokazanie odbiera ją z
  powrotem; zmiana wysokości pasa przesuwa `Fill`; `setDock(Dock::None)`
  przywraca anchor dziecka, a ponowne `setDock` wraca do pasa.
- **Ścieżki flush**: `flushLayout()`, `update()` i `render()` stosują
  oczekującą invalidację; `relayoutNow()` wymusza przeliczenie wszystkich
  top-leveli; ukryte/`markForDeletion`/odłączone elementy nie powodują crashy.
- **Zbieżność**: layout, który rozciąga dzieci, stabilizuje się po pierwszym
  flushu i nie wywołuje kolejnych aranżacji w `update()`/`render()`;
  oscylujący menedżer (zmieniający rozmiar kontenera w `arrange`) jest
  ograniczony limitem przebiegów (≤ 16 wywołań `arrange` na flush) i kolejne
  klatki nie powtarzają passu; invalidacja wywołana wewnątrz passu layoutu jest
  odkładana do następnego flushu.
- **Żywotność**: zniszczony lub odłączony brudny top-level jest pomijany bez
  błędu; ponowne użycie uchwytu/slotu nie przywraca starego wpisu brudności.
