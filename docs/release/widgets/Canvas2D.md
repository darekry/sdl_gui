# Canvas2D

Płótno 2D z **listą komend retencjonowanych** (retained command list): rysujesz
prostokąty, linie, polilinie, tekst i obrazy przez metody widgetu, a lista jest
odtwarzana przy każdym renderowaniu. W odróżnieniu od `Canvas` (rysowanie
odręczne) służy do rysowania własnych wizualizacji, siatek, wykresów, debug
overlayów i dynamicznych scen 2D.

## Przeznaczenie

`Canvas2D` dziedziczy po `Panel`, więc tło, obramowanie, zaokrąglenie rogów
i bevel pochodzą z composed `Style` (jak w każdym `Panel`). Wszystkie komendy są
przechowywane w lokalnych współrzędnych elementu (początek = lewy górny róg
widgetu) i odtwarzane co ramkę w `drawDirect()` — widget **nie korzysta
z cache'u renderowania** i maluje się od nowa w każdej klatce. Koszt jest
proporcjonalny do liczby komend; teksty i obrazy korzystają z zasobów
`TextureManager`/`FontManager`, a ścieżki obrazów są rozwiązywane leniwie.

Dostępne są stosy clip i transform (transform wpływa na kolejne prostokąty,
linie, tekst i obrazy), opcjonalna bazowa transformacja widoku
(`ViewTransform` — np. koordynaty świata pod `WorldView`) oraz hook
`onPaint`/`onRebuild` do odbudowywania listy komend, gdy jest oznaczona jako
brudna.

## Tworzenie

```cpp
Canvas2D(GUIManager& manager, int x, int y, int width, int height);
Canvas2D(GUIManager& manager, SDL_Rect rect);
```

```cpp
auto canvas = std::make_unique<Canvas2D>(manager, 20, 20, 420, 300);
canvas->setBackgroundColor(ElementState::Normal, SDL_Color{24, 26, 32, 255});
canvas->fillRect(10, 10, 80, 40, SDL_Color{220, 80, 80, 255});
manager.addElement(std::move(canvas));

// albo:
Canvas2D* c = manager.create<Canvas2D>(20, 20, 420, 300);
```

Typ widgetu: `ComponentType::Canvas2D` (`componentTypeFromString("Canvas2D")`).

## Najważniejsze metody

### Lista komend i brudność

| Metoda | Opis |
|--------|------|
| `void clear()` | Czyści całą listę komend i oznacza ją jako brudną |
| `size_t getCommandCount() const` | Liczba komend w liście |
| `bool hasCommands() const` | Czy lista jest niepusta |
| `void markCommandsDirty()` | Oznacza listę komend jako brudną (i element do przerysowania) |
| `void invalidateCommands()` | Alias `markCommandsDirty()` |
| `bool commandsDirty() const` | Czy lista jest brudna (pierwsze malowanie, `clear()`, dodanie komendy, `markCommandsDirty()`) |
| `void setOnPaint(PaintCallback callback)` | Rejestruje hook przebudowy listy (`std::function<void(Canvas2D*)>`); pusty callback usuwa |
| `void setOnRebuild(PaintCallback callback)` | Alias `setOnPaint` |
| `bool hasOnPaintCallback() const` | Czy hook jest ustawiony |

### Komendy rysowania

Wszystkie współrzędne są w lokalnych koordynatach widgetu; `opacity` jest
mnożone przez efektywne krycie widgetu (patrz niżej). `points` w `polyline`
są kopiowane do komendy.

| Metoda | Opis |
|--------|------|
| `void fillRect(float x, float y, float w, float h, SDL_Color color, float opacity = 1.0f)` | Wypełniony prostokąt |
| `void strokeRect(float x, float y, float w, float h, SDL_Color color, float thickness = 1.0f, float opacity = 1.0f)` | Obramowanie prostokąta o grubości `thickness` (gdy `2*thickness >= w/h` — wypełnia całość) |
| `void line(float x1, float y1, float x2, float y2, SDL_Color color, float thickness = 1.0f, float opacity = 1.0f)` | Odcinek linii |
| `void polyline(std::span<const SDL_FPoint> points, SDL_Color color, float thickness = 1.0f, bool closed = false, float opacity = 1.0f)` | Łamana z punktów; `closed` łączy ostatni punkt z pierwszym (dla `>= 3` punktów) |
| `void text(float x, float y, std::string_view text, SDL_Color color, int fontSize = -1, std::string_view fontPath = {}, float opacity = 1.0f)` | Tekst w punkcie `(x, y)`; `fontSize <= 0` i pusty `fontPath` oznaczają rozwiązywanie z composed style/motywu |
| `void image(float x, float y, float w, float h, std::string_view path, float opacity = 1.0f)` | Obrazek z pliku (ścieżka `TextureManager`, ładowana leniwie przy pierwszym rysowaniu) |
| `void image(float x, float y, float w, float h, SharedTexture texture, float opacity = 1.0f)` | Obrazek z gotowej tekstury |

Tekst jest buforowany per komenda (lease w `TextureManager` kluczowany
fontem/rozmiarem/kolorem); pusty tekst, brak fontu lub brak tekstury obrazu
powodują pominięcie komendy w danej klatce. Kolory o `a == 0` lub opacity
`<= 0` nic nie rysują.

### Stos clip i transform

| Metoda | Opis |
|--------|------|
| `void pushClip(float x, float y, float w, float h)` | Wpycha prostokąt przycinający (uwzględnia bieżący transform) |
| `void popClip()` | Zdejmuje clip; zbędny `popClip()` jest bezpiecznym no-opem |
| `void pushTransform(float translateX, float translateY, float scaleX = 1.0f, float scaleY = 1.0f)` | Wpycha transformację `p' = (p.x * scaleX + translateX, p.y * scaleY + translateY)` |
| `void popTransform()` | Zdejmuje transformację; zbędny `popTransform()` jest bezpiecznym no-opem |

`pushClip` transformuje prostokąt bieżącym transformem i przecina go z obszarem
elementu, bieżącym clipem oraz clipem przodków. Stosy są resetowane na początku
każdego `drawDirect()`, więc niezbalansowane `push`-e nie wyciekają do kolejnej
klatki. Kolejne `pushTransform` składają się: transform zagnieżdżony jest
aplikowany przed transformem nadrzędnym (translacja potomna jest skalowana
przez rodzica), a `popTransform` wraca do poprzedniego poziomu. Skala wpływa
także na grubość linii oraz rozmiar tekstu/obrazu.

### Bazowa transformacja widoku (`ViewTransform`)

| Metoda | Opis |
|--------|------|
| `void setViewTransform(const ViewTransform& transform)` | Ustawia stałą bazową transformację komend (domyślnie identity) |
| `const ViewTransform& getViewTransform() const` | Bieżąca bazowa transformacja |
| `void clearViewTransform()` | Przywraca identity (`ViewTransform{}`) |

```cpp
struct ViewTransform {
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    // effectiveScale(), isIdentity(), worldToScreen(), screenToWorld(),
    // apply(), inverse(), compose(child), inverted()
};
```

`ViewTransform` mapuje koordynaty komend (świat/widok) na lokalne piksele
canvasu:

```text
screen = ViewTransform(localTransform(p)) = localTransform(p) * scale + offset
```

Bazowa transformacja jest aplikowana **przed** stosem `pushTransform` (czyli
`pushTransform` działa w układzie świata/widoku, a `ViewTransform` mapuje go
na piksele). Składają się z nią: geometria, stos clip (prostokąt clipu jest
transformowany i przycinany do elementu/przodków), docelowe recty tekstu i
obrazów oraz grubość linii (średnia skal osi). `ViewTransform` ma jedną
wspólną skalę (bez rotacji); `scale <= 0`/nieskończone traktowane jest jako
`1.0` (efektywna skala). `getViewTransform()` i `clearViewTransform()` są
przydatne przy synchronizacji z kamerą (np. `WorldView`).

Typ i operacje (`worldToScreen`/`screenToWorld`/`compose`/`inverted`) są
wspólne z `WorldView` — pełny opis w [resources.md](../resources.md#viewtransform).

**Ograniczenia**: `text` nie jest re-rasteryzowany pod nowy rozmiar — tekstura
fontu jest skalowana (przy dużym zoomie może być rozmyta); grubość linii
skaluje się razem z `scale` (nie jest stała w pikselach ekranu); brak
niezależnych skal X/Y i rotacji w bazowym `ViewTransform` (do tego służy
`pushTransform`).

### Krycie (opacity)

- `opacity` komendy jest clampowane do `[0, 1]`; `0` pomija komendę.
- Efektywne krycie widgetu = `getEffectiveOpacity()` (iloczyn własnego
  `setOpacity()` i wszystkich przodków), mnożone przez `opacity` komendy.
  Zmiana `setOpacity()` na `Canvas2D` lub jego rodzicu działa od razu, bez
  przebudowy cache'u (bo cache'u nie ma).
- Dla kształtów i tekstu alfa koloru jest skalowana przez iloczyn kryć; dla
  tekstur (tekst, obraz, tekstura tła) stosowany jest `alpha mod`, a tło,
  tekstura i obramowanie Panelu używają efektywnego krycia. `opacity <= 0`
  pomija także rysowanie tła/obramowania.

### Hook `onPaint` / `onRebuild`

Lista startuje jako brudna (`commandsDirty() == true`). `setOnPaint(cb)`
ustawia callback i oznacza listę jako brudną. Gdy widget jest malowany
w `drawDirect()` i lista jest brudna, callback jest wołany **przed**
odtworzeniem komend z argumentem `Canvas2D*`; może wyczyścić i zbudować listę
na nowo, a wynik zostanie narysowany w tej samej klatce. Po callbacku flaga
brudności jest czyszczona, więc callback nie jest wołany co ramkę.

Każda zmiana listy (`clear()`, dodanie komendy przez `fillRect`/`line`/…,
`markCommandsDirty()`/`invalidateCommands()`) oznacza listę jako brudną — jeśli
`onPaint` jest ustawiony, następne malowanie ponownie go wywoła. Typowy wzorzec
to zbudowanie całej sceny w callbacku na podstawie stanu aplikacji; dla
statycznej listy można pominąć callback i dodać komendy raz po utworzeniu.

### Przykład: koordynaty świata pod `WorldView`

`WorldView::createCanvasContent()` tworzy przezroczysty `Canvas2D` i
synchronizuje jego bazowy `ViewTransform` z kamerą/zoomem; komendy piszesz
wtedy w koordynatach świata:

```cpp
WorldView* view = manager.create<WorldView>(20, 60, 480, 400);
view->setWorldSize(800, 600);
Canvas2D* canvas = view->createCanvasContent();
canvas->setOnPaint([](Canvas2D* c) {
    c->clear();
    c->fillRect(80.0f, 80.0f, 160.0f, 110.0f, {70, 130, 205, 255});
    c->text(100.0f, 124.0f, "World rect", {225, 230, 242, 255}, 14);
});
```

Pełny przykład z panelem, zoomem i gestami: `examples/72_world_zoom.cpp`
(patrz też [WorldView.md](WorldView.md)).

## Callbacki / zdarzenia

`Canvas2D` nie ma własnych callbacków interakcji (kliknięcia, klawiatura).
Dziedziczy po `GUIElement`/`Panel` m.in. `setOnPointerDown`, `setOnPointerUp`,
`setOnPointerMove`, `setOnWheel`, `setOnHoverEnter`, `setOnHoverLeave` oraz
callbacki drag (`setOnDragStart`/`setOnDragMove`/`setOnDragEnd`) — można nimi
reagować na mysz i przebudowywać komendy. Jedyne własne callbacki to hooki
rysowania:

| Metoda | Typ | Kiedy |
|--------|-----|-------|
| `void setOnPaint(PaintCallback cb)` / `setOnRebuild` | `std::function<void(Canvas2D*)>` | Przed odtworzeniem listy, gdy jest brudna |

## Przykład

Siatka w tle, kolorowe prostokąty w transformowanym układzie, przycięty
obszar i tekst:

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("Canvas2D", 640, 480);
        GUIManager manager(app.getRenderer(), Viewport{640, 480});
        manager.setTheme(ThemePresets::createDarkTheme());

        Canvas2D* canvas = manager.create<Canvas2D>(20, 20, 600, 420);
        canvas->setBackgroundColor(ElementState::Normal, SDL_Color{24, 26, 32, 255});
        canvas->setBorder(ElementState::Normal, SDL_Color{80, 90, 110, 255}, 1);
        canvas->setBorderRadius(ElementState::Normal, 0);

        // Siatka 20x20 px (cienkie linie z przezroczystością).
        const SDL_Color gridColor{70, 78, 96, 255};
        for (float x = 0.0f; x <= 600.0f; x += 20.0f) {
            canvas->line(x, 0.0f, x, 420.0f, gridColor, 1.0f, 0.35f);
        }
        for (float y = 0.0f; y <= 420.0f; y += 20.0f) {
            canvas->line(0.0f, y, 600.0f, y, gridColor, 1.0f, 0.35f);
        }

        // Transform: przesunięcie + skala; komendy w układzie lokalnym.
        canvas->pushTransform(60.0f, 50.0f, 1.5f, 1.5f);
        canvas->fillRect(0.0f, 0.0f, 80.0f, 50.0f, SDL_Color{220, 80, 80, 255}, 0.85f);
        canvas->strokeRect(0.0f, 0.0f, 80.0f, 50.0f, SDL_Color{255, 180, 120, 255}, 2.0f);
        canvas->text(0.0f, 62.0f, "Canvas2D", SDL_Color{240, 240, 240, 255});
        canvas->popTransform();

        // Clip: rysowanie poza prostokątem jest przycinane.
        canvas->pushClip(320.0f, 40.0f, 180.0f, 120.0f);
        canvas->fillRect(300.0f, 20.0f, 240.0f, 200.0f, SDL_Color{70, 130, 220, 255});
        canvas->popClip();

        bool quit = false;
        SDL_Event e;
        while (!quit) {
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) quit = true;
                manager.processEvent(e);
            }
            manager.update();
            manager.cleanup();
            SDL_SetRenderDrawColor(app.getRenderer(), 40, 42, 54, 255);
            SDL_RenderClear(app.getRenderer());
            manager.render();
            SDL_RenderPresent(app.getRenderer());
        }
    } catch (const std::runtime_error& ex) {
        std::fprintf(stderr, "%s\n", ex.what());
        return 1;
    }
    return 0;
}
```

## Uwagi

- **Rysowanie co klatkę**: lista jest retencjonowana, ale odtwarzana bez cache'u
  w każdym `render()`; przy wielu komendach koszt rośnie liniowo. To widget do
  scen o umiarkowanej liczbie elementów, nie do tysięcy prymitywów.
- **Współrzędne lokalne**: komendy są w układzie widgetu (origin w lewym
  górnym rogu); zmiana pozycji elementu przesuwa całość, ale zmiana rozmiaru
  nie skaluje automatycznie komend — przebuduj listę, jeśli ma zależeć od
  rozmiaru. `popClip`/`popTransform` bez odpowiadającego `push` są no-opami.
- **Krycie**: `opacity` komendy i `getEffectiveOpacity()` widgetu (wraz
  z przodkami) są mnożone; `0` pomija komendę, a `setOpacity()` działa bez
  przebudowy listy.
- **Tekst**: domyślny font i rozmiar pochodzą z composed style/motywu, jeśli
  `fontPath` jest pusty / `fontSize <= 0`; jawne wartości nadpisują. Tekst jest
  rysowany jako tekstura w rozmiarze fontu, a transform skaluje wynik.
- **Obrazy**: ścieżka jest rozwiązywana przez `TextureManager` przy pierwszym
  rysowaniu i cache'owana w komendzie; brak pliku oznacza pominięcie komendy.
  Wariant z `SharedTexture` współdzieli teksturę bez ponownego ładowania.
- **`ViewTransform`**: komendy są interpretowane w świecie/widoku i mapowane
  na lokalne piksele (`screen = localTransform(p) * scale + offset`).
  `pushClip`/`pushTransform` współdziałają z bazową transformacją; clip jest
  rasteryzowany do całkowitego prostokąta (`floor`/`ceil`), więc krawędzie
  clipu mogą być zaokrąglone do piksela. Tekst jest skalowaną teksturą, a
  grubość linii skaluje się ze `scale`. Ustawienie `ViewTransform` odświeża
  element (`markDirty(false)`) i nie wymaga przebudowy listy komend.
- Widget nie ma własnej obsługi edycji ani zaznaczania — interakcję dodaje się
  przez odziedziczone callbacki wskaźnika/zdarzeń lub zewnętrzne przyciski.
