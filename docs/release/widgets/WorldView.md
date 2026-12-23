# WorldView

Kamera 2D na świat gry z **panem i zoomem**: dzieci i komendy `Canvas2D`
trzymają współrzędne świata, a widok pokazuje wycinek o rozmiarze widgetu.
Użyj go zamiast ręcznego przesuwania widgetów, gdy mapa jest większa niż okno
i ma być przesuwana/zoomowana.

## Przeznaczenie

`WorldView` dziedziczy po `Panel` i wewnętrznie składa się z przycinającego
viewportu oraz panelu zawartości w rozmiarze świata. Kamera (lewy górny róg
widoku w koordynatach świata) i zoom mapują świat na ekran:

```text
screen = (world - camera) * zoom
```

Renderowanie jest przycinane do viewportu, więc treść poza kamerą jest
odcinana. Współrzędne dzieci dodanych przez `addWorldChild()` to współrzędne
świata — nie trzeba ich przeliczać przy panowaniu.

**Ważne (legacy `addWorldChild`)**: dzieci `addWorldChild()` są tylko
przesuwane o `-kamera` (zaokrągloną do inta) i **nie są skalowane** przy
`zoom != 1` — przy `zoom == 1` działają 1:1 jak dawniej. Pełne renderowanie
z zoomem zapewnia zawartość `Canvas2D` (`createCanvasContent()` /
`addCanvasContent()`), której `ViewTransform` mapuje współrzędne świata
dokładnie tak samo jak `worldToScreen()`.

Kamera jest przechowywana wewnętrznie jako `float` (dokładne zachowanie punktu
kotwiczenia przy zoomie), a gettery całkowite (`getCamX()`, `getCamY()`,
`worldToScreen()`, `screenToWorld()`) zaokrąglają spójnie (`std::lround`).

## Tworzenie

```cpp
WorldView(GUIManager& manager, int x, int y, int width, int height);
```

```cpp
auto view = std::make_unique<WorldView>(manager, 0, 30, 1024, 645);
view->setWorldSize(2048, 2048);   // mapa większa niż widok
view->setCamera(100, 150);        // lewy górny róg widoku w świecie
manager.addElement(std::move(view));

// albo przez skrót:
WorldView* view = manager.create<WorldView>(0, 30, 1024, 645);

// zawartość rysowana w koordynatach świata z pełnym zoomem:
Canvas2D* canvas = view->createCanvasContent();
```

`WidgetFactory`/`LayoutParser` tworzą `WorldView` z propsami `w`/`h` oraz
`contentWidth`/`contentHeight` (rozmiar świata).

## Kamera i zoom

| Metoda | Opis |
|--------|------|
| `void setWorldSize(int width, int height)` / `int getWorldWidth() const` / `int getWorldHeight() const` | Rozmiar świata w jednostkach świata; clampuje kamerę |
| `void setCamera(int x, int y)` | Ustawia kamerę (world units; clamp do `[0, max]`) |
| `void panBy(int dx, int dy)` | Przesuwa kamerę w jednostkach świata (`cam += (dx, dy)`) |
| `void panByScreen(int dx, int dy)` | Przesuwa kamerę o piksele ekranu: `cam += (dx / zoom, dy / zoom)` |
| `void centerOn(int worldX, int worldY)` | Centruje widok na punkcie świata (`cam = world - (view/zoom)/2`) |
| `int getCamX() const` / `int getCamY() const` | Bieżąca kamera (zaokrąglona do inta) |
| `void setZoom(float zoom)` | Ustawia zoom (clamp do limitów; wartości nieskończone ignorowane) |
| `float getZoom() const` | Bieżący zoom (domyślnie `1.0f`) |
| `void setZoomLimits(float minZoom, float maxZoom)` | Ustawia limity zoomu i clampuje bieżący zoom; `min <= 0`/nieskończone → `0.01`; `max < min` → `max = min` |
| `float getMinZoom() const` / `float getMaxZoom() const` | Limity (domyślnie `0.25f`..`8.0f`) |
| `void zoomBy(float factor)` | Mnoży zoom wokół środka widoku (`zoomAt(width/2, height/2, factor)`) |
| `void zoomAt(int viewportX, int viewportY, float factor)` | Mnoży zoom wokół punktu viewportu (lokalnego), zachowując punkt świata pod tym punktem; `factor <= 0`/nieskończony ignorowany |
| `ViewTransform getViewTransform() const` | Transformacja świata: `{zoom, -camX*zoom, -camY*zoom}` |
| `SDL_Point worldToScreen(int worldX, int worldY) const` | Świat → lokalne współrzędne viewportu (z zoomem, zaokrąglone) |
| `SDL_Point screenToWorld(int screenX, int screenY) const` | Lokalne współrzędne viewportu → świat (z zoomem, zaokrąglone) |

Clamp kamery: `maxX = max(0, worldW - viewW / zoom)`, `maxY = max(0,
worldH - viewH / zoom)` (świat mniejszy niż widok → kamera `(0, 0)`).
`worldToScreen`/`screenToWorld` zwracają współrzędne **względem lewego
górnego rogu `WorldView`** (lokalne viewportu), nie okna — dodaj
`getAbsolutePosition()` jeśli potrzebujesz współrzędnych okna. Przy `zoom == 1`
wyniki są dokładnie legacy: `screen = world - camera`.

```cpp
struct ViewTransform {
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float effectiveScale() const noexcept;
    bool isIdentity() const noexcept;
    SDL_FPoint worldToScreen(const SDL_FPoint& p) const noexcept;  // p * scale + offset
    SDL_FPoint screenToWorld(const SDL_FPoint& p) const noexcept;
    SDL_FPoint apply(const SDL_FPoint& p) const noexcept;
    SDL_FPoint inverse(const SDL_FPoint& p) const noexcept;
    ViewTransform compose(const ViewTransform& child) const noexcept;
    ViewTransform inverted() const noexcept;
};
```

Dla `WorldView`: `scale = zoom`, `offsetX = -camX * zoom`, `offsetY = -camY *
zoom`; pełny opis typu i kompozycji: [resources.md](../resources.md#viewtransform)
oraz [widgets/Canvas2D.md](Canvas2D.md).

## Zawartość świata

### Legacy: `addWorldChild`

```cpp
GUIElement* addWorldChild(std::unique_ptr<GUIElement> child);
GUIElement* getContent() const;
```

Dodaje widget do panelu zawartości w koordynatach świata. Panel jest
przesuwany o `(-round(camX), -round(camY))`; przy `zoom != 1` dzieci **nie są
skalowane** (patrz wyżej). Nadaje się do klikalnych widgetów przy `zoom == 1`
albo do culling przez `setVisible(false)`.

### Canvas2D w koordynatach świata

```cpp
Canvas2D* addCanvasContent(std::unique_ptr<Canvas2D> canvas);
Canvas2D* createCanvasContent();
Canvas2D* getCanvasContent() const;
```

- `createCanvasContent()` tworzy przezroczysty `Canvas2D` o rozmiarze
  viewportu, dodaje go do przycinanego viewportu (nad legacy world children)
  i zwraca surowy wskaźnik; powtórne wywołanie zwraca istniejący canvas.
- `addCanvasContent(std::unique_ptr<Canvas2D> canvas)` przyjmuje własny
  canvas (pierwszy wygrywa — gdy canvas już istnieje, zwraca istniejący i
  nie dodaje nowego). Canvas jest własnością widoku; nie usuwaj go osobno.
- Canvas ma przezroczyste tło/obramowanie we wszystkich stanach i bazowy
  `ViewTransform` synchronizowany z kamerą/zoomem przy każdej zmianie oraz
  przy resize (`canvas->setSize(view->getWidth(), view->getHeight())`).
- Komendy `Canvas2D` piszesz w **koordynatach świata**; mapują się dokładnie
  jak `worldToScreen()` (`world (150,120)` przy kamerze `(100,100)` i zoomie
  `2.0` → lokalne `(100,40)`). `getCanvasContent()` zwraca canvas lub
  `nullptr`.

```cpp
Canvas2D* canvas = view->createCanvasContent();
canvas->setOnPaint([](Canvas2D* c) {
    c->clear();
    c->fillRect(0.0f, 0.0f, 800.0f, 600.0f, {28, 34, 46, 255});
    c->fillRect(80.0f, 80.0f, 160.0f, 110.0f, {70, 130, 205, 255});
    c->text(100.0f, 124.0f, "World rect", {225, 230, 242, 255}, 14);
});
```

Gdy istnieje canvas content, jest on traktowany jako tło celu gestów
(przeciąganie po nim panuje widokiem), a leży nad legacy world children.

## Gesty i callbacki

Wbudowane gesty (pointer callbacks + capture):

- **LMB lub MMB drag** na tle świata panuje 1:1 w przestrzeni ekranu
  (kamera zmienia się o `-delta / zoom`, `panByScreen(-dx, -dy)`); gest
  przechwytuje mysz (`captureMouse(true, true)`), więc działa też poza
  widgetem i kończy się na zwolnieniu przycisku lub utracie capture. Kliknięcia
  w dzieci świata (`addWorldChild`) są zostawione widgetowi dziecka — gest
  zaczyna się tylko gdy trafienie jest tłem (widok, viewport, content lub
  canvas content).
- **Kółko myszy** zoomuje wokół lokalnej pozycji kursora: `wheelY` to liczba
  notek, `factor = wheelZoomFactor ^ wheelY` (dodatnie `wheelY` przybliża).
  Domyślny `wheelZoomFactor` to `1.1f`; `setWheelZoomFactor(factor)` ignoruje
  wartości `<= 0`/nieskończone.
- Gesty można wyłączyć: `setPanByDragEnabled(bool)` /
  `isPanByDragEnabled()`, `setWheelZoomEnabled(bool)` / `isWheelZoomEnabled()`.
  Wyłączenie panowania anuluje trwający drag i zwalnia capture.
- **Klawiatura nie jest wbudowana** — aplikacja sama woła `panBy`/`panByScreen`
  (np. strzałki/WASD w przykładzie `72_world_zoom.cpp`).

```cpp
using CameraChangedCallback = std::function<void(WorldView*)>;
void setOnCameraChanged(CameraChangedCallback callback);
bool hasOnCameraChanged() const;
```

Callback odpala się, gdy **efektywna** kamera lub zoom się zmieni; wywołania
z tą samą wartością i zablokowane clampem no-opy nie odpalają go. Zmiana
kamery/zoomu wewnątrz callbacku (reentrancja) jest dostarczana jako kolejne
wywołanie (pętla follow-up).

## Przykład

```cpp
WorldView* view = manager.create<WorldView>(20, 60, 480, 400);
view->setWorldSize(800, 600);
view->setPanByDragEnabled(true);
view->setWheelZoomEnabled(true);

Canvas2D* canvas = view->createCanvasContent();
canvas->setOnPaint([](Canvas2D* c) {
    c->clear();
    c->fillRect(0.0f, 0.0f, 800.0f, 600.0f, {28, 34, 46, 255});
    c->line(0.0f, 0.0f, 800.0f, 600.0f, {70, 130, 205, 255}, 2.0f);
});

auto camLabel = manager.create<Label>(520, 60, "camera: 0, 0", 16);
auto camRef = manager.makeRef(camLabel);
view->setOnCameraChanged([camRef](WorldView* v) {
    if (camRef) {
        camRef->setText("camera: " + std::to_string(v->getCamX()) + ", " +
                        std::to_string(v->getCamY()));
    }
});

// input: mysz (lokalnie viewportu) -> świat (logika)
const SDL_Point abs = view->getAbsolutePosition();
const SDL_Point world = view->screenToWorld(mouseX - abs.x, mouseY - abs.y);

// zoom i pan z kodu
view->zoomAt(240, 200, 1.25f);
view->zoomBy(0.8f);
view->centerOn(400, 300);
view->panByScreen(32, 0);

// klawiatura nie jest wbudowana — aplikacja woła panBy:
if (key == SDLK_LEFT) view->panBy(-32, 0);
```

Pełny działający przykład: `examples/72_world_zoom.cpp` (drag/pan, kółko,
`createCanvasContent`, `setOnCameraChanged`, strzałki/WASD).

## Uwagi

- `WorldView`, viewport, content i canvas content mają w pełni przezroczyste
  tła we wszystkich stanach — warstwa świata rysowana surowo (SDL) pod spodem
  zawsze prześwituje. Nie ustawiaj im kryjącego `backgroundColor`, bo zakryjesz
  mapę (canvas content możesz wypełnić wewnątrz komend).
- Kamera jest zawsze clampowana — nie da się wyjechać poza mapę; świat
  mniejszy niż widok (po uwzględnieniu zoomu) daje kamerę `(0, 0)`.
- `setSize` widoku (resize) przelicza viewport/canvas i re-clampuje kamerę.
- Dzieci legacy rysują się normalnie (Z-order hierarchii); canvas content leży
  nad nimi. Sortowanie po depth (izometria) nie jest wspierane.
- Culling: gra może chować dzieci daleko poza kamerą przez `setVisible(false)`.
- Wynik `worldToScreen`/`screenToWorld` jest w lokalnych koordynatach viewportu
  (z zaokrągleniem do inta); do precyzyjnych obliczeń użyj
  `getViewTransform().worldToScreen()`/`screenToWorld()` na `SDL_FPoint`.
- Zoom skaluje też grubość linii i rozmiar tekstu w `Canvas2D` (tekst jest
  skalowaną teksturą, nie re-rasteryzowanym fontem).
