# C API (`sdl_gui.h`)

Pełnoprawna warstwa C dla biblioteki SDL GUI. Nagłówek jest czystym C11
(`#include <SDL3/SDL.h>`, bez zależności od C++), ale działa też z projektów
C++ (`extern "C"` wewnątrz). Wszystkie funkcje mają prefix `sdlgui_`, a
uchwyty są nieprzezroczyste:

```c
typedef void* sdlgui_t;          /* kontekst: GUIManager + SDL */
typedef void* sdlgui_element_t;  /* dowolny widget (GUIElement*) */
```

## Kontekst i cykl życia

| Funkcja | Opis |
|---------|------|
| `sdlgui_t sdlgui_create(const char* title, int width, int height, int resizable)` | Tworzy kontekst: inicjalizuje SDL, tworzy okno i renderer, nakłada domyślny motyw (Windows95). `resizable`: `0` = stały rozmiar, `1` = okno z możliwością zmiany rozmiaru. Zwraca `NULL` przy błędzie |
| `sdlgui_t sdlgui_create_gpu(const char* title, int width, int height, int resizable)` | Tworzy kontekst z **rendererem GPU (Vulkan/SPIR-V)** — wymagany, aby `ShaderPanel` faktycznie uruchamiał shadery. Zwraca `NULL` przy błędzie (np. brak sterownika Vulkan) |
| `SDL_GPUDevice* sdlgui_get_gpu_device(sdlgui_t gui)` | Urządzenie GPU kontekstu, lub `NULL` dla kontekstu CPU. Przydatne do budowy/kompilacji shaderów SPIR-V przed `sdlgui_shader_panel_set_shader()` |
| `void sdlgui_destroy(sdlgui_t gui)` | Niszczy kontekst i zwalnia zasoby SDL. **Wszystkie uchwyty elementów stają się nieważne** |

Po `sdlgui_create()` motywem domyślnym jest Windows95 — można go zmienić w każdej
chwili (patrz niżej).

## Pętla zdarzeń

| Funkcja | Opis |
|---------|------|
| `SDL_Renderer* sdlgui_get_renderer(sdlgui_t gui)` | Renderer kontekstu (do czyszczenia ekranu, `SDL_RenderPresent` itd.) |
| `SDL_Window* sdlgui_get_window(sdlgui_t gui)` | Okno kontekstu (np. do `SDL_WarpMouseInWindow`, przechwytywania myszy) |
| `bool sdlgui_process_event(sdlgui_t gui, const SDL_Event* e)` | Przekazuje zdarzenie SDL do GUI. **Zwraca `bool handled`** — `true` gdy zdarzenie zostało skonsumowane przez widgety (klik, wpisywanie tekstu, nawigacja Tab). Takiego zdarzenia aplikacja nie powinna już przetwarzać sama |
| `void sdlgui_update(sdlgui_t gui)` | Aktualizuje timery, animacje i tooltipy. Wymagane w każdej klatce |
| `void sdlgui_cleanup(sdlgui_t gui)` | Usuwa elementy oznaczone do usunięcia. Wymagane w każdej klatce |
| `void sdlgui_render(sdlgui_t gui)` | Rysuje cały interfejs |
| `void sdlgui_handle_resize(sdlgui_t gui, int w, int h)` | Informuje GUI o zmianie rozmiaru okna (przelicza anchory) — wywołaj przy `SDL_EVENT_WINDOW_RESIZED` |
| `void sdlgui_get_window_size(sdlgui_t gui, int* w, int* h)` | Aktualny rozmiar okna |

Obowiązkowa kolejność w pętli: `process_event` → `update` → `cleanup` →
`render`. Pominięcie `update()` psuje tooltipy; pominięcie `cleanup()`
powoduje wyciek elementów z `sdlgui_element_mark_for_deletion()`.

## Motywy

| Funkcja | Opis |
|---------|------|
| `void sdlgui_theme_windows95(sdlgui_t gui)` | Autentyczny Windows 95/98 z fazami 3D (domyślny) |
| `void sdlgui_theme_win9x(sdlgui_t gui)` | Alias dla `sdlgui_theme_windows95` (kompatybilność) |
| `void sdlgui_theme_dark(sdlgui_t gui)` | Ciemny (dark mode) |
| `void sdlgui_theme_light(sdlgui_t gui)` | Jasny, nowoczesny |
| `void sdlgui_theme_high_contrast(sdlgui_t gui)` | Wysoki kontrast, duże fonty |

Motywy można przełączać w czasie działania programu.

## Tooltip

| Funkcja | Opis |
|---------|------|
| `void sdlgui_show_tooltip(sdlgui_t gui, sdlgui_element_t target, const char* text)` | Pokazuje tooltip przy elemencie |
| `void sdlgui_hide_tooltip(sdlgui_t gui)` | Ukrywa aktywny tooltip |

## Timery

| Funkcja | Opis |
|---------|------|
| `uint32_t sdlgui_add_timer(sdlgui_t gui, sdlgui_element_t target, uint32_t delay_ms, int single_shot, sdlgui_timer_callback_t cb, void* userdata)` | Odpala callback po `delay_ms`. `single_shot = 1` — raz; `0` — cyklicznie co `delay_ms`. `target` może być `NULL`; jeśli nie jest, wskaźnik elementu trafia do callbacka. Zwraca ID timera |
| `void sdlgui_remove_timer(sdlgui_t gui, uint32_t timer_id)` | Anuluje timer o danym ID |

## Animacje

| Funkcja | Opis |
|---------|------|
| `uint32_t sdlgui_add_loop_animation(sdlgui_t gui, uint32_t interval_ms, sdlgui_anim_callback_t cb, void* userdata)` | Powtarzany callback co `interval_ms`. Zwraca ID do anulowania |
| `void sdlgui_remove_loop_animation(sdlgui_t gui, uint32_t anim_id)` | Anuluje pętlę animacji |
| `void sdlgui_animate_int(sdlgui_t gui, int* target_property, int start, int end, uint32_t duration_ms, sdlgui_easing_t easing, sdlgui_anim_callback_t on_complete, void* userdata)` | Animuje zmienną `int` od `start` do `end`; `target_property` modyfikowany w miejscu co klatkę. `on_complete` może być `NULL`. **Uwaga**: wskaźnik musi być ważny przez cały czas trwania animacji |
| `void sdlgui_animate_float(sdlgui_t gui, float* target_property, float start, float end, uint32_t duration_ms, sdlgui_easing_t easing, sdlgui_anim_callback_t on_complete, void* userdata)` | Jak wyżej dla `float` |

```c
typedef enum {
    SDLGUI_EASING_LINEAR      = 0,
    SDLGUI_EASING_IN_QUAD     = 1,
    SDLGUI_EASING_OUT_QUAD    = 2,
    SDLGUI_EASING_IN_OUT_QUAD = 3
} sdlgui_easing_t;
```

## Element base API (dotyczy WSZYSTKICH widgetów)

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_set_position(sdlgui_element_t e, int x, int y)` | Pozycja (względem rodzica; top-level — względem okna) |
| `void sdlgui_element_set_size(sdlgui_element_t e, int w, int h)` | Rozmiar |
| `void sdlgui_element_set_enabled(sdlgui_element_t e, int enabled)` | Włącz/wyłącz (disabled nie reaguje na zdarzenia) |
| `void sdlgui_element_set_visible(sdlgui_element_t e, int visible)` | Widoczność |
| `void sdlgui_element_set_background_color(sdlgui_element_t e, sdlgui_element_state_t state, SDL_Color color)` | Kolor tła dla stanu |
| `void sdlgui_element_set_text_color(sdlgui_element_t e, sdlgui_element_state_t state, SDL_Color color)` | Kolor tekstu dla stanu |
| `void sdlgui_element_set_border(sdlgui_element_t e, sdlgui_element_state_t state, SDL_Color color, int width)` | Obramowanie dla stanu |
| `void sdlgui_element_set_border_radius(sdlgui_element_t e, sdlgui_element_state_t state, int radius)` | Zaokrąglenie rogów |
| `void sdlgui_element_set_tooltip(sdlgui_element_t e, const char* text)` | Tooltip elementu |
| `void sdlgui_element_set_id(sdlgui_element_t e, const char* id)` | Identyfikator elementu |
| `const char* sdlgui_element_get_id(sdlgui_element_t e)` | Pobiera ID (ważne do następnej modyfikacji) |
| `const char* sdlgui_element_get_type(sdlgui_element_t e)` | Nazwa typu: `"Button"`, `"Label"`, `"Panel"` itd. |
| `void sdlgui_element_set_anchor(sdlgui_element_t e, sdlgui_anchor_t anchor)` | Anchor (responsywny layout) |
| `void sdlgui_element_set_dock(sdlgui_element_t e, int dock)` | Dokowanie do krawędzi kontenera (`sdlgui_dock_t`: `SDLGUI_DOCK_NONE/TOP/BOTTOM/LEFT/RIGHT/FILL`) |
| `int sdlgui_element_get_dock(sdlgui_element_t e)` | Bieżąca wartość docka (`sdlgui_dock_t`) |
| `void sdlgui_element_set_dock_layout(sdlgui_element_t e, int spacing, int pad_left, int pad_top, int pad_right, int pad_bottom)` | Instaluje `DockLayout` na kontenerze (zastępuje domyślny `AnchorLayout`; brak czyszczenia — ustaw inny manager albo zostaw) i przelicza layout od razu |
| `void sdlgui_element_set_rotation(sdlgui_element_t e, double angle_degrees)` | Obrót w stopniach |
| `void sdlgui_element_mark_for_deletion(sdlgui_element_t e)` | Oznacza do usunięcia (wykonane przez `sdlgui_cleanup()`) |
| `void sdlgui_element_set_can_get_keyboard_focus(sdlgui_element_t e, int can_focus)` | Czy element może dostać focus z Tab |
| `int sdlgui_element_add_child(sdlgui_element_t parent, sdlgui_element_t child)` | Dynamiczne przeniesienie top-level elementu jako dziecka `parent`. Zwraca `0` przy sukcesie, `-1` gdy `child` nie jest elementem top-level. Po wywołaniu dziecko jest własnością rodzica |

```c
typedef enum {
    SDLGUI_STATE_NORMAL   = 0,
    SDLGUI_STATE_HOVER    = 1,
    SDLGUI_STATE_PRESSED  = 2,
    SDLGUI_STATE_DISABLED = 3
} sdlgui_element_state_t;

typedef enum { SDLGUI_H_NONE, SDLGUI_H_LEFT, SDLGUI_H_CENTER, SDLGUI_H_RIGHT, SDLGUI_H_STRETCH } sdlgui_h_anchor_t;
typedef enum { SDLGUI_V_NONE, SDLGUI_V_TOP, SDLGUI_V_CENTER, SDLGUI_V_BOTTOM, SDLGUI_V_STRETCH } sdlgui_v_anchor_t;

typedef struct {
    int h;       /* sdlgui_h_anchor_t */
    int v;       /* sdlgui_v_anchor_t */
    int left;    /* px od lewej */
    int top;     /* px od góry */
    int right;   /* px od prawej */
    int bottom;  /* px od dołu */
} sdlgui_anchor_t;
```

## Fabryki anchorów

| Funkcja | Opis |
|---------|------|
| `sdlgui_anchor_t sdlgui_anchor_none(void)` | Brak anchoru (stała pozycja) |
| `sdlgui_anchor_t sdlgui_anchor_top_left(int margin)` | Lewy górny róg |
| `sdlgui_anchor_t sdlgui_anchor_top_right(int margin)` | Prawy górny róg |
| `sdlgui_anchor_t sdlgui_anchor_bottom_left(int margin)` | Lewy dolny róg |
| `sdlgui_anchor_t sdlgui_anchor_bottom_right(int margin)` | Prawy dolny róg |
| `sdlgui_anchor_t sdlgui_anchor_center(void)` | Wyśrodkowanie |
| `sdlgui_anchor_t sdlgui_anchor_fill(int padding)` | Wypełnia rodzica (padding w px) |
| `sdlgui_anchor_t sdlgui_anchor_horizontal_stretch(int pad_left, int pad_right)` | Rozciągnięcie poziome |
| `sdlgui_anchor_t sdlgui_anchor_vertical_stretch(int pad_top, int pad_bottom)` | Rozciągnięcie pionowe |
| `sdlgui_anchor_t sdlgui_anchor_top_bar(int height, int pad_horiz)` | Pełna szerokość u góry |
| `sdlgui_anchor_t sdlgui_anchor_bottom_bar(int height, int pad_horiz)` | Pełna szerokość u dołu |
| `sdlgui_anchor_t sdlgui_anchor_left_sidebar(int pad_top, int pad_bottom)` | Pasek boczny po lewej |
| `sdlgui_anchor_t sdlgui_anchor_right_sidebar(int pad_top, int pad_bottom)` | Pasek boczny po prawej |
| `sdlgui_anchor_t sdlgui_anchor_make(int h, int v, int left, int top, int right, int bottom)` | Dowolna kombinacja (enumy + marginesy px) |

Anchory przeliczają się przy zmianie rozmiaru — w pętli obsłuż
`SDL_EVENT_WINDOW_RESIZED` i przekaż nowe wymiary do
`sdlgui_handle_resize(gui, w, h)`.

## Widgety — funkcje tworzące

Wszystkie funkcje `sdlgui_<widget>_create` mają ten sam wzorzec:

```c
sdlgui_element_t sdlgui_<widget>_create(sdlgui_t gui, sdlgui_element_t parent, <args...>);
```

- `parent = NULL` → element top-level, automatycznie dodany do GUIManagera.
- `parent != NULL` → dziecko rodzica, automatycznie dodane przez
  `parent->addChild()`.
- Zwracają uchwyt elementu lub `NULL` przy błędzie.

### Button

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_button_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h, const char* label)` | Tworzy przycisk |
| `void sdlgui_button_set_on_click(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback kliknięcia |
| `void sdlgui_button_set_on_mouse_over(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback najechania myszą |
| `void sdlgui_button_set_label(sdlgui_element_t e, const char* label)` | Tekst przycisku |

### Label

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_label_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, const char* text, int font_size)` | Tworzy etykietę. `font_size = -1` → domyślny (14pt z motywu). Brak parametrów `w/h` — Label sam dobiera rozmiar do tekstu |
| `void sdlgui_label_set_text(sdlgui_element_t e, const char* text)` | Nowy tekst |
| `const char* sdlgui_label_get_text(sdlgui_element_t e)` | Tekst (ważny do następnego `set_text` na tym elemencie) |

### Panel

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_panel_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy panel |
| `void sdlgui_panel_set_draggable(sdlgui_element_t e, int draggable)` | Czy panel można przeciągać myszą |

Panel pokrywa też Slider (Slider dziedziczy po Panel), więc `set_draggable` i
całe element base API działają również na uchwytach suwaków.

### Slider

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_slider_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h, int min_val, int max_val, int initial_val, sdlgui_orientation_t orientation)` | Tworzy suwak |
| `int sdlgui_slider_get_value(sdlgui_element_t e)` | Bieżąca wartość |
| `void sdlgui_slider_set_value(sdlgui_element_t e, int value)` | Ustawia wartość |
| `void sdlgui_slider_set_range(sdlgui_element_t e, int min_val, int max_val)` | Ustawia zakres |
| `int sdlgui_slider_get_min(sdlgui_element_t e)` | Minimalna wartość |
| `int sdlgui_slider_get_max(sdlgui_element_t e)` | Maksymalna wartość |
| `void sdlgui_slider_set_min(sdlgui_element_t e, int min)` | Minimalna wartość |
| `void sdlgui_slider_set_max(sdlgui_element_t e, int max)` | Maksymalna wartość |
| `void sdlgui_slider_set_wheel_step(sdlgui_element_t e, int step)` | Krok zmiany kółkiem myszy |
| `void sdlgui_slider_set_on_change(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback zmiany wartości |
| `int sdlgui_slider_get_orientation(sdlgui_element_t e)` | `0` = poziomy, `1` = pionowy |

```c
typedef enum {
    SDLGUI_ORIENTATION_HORIZONTAL = 0,
    SDLGUI_ORIENTATION_VERTICAL   = 1
} sdlgui_orientation_t;
```

### Checkbox

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_checkbox_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy checkbox. **Nie ma tekstu** — dodaj osobny Label |
| `int sdlgui_checkbox_is_checked(sdlgui_element_t e)` | Stan zaznaczenia |
| `void sdlgui_checkbox_set_checked(sdlgui_element_t e, int checked)` | Ustawia stan |
| `void sdlgui_checkbox_set_on_change(sdlgui_element_t e, sdlgui_bool_callback_t cb, void* userdata)` | Callback zmiany (element = checkbox, `value` = nowy stan) |

### TextInput

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_text_input_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy jednoliniowe pole tekstowe |
| `void sdlgui_text_input_set_text(sdlgui_element_t e, const char* text)` | Ustawia tekst |
| `const char* sdlgui_text_input_get_text(sdlgui_element_t e)` | Tekst (ważny do następnego `set_text`) |
| `void sdlgui_text_input_set_on_text_changed(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback przy każdej zmianie tekstu |
| `void sdlgui_text_input_set_on_enter_pressed(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback po Enter |
| `void sdlgui_text_input_set_locked(sdlgui_element_t e, int locked)` | Blokada edycji |
| `int sdlgui_text_input_is_locked(sdlgui_element_t e)` | Czy zablokowany |

### ListView

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_list_view_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy listę |
| `void sdlgui_list_view_add_item(sdlgui_element_t e, const char* item)` | Dodaje pozycję |
| `void sdlgui_list_view_remove_item(sdlgui_element_t e, size_t index)` | Usuwa pozycję |
| `void sdlgui_list_view_clear(sdlgui_element_t e)` | Czyści listę |
| `size_t sdlgui_list_view_get_item_count(sdlgui_element_t e)` | Liczba pozycji |
| `const char* sdlgui_list_view_get_item_text(sdlgui_element_t e, size_t index)` | Tekst pozycji (ważny do modyfikacji/usunięcia pozycji) |
| `void sdlgui_list_view_set_on_row_click(sdlgui_element_t e, sdlgui_size_callback_t cb, void* userdata)` | Callback kliknięcia wiersza |
| `void sdlgui_list_view_set_on_row_double_click(sdlgui_element_t e, sdlgui_size_callback_t cb, void* userdata)` | Callback podwójnego kliknięcia wiersza |

### ProgressBar

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_progress_bar_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy pasek postępu |
| `float sdlgui_progress_bar_get_value(sdlgui_element_t e)` | Wartość |
| `void sdlgui_progress_bar_set_value(sdlgui_element_t e, float value)` | Ustawia wartość |
| `float sdlgui_progress_bar_get_min(sdlgui_element_t e)` | Minimum |
| `void sdlgui_progress_bar_set_min(sdlgui_element_t e, float min)` | Ustawia minimum |
| `float sdlgui_progress_bar_get_max(sdlgui_element_t e)` | Maksimum |
| `void sdlgui_progress_bar_set_max(sdlgui_element_t e, float max)` | Ustawia maksimum |
| `void sdlgui_progress_bar_set_range(sdlgui_element_t e, float min, float max)` | Ustawia zakres |
| `void sdlgui_progress_bar_set_show_text(sdlgui_element_t e, int show)` | Pokazuje/ukrywa tekst procentowy |
| `void sdlgui_progress_bar_set_text_format(sdlgui_element_t e, const char* format)` | Format tekstu (np. `"%.0f%%"`) |
| `void sdlgui_progress_bar_set_orientation(sdlgui_element_t e, sdlgui_orientation_t orientation)` | Orientacja |

### RadioButton

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_radio_button_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy pojedynczy radio button. **Nie ma tekstu** — użyj `RadioGroup::add_option` lub osobnego Labela |
| `int sdlgui_radio_button_is_selected(sdlgui_element_t e)` | Czy zaznaczony |
| `void sdlgui_radio_button_set_selected(sdlgui_element_t e, int selected)` | Zaznacza/odznacza |
| `void sdlgui_radio_button_set_on_change(sdlgui_element_t e, sdlgui_bool_callback_t cb, void* userdata)` | Callback zmiany stanu |

### RadioGroup

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_radio_group_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy grupę (Panel zarządzający wzajemnie wykluczającymi się RadioButtonami) |
| `sdlgui_element_t sdlgui_radio_group_add_option(sdlgui_element_t e, const char* text, int selected)` | Dodaje opcję z tekstem; zwraca uchwyt RadioButtona (własność grupy) |
| `void sdlgui_radio_group_set_on_selection_change(sdlgui_element_t e, sdlgui_index_text_callback_t cb, void* userdata)` | Callback zmiany zaznaczenia: `(element, index, text, userdata)` — tekst ważny tylko w trakcie callbacka |

### TextArea

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_text_area_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h, const char* font_path, int font_size)` | Wieloliniowy obszar tekstu. `font_size <= 0` → domyślny (14pt); `font_path` `NULL`/`""` → domyślny font |
| `void sdlgui_text_area_set_text(sdlgui_element_t e, const char* text)` | Ustawia tekst |
| `const char* sdlgui_text_area_get_text(sdlgui_element_t e)` | Tekst (ważny do następnego `set_text`) |
| `void sdlgui_text_area_set_word_wrap(sdlgui_element_t e, int wrap)` | Zawijanie wierszy |
| `int sdlgui_text_area_get_word_wrap(sdlgui_element_t e)` | Czy zawija wiersze |
| `void sdlgui_text_area_set_locked(sdlgui_element_t e, int locked)` | Blokada edycji |
| `int sdlgui_text_area_is_locked(sdlgui_element_t e)` | Czy zablokowany |
| `void sdlgui_text_area_set_on_text_changed(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback zmiany tekstu |

### ComboBox

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_combo_box_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy listę rozwijaną |
| `void sdlgui_combo_box_add_item(sdlgui_element_t e, const char* item)` | Dodaje pozycję |
| `void sdlgui_combo_box_clear(sdlgui_element_t e)` | Czyści pozycje |
| `size_t sdlgui_combo_box_get_item_count(sdlgui_element_t e)` | Liczba pozycji |
| `const char* sdlgui_combo_box_get_item_text(sdlgui_element_t e, size_t index)` | Tekst pozycji |
| `int sdlgui_combo_box_get_selected_index(sdlgui_element_t e)` | Zaznaczony indeks |
| `void sdlgui_combo_box_set_selected_index(sdlgui_element_t e, int index)` | Ustawia zaznaczenie |
| `void sdlgui_combo_box_set_on_select(sdlgui_element_t e, sdlgui_index_text_callback_t cb, void* userdata)` | Callback wyboru: `(element, index, text, userdata)` — tekst ważny tylko w trakcie callbacka |

### StringGrid

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_string_grid_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h, size_t rows, size_t cols)` | Tworzy siatkę tekstową |
| `void sdlgui_string_grid_set_dimensions(sdlgui_element_t e, size_t rows, size_t cols)` | Zmienia wymiary |
| `void sdlgui_string_grid_set_cell(sdlgui_element_t e, size_t row, size_t col, const char* text)` | Ustawia komórkę |
| `const char* sdlgui_string_grid_get_cell(sdlgui_element_t e, size_t row, size_t col)` | Treść komórki (ważna do modyfikacji/wyczyszczenia komórki) |
| `size_t sdlgui_string_grid_get_row_count(sdlgui_element_t e)` | Liczba wierszy |
| `size_t sdlgui_string_grid_get_col_count(sdlgui_element_t e)` | Liczba kolumn |
| `void sdlgui_string_grid_clear(sdlgui_element_t e)` | Czyści siatkę |
| `void sdlgui_string_grid_set_selected_cell(sdlgui_element_t e, size_t row, size_t col)` | Zaznacza komórkę |
| `void sdlgui_string_grid_set_editable(sdlgui_element_t e, int editable)` | Edycja komórek |
| `int sdlgui_string_grid_is_editable(sdlgui_element_t e)` | Czy edytowalna |
| `void sdlgui_string_grid_set_on_cell_click(sdlgui_element_t e, sdlgui_cell_callback_t cb, void* userdata)` | Callback kliknięcia komórki |
| `void sdlgui_string_grid_set_on_cell_double_click(sdlgui_element_t e, sdlgui_cell_callback_t cb, void* userdata)` | Callback podwójnego kliknięcia komórki |

### ScrollArea

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_scroll_area_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy obszar przewijania |
| `void sdlgui_scroll_area_set_content_size(sdlgui_element_t e, int w, int h)` | Rozmiar zawartości |
| `void sdlgui_scroll_area_set_scroll_enabled(sdlgui_element_t e, int vertical, int horizontal)` | Włącza/wyłącza przewijanie w osiach |
| `void sdlgui_scroll_area_get_scroll_offset(sdlgui_element_t e, int* x, int* y)` | Bieżący offset |
| `void sdlgui_scroll_area_set_content(sdlgui_element_t e, sdlgui_element_t content)` | Przekazuje własność zawartości do ScrollArea. `content` musi być top-level (`parent = NULL`); po wywołaniu nie używaj uchwytu poza modyfikacją stylu |

### AnimatedImage

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_animated_image_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy animowany obrazek |
| `void sdlgui_animated_image_set_sprite_sheet(sdlgui_element_t e, const char* path, int total_frames, int rows, int frame_w, int frame_h)` | Ustawia sprite sheet (ścieżka, liczba klatek, wiersze, rozmiar klatki) |
| `void sdlgui_animated_image_set_fps(sdlgui_element_t e, float fps)` | Prędkość animacji |
| `void sdlgui_animated_image_set_loop(sdlgui_element_t e, int loop)` | Zapętlenie |
| `void sdlgui_animated_image_play(sdlgui_element_t e)` | Odtwarzanie |
| `void sdlgui_animated_image_pause(sdlgui_element_t e)` | Pauza |
| `void sdlgui_animated_image_stop(sdlgui_element_t e)` | Stop (powrót do pierwszej klatki) |
| `int sdlgui_animated_image_get_current_frame(sdlgui_element_t e)` | Bieżąca klatka |
| `int sdlgui_animated_image_get_total_frames(sdlgui_element_t e)` | Liczba klatek |
| `int sdlgui_animated_image_is_playing(sdlgui_element_t e)` | Czy odtwarzane |
| `void sdlgui_animated_image_set_frame(sdlgui_element_t e, int frame_index)` | Ręczne ustawienie klatki |

### Image

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_image_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy statyczny obrazek (tło przezroczyste) |
| `int sdlgui_image_set_image(sdlgui_element_t e, const char* path)` | Ładuje teksturę przez cache `TextureManager`; 1 = sukces, 0 = błąd (czyści obrazek) |
| `int sdlgui_image_set_image_from_memory(sdlgui_element_t e, const void* data, size_t size, const char* key)` | Dekoduje obraz z pamięci i cache'uje pod `key` |
| `void sdlgui_image_clear(sdlgui_element_t e)` | Usuwa obrazek |
| `int sdlgui_image_has_image(sdlgui_element_t e)` | Czy obrazek jest ustawiony |
| `void sdlgui_image_set_scale_mode(sdlgui_element_t e, sdlgui_image_scale_mode_t mode)` | `SDLGUI_IMAGE_FIT` (domyślny), `_STRETCH`, `_CENTER`, `_NONE` |
| `sdlgui_image_scale_mode_t sdlgui_image_get_scale_mode(sdlgui_element_t e)` | Bieżący tryb skalowania |
| `void sdlgui_image_set_nearest(sdlgui_element_t e, int nearest)` | Próbkowanie nearest (pixel art); dotyczy współdzielonej tekstury |
| `int sdlgui_image_get_image_size(sdlgui_element_t e, int* w, int* h)` | Wymiary tekstury; 1 gdy obrazek jest ustawiony |
| `void sdlgui_image_size_to_image(sdlgui_element_t e)` | Rozmiar widgetu = natywne wymiary tekstury |

### Canvas

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_canvas_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy płótno do rysowania |
| `void sdlgui_canvas_clear(sdlgui_element_t e)` | Czyści płótno |
| `void sdlgui_canvas_set_pen_color(sdlgui_element_t e, uint8_t r, uint8_t g, uint8_t b, uint8_t a)` | Kolor rysowania |

### ArcContainer

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_arc_container_create(sdlgui_t gui, sdlgui_element_t parent, int centerX, int centerY, int radius, float start_angle_deg, float end_angle_deg)` | Kontener układający dzieci na łuku. `centerX/centerY` — środek łuku (względem pozycji kontenera), `radius` — odległość od środka, kąty w stopniach (domyślnie 0–360) |
| `void sdlgui_arc_container_add_child_at_angle(sdlgui_element_t e, sdlgui_element_t child, float angle_deg, int rotate_child, int offset)` | Ustawia dziecko na łuku pod kątem. `child` musi być top-level; po wywołaniu jest własnością kontenera. `rotate_child` — czy obrócić dziecko do kąta; `offset` — przesunięcie w px od promienia |

### TabControl

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_tab_control_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h, int tab_button_height)` | Kontener z zakładkami. `tab_button_height` — wysokość paska zakładek (domyślnie 30) |
| `sdlgui_element_t sdlgui_tab_control_add_tab(sdlgui_element_t e, const char* title)` | Dodaje zakładkę; zwraca uchwyt panelu treści zakładki — widgety twórz z tym panelem jako `parent` |
| `void sdlgui_tab_control_set_active_tab(sdlgui_element_t e, int index)` | Aktywuje zakładkę po indeksie |

### ContextMenu

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_context_menu_create(sdlgui_t gui)` | Tworzy menu kontekstowe (tworzy się raz, pokazuje/ukrywa wg potrzeby) |
| `void sdlgui_context_menu_add_item(sdlgui_element_t e, const char* text, sdlgui_context_menu_callback_t cb, void* userdata)` | Dodaje pozycję menu |
| `void sdlgui_context_menu_add_separator(sdlgui_element_t e)` | Separator |
| `void sdlgui_context_menu_clear_items(sdlgui_element_t e)` | Czyści pozycje |
| `void sdlgui_context_menu_show_at(sdlgui_element_t e, int x, int y)` | Pokazuje w pozycji |
| `void sdlgui_context_menu_hide(sdlgui_element_t e)` | Ukrywa |
| `int sdlgui_context_menu_is_visible(sdlgui_element_t e)` | Czy widoczne |

### MenuBar

Pasek menu w stylu Win32 (File/Edit/… + rozwijane listy, podmenu, check/radio,
mnemoniki, skróty). Drzewo menu jest własnością paska; uchwyty
`sdlgui_menu_item_t` są ważne do `sdlgui_menu_bar_clear()` albo zniszczenia
paska. Pozycje nie mają własnych callbacków — noszą identyfikator komendy
(odpowiednik `WM_COMMAND`), a jeden handler ustawia się na pasku.

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_menu_bar_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy pasek. `h <= 0` = wysokość automatyczna z fontu motywu |
| `void sdlgui_menu_bar_set_on_command(sdlgui_element_t bar, sdlgui_menu_command_callback_t cb, void* userdata)` | Ustawia handler komend (`cb == NULL` czyści) |
| `sdlgui_menu_item_t sdlgui_menu_bar_add_menu(sdlgui_element_t bar, const char* text)` | Dodaje menu najwyższego poziomu; `&File` = mnemonik |
| `void sdlgui_menu_bar_open_menu(sdlgui_element_t bar, int index)` | Otwiera menu po indeksie |
| `void sdlgui_menu_bar_close(sdlgui_element_t bar)` | Zamyka wszystkie poziomy |
| `int sdlgui_menu_bar_is_open(sdlgui_element_t bar)` | Czy menu jest otwarte |
| `int sdlgui_menu_bar_get_menu_count(sdlgui_element_t bar)` | Liczba menu najwyższego poziomu |
| `int sdlgui_menu_bar_get_height(sdlgui_element_t bar)` | Wysokość paska (do ustawienia panelu treści pod nim) |
| `void sdlgui_menu_bar_clear(sdlgui_element_t bar)` | Czyści całe drzewo; uchwyty pozycji stają się nieważne |
| `sdlgui_menu_item_t sdlgui_menu_item_add_item(sdlgui_menu_item_t parent, const char* text, const char* command)` | Dodaje pozycję; `command` może być `NULL` |
| `sdlgui_menu_item_t sdlgui_menu_item_add_submenu(sdlgui_menu_item_t parent, const char* text)` | Dodaje podmenu |
| `void sdlgui_menu_item_add_separator(sdlgui_menu_item_t parent)` | Separator |
| `void sdlgui_menu_item_set_shortcut(sdlgui_menu_item_t item, const char* shortcut)` | Wyświetla skrót i rejestruje akcelerator (`Ctrl+S`, `F10`, …) |
| `void sdlgui_menu_item_set_shortcut_display(sdlgui_menu_item_t item, const char* shortcut)` | Wariant display-only: rysuje skrót, ale **nie** rejestruje akceleratora |
| `void sdlgui_menu_item_set_enabled(sdlgui_menu_item_t item, int enabled)` | Włącz/wyłącz pozycję |
| `void sdlgui_menu_item_set_check_type(sdlgui_menu_item_t item, sdlgui_menu_check_t type)` | `SDLGUI_MENU_CHECK_NONE/CHECK/RADIO` |
| `void sdlgui_menu_item_set_checked(sdlgui_menu_item_t item, int checked)` | Ustawia zaznaczenie (zwykła pozycja staje się checkiem) |
| `int sdlgui_menu_item_is_checked(sdlgui_menu_item_t item)` | Czy zaznaczone (dla check/radio) |

```c
static void on_command(sdlgui_element_t bar, const char* cmd, void* data) {
    (void)bar;
    if (strcmp(cmd, "file.save") == 0) save();
}

sdlgui_element_t bar = sdlgui_menu_bar_create(gui, NULL, 0, 0, 800, 0);
sdlgui_element_set_anchor(bar,
    (sdlgui_anchor_t){SDLGUI_H_STRETCH, SDLGUI_V_TOP, 0, 0, 0, 0});
sdlgui_menu_item_t file = sdlgui_menu_bar_add_menu(bar, "&File");
sdlgui_menu_item_t save_item = sdlgui_menu_item_add_item(file, "&Save", "file.save");
sdlgui_menu_item_set_shortcut(save_item, "Ctrl+S");
sdlgui_menu_bar_set_on_command(bar, on_command, app);

int bar_h = sdlgui_menu_bar_get_height(bar);
/* panel treści: anchor stretch + top = bar_h */
```

Pełny przykład: `examples/c/12_menu_bar.c`.

### RangeSlider

Podwójny suwak zakresu — wybiera przedział `[lower, upper]` między `min` i
`max`. Wartości są automatycznie clampowane (`lower ≤ upper`; podanie
odwróconych wartości przy tworzeniu zamienia je miejscami).

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_range_slider_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h, int min_val, int max_val, int lower_val, int upper_val, sdlgui_orientation_t orientation)` | Tworzy suwak zakresu |
| `int sdlgui_range_slider_get_lower_value(sdlgui_element_t e)` | Dolna wartość przedziału |
| `void sdlgui_range_slider_set_lower_value(sdlgui_element_t e, int value)` | Ustawia dolną wartość (clamp do `≤ upper`) |
| `int sdlgui_range_slider_get_upper_value(sdlgui_element_t e)` | Górna wartość przedziału |
| `void sdlgui_range_slider_set_upper_value(sdlgui_element_t e, int value)` | Ustawia górną wartość (clamp do `≥ lower`) |
| `void sdlgui_range_slider_set_range(sdlgui_element_t e, int min_val, int max_val)` | Zmienia zakres min/max |
| `int sdlgui_range_slider_get_min(sdlgui_element_t e)` / `sdlgui_range_slider_set_min(sdlgui_element_t e, int min)` | Odczyt/zmiana minimum |
| `int sdlgui_range_slider_get_max(sdlgui_element_t e)` / `sdlgui_range_slider_set_max(sdlgui_element_t e, int max)` | Odczyt/zmiana maksimum |
| `void sdlgui_range_slider_set_wheel_step(sdlgui_element_t e, int step)` / `int sdlgui_range_slider_get_wheel_step(sdlgui_element_t e)` | Krok kółka myszy (min. 1) |
| `void sdlgui_range_slider_set_on_change(sdlgui_element_t e, sdlgui_callback_t cb, void* userdata)` | Callback przy zmianie którejkolwiek wartości |

### Cursor

Niestandardowy kursor rysowany jako overlay (ukrywa systemowy kursor).
Każdy stan ma własną teksturę (statyczną lub animowaną sprite-sheet).

```c
typedef enum {
    SDLGUI_CURSOR_NORMAL, SDLGUI_CURSOR_HOVER, SDLGUI_CURSOR_PRESSED,
    SDLGUI_CURSOR_DISABLED, SDLGUI_CURSOR_BUSY, SDLGUI_CURSOR_TEXT,
    SDLGUI_CURSOR_CUSTOM1, SDLGUI_CURSOR_CUSTOM2, SDLGUI_CURSOR_CUSTOM3
} sdlgui_cursor_state_t;
```

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_cursor_create(sdlgui_t gui)` | Tworzy kursor i instaluje go w GUI. Utworzenie kolejnego kursora **zastępuje i niszczy poprzedni** — stare uchwyty stają się nieważne |
| `void sdlgui_cursor_set_texture(sdlgui_element_t e, sdlgui_cursor_state_t state, const char* path, int hotspot_x, int hotspot_y)` | Ustawia statyczną teksturę stanu (obsługuje embedded assets; hotspot = punkt kliknięcia, domyślnie 0,0) |
| `void sdlgui_cursor_set_animated_texture(sdlgui_element_t e, sdlgui_cursor_state_t state, const char* path, int total_frames, int rows, float fps, int hotspot_x, int hotspot_y)` | Animowany sprite-sheet: `total_frames` klatek w `rows` wierszach (kolumny liczone automatycznie). `fps ≤ 0` = 12 fps. `total_frames ≤ 0` = tekstura statyczna |
| `void sdlgui_cursor_set_state(sdlgui_element_t e, sdlgui_cursor_state_t state)` / `int sdlgui_cursor_get_state(sdlgui_element_t e)` | Zmiana/odczyt bieżącego stanu |
| `void sdlgui_cursor_set_offset(sdlgui_element_t e, int offset_x, int offset_y)` / `void sdlgui_cursor_get_offset(sdlgui_element_t e, int* offset_x, int* offset_y)` | Przesunięcie rysowania od hotspotu |
| `void sdlgui_cursor_set_scale(sdlgui_element_t e, float scale)` / `float sdlgui_cursor_get_scale(sdlgui_element_t e)` | Skala (min. 0.1) |
| `void sdlgui_cursor_set_visible(sdlgui_element_t e, int visible)` / `int sdlgui_cursor_is_visible(sdlgui_element_t e)` | Widoczność (przy ukryciu przywracany jest systemowy kursor) |
| `void sdlgui_cursor_set_on_state_changed(sdlgui_element_t e, sdlgui_cursor_state_callback_t cb, void* userdata)` | Callback przy zmianie stanu |

### ShaderPanel (GPU)

Panel renderujący swoją zawartość przez shader fragmentowy (SPIR-V,
entry point `main`). Działa tylko na kontekście GPU (`sdlgui_create_gpu`);
na kontekście CPU renderuje się jak zwykły panel, a shadery są ignorowane.

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_shader_panel_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy panel shaderowy |
| `void sdlgui_shader_panel_set_shader(sdlgui_element_t e, const uint8_t* spirv_data, size_t spirv_size)` | Ustawia bytecode SPIR-V shadera fragmentowego (zastępuje poprzedni). `NULL`/puste dane są ignorowane |
| `void sdlgui_shader_panel_set_shader_enabled(sdlgui_element_t e, int enabled)` / `int sdlgui_shader_panel_is_shader_enabled(sdlgui_element_t e)` | Włącza/wyłącza shader (bez usuwania) |
| `void sdlgui_shader_panel_set_uniform_time(sdlgui_element_t e, float time)` | Uniform czasu (kanał x koloru wierzchołków) |
| `void sdlgui_shader_panel_set_uniform_mouse(sdlgui_element_t e, float x, float y)` | Uniform pozycji myszy (kanały y/z) |

### DialogBox

Modalny dialog (Panel + Label z komunikatem + przyciski). Wszystkie cztery
fabryki centrują dialog w viewporcie i dodają go do managera jako top-level
overlay (brak parametru `parent` — dialogi zawsze są top-level).
`width/height <= 0` wybiera domyślny rozmiar C++ (confirm/custom 400x150,
alert 350x120, with_title 400x180). `NULL` jako message/title/labelki daje
`""` (labele confirmu defaultują do `"Tak"`/`"Nie"`, alerta do `"OK"`).
`custom`/`with_title` z `button_count == 0` zwraca `NULL` + błąd.

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_dialog_box_create_confirm(sdlgui_t gui, const char* message, const char* yes_label, const char* no_label, sdlgui_dialog_confirm_callback_t cb, void* userdata, int width, int height)` | Dialog Tak/Nie; callback dostaje `confirmed = 1` dla przycisku 0, `0` wpp. (też przy Esc) |
| `sdlgui_element_t sdlgui_dialog_box_create_alert(sdlgui_t gui, const char* message, const char* ok_label, sdlgui_dialog_button_callback_t cb, void* userdata, int width, int height)` | Dialog z jednym przyciskiem; callback dostaje indeks (`-1` przy Esc) |
| `sdlgui_element_t sdlgui_dialog_box_create_custom(sdlgui_t gui, const char* message, const char** button_labels, size_t button_count, sdlgui_dialog_button_callback_t cb, void* userdata, int width, int height)` | Dialog z własnymi przyciskami |
| `sdlgui_element_t sdlgui_dialog_box_create_with_title(sdlgui_t gui, const char* title, const char* message, const char** button_labels, size_t button_count, sdlgui_dialog_button_callback_t cb, void* userdata, int width, int height)` | Jak custom + pasek tytułu |
| `void sdlgui_dialog_box_set_message(sdlgui_element_t e, const char* message)` | Zmiana komunikatu |
| `void sdlgui_dialog_box_set_title(sdlgui_element_t e, const char* title)` | Zmiana/utworzenie tytułu |
| `int sdlgui_dialog_box_get_last_clicked(sdlgui_element_t e)` | Indeks klikniętego przycisku (`-1` = brak / Esc) |
| `int sdlgui_dialog_box_get_type(sdlgui_element_t e)` | `0` = Confirm, `1` = Alert, `2` = Custom, `-1` przy błędzie |

### Modal base (wspólne dla dialogów)

Działa na każdym uchwycie dialogu (DialogBox, FileDialog, ColorDialog,
wynik MessageBox). Zły typ to no-op / bezpieczny default + komunikat w
`sdlgui_last_error()`.

| Funkcja | Opis |
|---------|------|
| `void sdlgui_dialog_close(sdlgui_element_t e)` | Zamyka dialog (usunięcie przy następnym `sdlgui_cleanup()`) |
| `int sdlgui_dialog_is_open(sdlgui_element_t e)` | Czy dialog jest otwarty |
| `void sdlgui_dialog_center(sdlgui_element_t e)` | Centruje dialog w viewporcie |

### FileDialog

Modalny picker plików (pasek tytułu + siatki katalogów/plików + pole nazwy
+ Open/Cancel). Wycentrowany, top-level, dodany do managera już przy
zwrocie. `NULL` jako title/start_path/filter daje `""` (pusty start path =
bieżący katalog roboczy, `"*"` / `"*.*"` = wszystkie pliki). Callback
odpala tylko przy potwierdzeniu z istniejącym plikiem (Open) lub niepustą
nazwą (Save); Esc/Cancel zamyka bez callbacka. `path` ważny tylko w trakcie
callbacka.

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_file_dialog_create_open(sdlgui_t gui, const char* title, const char* start_path, const char* filter, sdlgui_file_dialog_callback_t cb, void* userdata)` | Dialog otwierania |
| `sdlgui_element_t sdlgui_file_dialog_create_save(sdlgui_t gui, const char* title, const char* start_path, const char* filter, sdlgui_file_dialog_callback_t cb, void* userdata)` | Dialog zapisywania |
| `void sdlgui_file_dialog_set_current_path(sdlgui_element_t e, const char* path)` | Zmiana katalogu |
| `const char* sdlgui_file_dialog_get_current_path(sdlgui_element_t e)` | Bieżący katalog (ważny do następnego `set_current_path`) |
| `size_t sdlgui_file_dialog_get_current_path_buf(sdlgui_element_t e, char* buf, size_t buf_len)` | Jw. do bufora wywołującego |
| `const char* sdlgui_file_dialog_get_selected_file(sdlgui_element_t e)` | Wybrany plik |
| `size_t sdlgui_file_dialog_get_selected_file_buf(sdlgui_element_t e, char* buf, size_t buf_len)` | Jw. do bufora wywołującego |

### ColorDialog

Modalny picker koloru (6 suwaków RGB/HSV + HEX + podgląd old/new + 12
presetów + OK/Cancel). Rozmiar 460x560, wycentrowany, top-level.
`NULL` jako title daje `""`. Callback odpala tylko przy OK (przycisk lub
Enter); Cancel/Esc zamyka bez callbacka.

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_color_dialog_create(sdlgui_t gui, const char* title, SDL_Color initial, sdlgui_color_dialog_callback_t cb, void* userdata)` | Tworzy picker z kolorem początkowym |
| `void sdlgui_color_dialog_set_color(sdlgui_element_t e, SDL_Color color)` | Programowa zmiana koloru (odświeża suwaki/HEX/podgląd) |
| `SDL_Color sdlgui_color_dialog_get_color(sdlgui_element_t e)` | Bieżący kolor |
| `SDL_Color sdlgui_color_dialog_get_initial(sdlgui_element_t e)` | Kolor początkowy (podgląd "old") |

### MessageBox

Jednorazowe helpery (tworzą, centrują i pokazują nowy top-level dialog,
typ `"DialogBox"`). Callbacki opcjonalne (mogą być `NULL`). `show_question`
odpala `on_yes` przy "Tak" i `on_no` przy "Nie"/Esc; reszta odpala raz przy
kliknięciu lub Esc (traktowany jako dismissal).

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_message_box_show_info(sdlgui_t gui, const char* message, sdlgui_simple_callback_t cb, void* userdata)` | Informacja |
| `sdlgui_element_t sdlgui_message_box_show_error(sdlgui_t gui, const char* message, sdlgui_simple_callback_t cb, void* userdata)` | Błąd |
| `sdlgui_element_t sdlgui_message_box_show_warning(sdlgui_t gui, const char* message, sdlgui_simple_callback_t cb, void* userdata)` | Ostrzeżenie |
| `sdlgui_element_t sdlgui_message_box_show_question(sdlgui_t gui, const char* message, sdlgui_simple_callback_t on_yes, void* yes_userdata, sdlgui_simple_callback_t on_no, void* no_userdata)` | Pytanie Tak/Nie |
| `sdlgui_element_t sdlgui_message_box_show_custom(sdlgui_t gui, const char* title, const char* message, const char* button_text, sdlgui_simple_callback_t cb, void* userdata)` | Własny tytuł/przycisk |

## Callbacki

| Typ | Sygnatura | Używany przez |
|-----|-----------|---------------|
| `sdlgui_callback_t` | `void (*)(sdlgui_element_t element, void* userdata)` | Kliknięcia Button, zmiany Slider, zdarzenia TextInput |
| `sdlgui_bool_callback_t` | `void (*)(sdlgui_element_t element, int value, void* userdata)` | Checkbox (zmiana stanu), RadioButton |
| `sdlgui_size_callback_t` | `void (*)(sdlgui_element_t element, size_t row, void* userdata)` | ListView (klik/podwójne kliknięcie wiersza) |
| `sdlgui_index_text_callback_t` | `void (*)(sdlgui_element_t element, int index, const char* text, void* userdata)` | ComboBox, RadioGroup — **tekst ważny tylko w trakcie callbacka** |
| `sdlgui_cell_callback_t` | `void (*)(sdlgui_element_t element, size_t row, size_t col, void* userdata)` | StringGrid (komórka) |
| `sdlgui_timer_callback_t` | `void (*)(sdlgui_element_t element, void* userdata)` | Timery (`sdlgui_add_timer`) |
| `sdlgui_anim_callback_t` | `void (*)(void* userdata)` | Pętle i zakończenia animacji |
| `sdlgui_context_menu_callback_t` | `void (*)(void* userdata)` | Pozycje ContextMenu (bez elementu i indeksu) |
| `sdlgui_menu_command_callback_t` | `void (*)(sdlgui_element_t bar, const char* command, void* userdata)` | MenuBar — **command ważny tylko w trakcie callbacka** |
| `sdlgui_cursor_state_callback_t` | `void (*)(sdlgui_element_t element, sdlgui_cursor_state_t state, void* userdata)` | Cursor — zmiana stanu |
| `sdlgui_dialog_button_callback_t` | `void (*)(sdlgui_element_t element, int button_index, void* userdata)` | DialogBox alert/custom/with_title (`-1` = Esc) |
| `sdlgui_dialog_confirm_callback_t` | `void (*)(sdlgui_element_t element, int confirmed, void* userdata)` | DialogBox confirm (`1` = Tak, `0` = Nie/Esc) |
| `sdlgui_file_dialog_callback_t` | `void (*)(sdlgui_element_t element, const char* path, void* userdata)` | FileDialog — **path ważny tylko w trakcie callbacka** |
| `sdlgui_color_dialog_callback_t` | `void (*)(sdlgui_element_t element, SDL_Color color, void* userdata)` | ColorDialog (tylko OK) |
| `sdlgui_simple_callback_t` | `void (*)(void* userdata)` | MessageBox info/error/warning/custom/question |
| `sdlgui_grid_cell_id_callback_t` | `void (*)(sdlgui_element_t element, size_t row, size_t col, const char* id, void* userdata)` | StringGrid klik/podwójny klik/aktywacja z `WithId` — **id ważne tylko w trakcie callbacka** |
| `sdlgui_grid_edit_callback_t` | `void (*)(sdlgui_element_t element, size_t row, size_t col, const char* text, void* userdata)` | StringGrid zakończona edycja komórki — **text ważny tylko w trakcie callbacka** |
| `sdlgui_grid_edit_id_callback_t` | `void (*)(sdlgui_element_t element, size_t row, size_t col, const char* text, const char* id, void* userdata)` | StringGrid edycja z id wiersza — **text/id tylko w trakcie callbacka** |
| `sdlgui_grid_selection_callback_t` | `void (*)(sdlgui_element_t element, size_t start_row, size_t start_col, size_t end_row, size_t end_col, void* userdata)` | StringGrid zmiana zaznaczenia (zakres) |
| `sdlgui_grid_selection_id_callback_t` | `void (*)(..., size_t start_row, size_t start_col, size_t end_row, size_t end_col, const char* id, void* userdata)` | StringGrid zmiana zaznaczenia z id wiersza — **id tylko w trakcie callbacka** |
| `sdlgui_grid_cell_draw_hook_t` | `void (*)(sdlgui_element_t element, SDL_Renderer* renderer, size_t row, size_t col, const sdlgui_rect_t* rect, void* userdata)` | StringGrid hook rysowania komórki (rect = komórka w koordynatach okna, po tle/tekście przed nakładką zaznaczenia) |
| `sdlgui_row_id_callback_t` | `void (*)(sdlgui_element_t element, size_t row, const char* id, void* userdata)` | ListView callbacki `*WithId` — **id ważne tylko w trakcie callbacka** |
| `sdlgui_list_dialog_select_callback_t` | `void (*)(sdlgui_element_t element, const char* id, size_t index, void* userdata)` | ListDialog `on_select`/`on_selection_change` — **id ważne tylko w trakcie callbacka** |
| `sdlgui_pointer_callback_t` | `int (*)(sdlgui_element_t element, const sdlgui_pointer_event_t* event, void* userdata)` | Pointer/drag elementu; `1` konsumuje, `0` kontynuuje (hover: wynik ignorowany) |

Wzorzec ustawiania: `sdlgui_<widget>_set_on_<event>(element, cb, userdata)` —
`userdata` jest dowolnym wskaźnikiem przekazywanym z powrotem do callbacka
(może być `NULL`). `cb == NULL` czyści callback. W callbackach z `id`/`text`
wskaźniki są ważne **tylko podczas wywołania** (wewnętrzne kopie tymczasowe) —
skopiuj string, jeśli ma przetrwać callback.

## Ownership i czas życia uchwytów

- **`parent` w funkcjach create**: `NULL` = top-level (własność GUIManagera);
  nie-`NULL` = dziecko (własność rodzica, współrzędne względem rodzica).
- **Transfer własności**: `sdlgui_element_add_child`,
  `sdlgui_scroll_area_set_content` i
  `sdlgui_arc_container_add_child_at_angle` przenoszą element do nowego
  rodzica — po wywołaniu elementem zarządza rodzic.
- **Cursor**: `sdlgui_cursor_create` instaluje kursor w GUI (własność
  GUIManagera, nie jest top-level w `m_elements`). Kolejne
  `sdlgui_cursor_create` zastępuje i niszczy poprzedni.
- **Dialogi**: fabryki `sdlgui_dialog_box_*`, `sdlgui_file_dialog_*`,
  `sdlgui_color_dialog_*`, `sdlgui_list_dialog_*`/`sdlgui_choice_dialog_create`
  i `sdlgui_message_box_*` tworzą top-level overlay (własność GUIManagera,
  brak parametru `parent`; centrują w viewporcie i dodają do managera już przy
  zwrocie). `sdlgui_dialog_close()`/`sdlgui_dialog_close_with_result()`
  oznaczają do usunięcia (wykonane przez `sdlgui_cleanup()`); po zamknięciu +
  cleanup uchwyt staje się dangling jak każdy inny.
- **WorldView — zawartość Canvas2D**: `sdlgui_world_view_create_canvas_content`
  tworzy `Canvas2D` będący własnością widoku (jako dziecko przycinanego
  viewportu); `sdlgui_world_view_get_canvas_content` zwraca ten uchwyt (lub
  `NULL`). Nie oznaczaj go do usunięcia osobno i nie traktuj jako top-level —
  powtórne `create_canvas_content` zwraca ten sam canvas.
- **ListDialog/ChoiceDialog**: fabryka dodaje dialog jako top-level i ustawia
  fokus na `ListView`; `sdlgui_list_dialog_confirm`/`sdlgui_dialog_close`
  zamykają go (`cleanup()` usuwa element). Wynik czytaj z
  `sdlgui_list_dialog_get_selected_index`/`get_selected_id` lub (dla
  dziedziczonego `ModalDialog`) przed `cleanup()`.
- Uchwyt elementu jest surowym wskaźnikiem. Staje się **dangling** po:
  `sdlgui_element_mark_for_deletion()` + `sdlgui_cleanup()`, po
  `sdlgui_destroy()` oraz po zniszczeniu rodzica.
- Po `sdlgui_destroy()` wszystkie uchwyty elementów są nieważne.
- **Sprawdzanie**: `sdlgui_element_is_alive(gui, e)` mówi, czy uchwyt jest
  nadal zarejestrowany (test generacyjny — bezpieczny po zniszczeniu).
  Funkcje widgetów sprawdzają typ uchwytu: zły typ to no-op / bezpieczny
  default + komunikat w `sdlgui_last_error()` (pusty string = ostatnie
  wywołanie przeszło).
- **Generyczne tworzenie**: `sdlgui_create_widget(gui, parent, type, x, y,
  w, h)` buduje widget po nazwie przez współdzielony rejestr fabryki
  (`Panel`, `Button`, `Label`, `Checkbox`, `RadioButton`, `RadioGroup`,
  `Slider`, `RangeSlider`, `StringGrid`, `ListView`, `TextInput`,
  `TextArea`, `ComboBox`, `TabControl`, `AnimatedImage`, `Image`, `Canvas`,
  `Canvas2D`, `ProgressBar`, `ScrollArea`, `WorldView`, `ArcContainer`,
  `MenuBar`, `ListDialog`/`ChoiceDialog`; nieznany typ = `NULL` + błąd).
  Widget powstaje z domyślnymi propsami — konfiguracja dalej przez API
  typowe dla danego typu. `ListDialog`/`ChoiceDialog` jest dialogiem
  modalnym — twórz go jako top-level (`parent = NULL`).

## Zwracane stringi

Funkcje zwracające `const char*` dają wskaźnik do wewnętrznego `std::string`:

| Funkcja | Ważność wskaźnika |
|---------|-------------------|
| `sdlgui_label_get_text` | do następnego `sdlgui_label_set_text` na tym elemencie |
| `sdlgui_text_input_get_text` | do następnego `sdlgui_text_input_set_text` |
| `sdlgui_text_area_get_text` | do następnego `sdlgui_text_area_set_text` |
| `sdlgui_list_view_get_item_text` | do modyfikacji/usunięcia pozycji |
| `sdlgui_file_dialog_get_current_path` | do następnego `set_current_path` |
| `sdlgui_file_dialog_get_selected_file` | do następnej zmiany selekcji |
| `sdlgui_string_grid_get_cell` | do modyfikacji/wyczyszczenia komórki |
| `sdlgui_element_get_id` | do następnej modyfikacji ID |
| `sdlgui_element_get_type` | stały (nazwa typu) |
| `sdlgui_text_area_get_font_path` | kopia thread-local; ważna do następnego wywołania gettera fontu na tym wątku (`""` przy błędzie) |
| `sdlgui_string_grid_get_row_id` | kopia thread-local; ważna do następnego wywołania gettera id wiersza na tym wątku |
| `sdlgui_list_view_get_item_id` | kopia thread-local; ważna do następnego wywołania gettera id itemu na tym wątku |
| `sdlgui_list_dialog_get_title` / `get_prompt` | kopia thread-local; ważna do następnego wywołania odpowiedniego gettera na tym wątku (`""` przy błędzie) |
| `sdlgui_list_dialog_get_selected_id` | kopia thread-local; ważna do następnego wywołania gettera id na tym wątku; `NULL` gdy brak wyboru |
| `sdlgui_row_meta_t.id` / `.icon` (gettery meta) | kopia thread-local; ważna do następnego wywołania gettera metadata na tym wątku (`NULL` gdy puste) |
| `sdlgui_cell_meta_t.icon` (getter) | jak wyżej (`NULL` gdy puste) |
| `text` w `sdlgui_index_text_callback_t` | tylko w trakcie callbacka |
| `id` w callbackach `*_with_id` / `sdlgui_grid_cell_id_callback_t` / `sdlgui_row_id_callback_t` / `sdlgui_list_dialog_select_callback_t` | tylko w trakcie callbacka |
| `text` w `sdlgui_grid_edit_callback_t` / `sdlgui_grid_edit_id_callback_t` | tylko w trakcie callbacka |

Nie zapisuj tych wskaźników na później — skopiuj string, jeśli ma przetrwać
kolejną operację. Bezpieczna alternatywa: warianty `*_buf` kopiujące do
bufora wywołującego (NUL-terminowane, obcinane przy za małym buforze,
zwracają liczbę bajtów bez NUL-a):

- `sdlgui_label_get_text_buf()`, `sdlgui_text_input_get_text_buf()`,
  `sdlgui_text_area_get_text_buf()`, `sdlgui_text_area_get_font_path_buf()`
- `sdlgui_list_view_get_item_text_buf()`, `sdlgui_list_view_get_item_id_buf()`,
  `sdlgui_combo_box_get_item_text_buf()`
- `sdlgui_string_grid_get_row_id_buf()`
- `sdlgui_list_dialog_get_title_buf()`, `sdlgui_list_dialog_get_prompt_buf()`,
  `sdlgui_list_dialog_get_selected_id_buf()`
- `sdlgui_file_dialog_get_current_path_buf()`,
  `sdlgui_file_dialog_get_selected_file_buf()`

## Kompilacja i linkowanie

Kompilacja pliku C (nagłówek jest czystym C11):

```
gcc -std=c11 -pedantic-errors -c main.c -o main.o
```

Biblioteka `libsdl_gui.so` jest skompilowana w C++, więc **finalne
linkowanie musi przejść przez linker C++** (lub `gcc` z `-lstdc++`):

```
g++ main.o -L. -lsdl_gui -lSDL3 -lSDL3_image -lSDL3_ttf -o app
```

Flag kompilacji dla SDL dostarcza `pkg-config`:

```
gcc -std=c11 -pedantic-errors $(pkg-config --cflags sdl3 sdl3-image sdl3-ttf) -c main.c -o main.o
g++ main.o -L. -lsdl_gui $(pkg-config --libs sdl3 sdl3-image sdl3-ttf) -o app
```

Wersja statyczna: `libsdl_gui.a` (te same biblioteki SDL w kolejności
linkowania).

## Przykład w czystym C

```c
#include "sdl_gui.h"
#include <stdbool.h>
#include <stdio.h>

static void on_click(sdlgui_element_t element, void* userdata) {
    sdlgui_label_set_text((sdlgui_element_t)userdata, "Kliknięto!");
}

static void on_slider(sdlgui_element_t element, void* userdata) {
    char buf[32];
    snprintf(buf, sizeof buf, "Wartość: %d", sdlgui_slider_get_value(element));
    sdlgui_label_set_text((sdlgui_element_t)userdata, buf);
}

int main(void) {
    sdlgui_t gui = sdlgui_create("C API Demo", 640, 480, 1);
    if (!gui) return 1;
    sdlgui_theme_dark(gui);

    sdlgui_element_t status = sdlgui_label_create(gui, NULL, 200, 20, "Witaj", -1);

    sdlgui_element_t btn = sdlgui_button_create(gui, NULL, 20, 20, 140, 36, "Kliknij");
    sdlgui_button_set_on_click(btn, on_click, status);

    sdlgui_element_t slider = sdlgui_slider_create(
        gui, NULL, 20, 80, 160, 28, 0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);
    sdlgui_slider_set_on_change(slider, on_slider, status);

    sdlgui_element_t check = sdlgui_checkbox_create(gui, NULL, 20, 130, 24, 24);
    sdlgui_checkbox_set_checked(check, 1);

    bool quit = false;
    SDL_Event e;
    while (!quit) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                quit = true;
            } else if (sdlgui_process_event(gui, &e)) {
                /* zdarzenie obsłużone przez GUI — ignoruj */
            } else if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                sdlgui_handle_resize(gui, e.window.data1, e.window.data2);
            }
        }
        sdlgui_update(gui);
        sdlgui_cleanup(gui);
        SDL_SetRenderDrawColor(sdlgui_get_renderer(gui), 40, 42, 54, 255);
        SDL_RenderClear(sdlgui_get_renderer(gui));
        sdlgui_render(gui);
        SDL_RenderPresent(sdlgui_get_renderer(gui));
    }

    sdlgui_destroy(gui);
    return 0;
}
```

Kolejność w pętli jest taka sama jak w C++: `process_event` → `update` →
`cleanup` → `render`. Pominięcie `update()` psuje tooltipy, pominięcie
`cleanup()` powoduje wyciek elementów.

## Parity P0/P1 (CivLin)

### Geometria, drzewo, widoczność, focus

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_get_rect(sdlgui_element_t e, sdlgui_rect_t* out)` | Prostokąt lokalny (`x/y` = pozycja względem rodzica) |
| `void sdlgui_element_get_absolute_rect(sdlgui_element_t e, sdlgui_rect_t* out)` | Prostokąt w oknie (`getAbsolutePosition()` + rozmiar) |
| `int sdlgui_element_get_visible(sdlgui_element_t e)` | Widoczność samego elementu |
| `int sdlgui_element_is_shown(sdlgui_element_t e)` | Widoczność efektywna: element **i wszyscy przodkowie** |
| `int sdlgui_element_get_enabled(sdlgui_element_t e)` | Flaga enabled |
| `sdlgui_element_t sdlgui_element_get_parent(sdlgui_element_t e)` | Rodzic lub `NULL` |
| `size_t sdlgui_element_get_child_count(sdlgui_element_t e)` | Liczba dzieci |
| `sdlgui_element_t sdlgui_element_get_child(sdlgui_element_t e, size_t i)` | Dziecko; poza zakresem `NULL` + `last_error` |
| `sdlgui_element_t sdlgui_element_find_by_id(sdlgui_element_t e, const char* id)` | DFS w poddrzewie (self + dzieci) |
| `int sdlgui_element_request_focus(sdlgui_element_t e)` | `1`/`0`; odrzuca disabled i ukryte (także przez przodka) |
| `sdlgui_element_t sdlgui_get_focused_element(sdlgui_t gui)` | Aktualny fokus lub `NULL` |
| `void sdlgui_focus_next(sdlgui_t gui, int forward)` | Następny/poprzedni fokusowalny element |
| `void sdlgui_get_window_rect(sdlgui_t gui, sdlgui_rect_t* out)` | `{0,0,window_w,window_h}` |

`sdlgui_rect_t` to `{ int x, y, w, h; }`. Recty są aktualne po
`updateLayout`/resize — elementy dodane przez `add_child` już go przeszły.

### Control ID

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_set_control_id(sdlgui_element_t e, int id)` | Zakres `0..0xffff`; poza zakresem błąd, bez zmiany |
| `int sdlgui_element_get_control_id(sdlgui_element_t e)` | `-1` = nieustawiony |
| `sdlgui_element_t sdlgui_element_find_by_control_id(sdlgui_element_t e, int id)` | DFS w poddrzewie, pierwsze trafienie |

### Metryki tekstu i Label

| Funkcja | Opis |
|---------|------|
| `int sdlgui_measure_text(sdlgui_t, const char*, int font_size, int* w, int* h, int* line_h)` | Dzieli po `\n`; `w` = najszersza linia, `h` = linie × `line_height`; pusty tekst → `0/line_height` |
| `int sdlgui_get_font_metrics(sdlgui_t, int font_size, int* line_h, int* ascent, int* descent)` | Metryki fontu domyślnego motywu |
| `void sdlgui_label_set_alignment(sdlgui_element_t e, int h, int v)` | `h`: 0=left,1=center,2=right; `v`: 0=top,1=middle,2=bottom |
| `void sdlgui_label_set_font_size(sdlgui_element_t e, int font_size)` | `-1` = rozmiar z motywu |
| `size_t sdlgui_button_get_label_buf(sdlgui_element_t e, char* buf, size_t len)` | Etykieta przycisku do bufora wywołującego |

`font_size <= 0` w `measure_text`/`get_font_metrics` oznacza rozmiar z
domyślnego stylu motywu.

### MenuBar: integer command id

| Funkcja | Opis |
|---------|------|
| `sdlgui_menu_item_t sdlgui_menu_item_add_item_id(parent, text, id)` | Item z `commandId` |
| `void sdlgui_menu_bar_set_on_command_id(bar, cb, userdata)` | Handler `(bar, int id, userdata)` |
| `void sdlgui_menu_item_set_text(item, text)` | Zmiana tekstu odświeża metryki popupu |
| `size_t sdlgui_menu_item_get_text_buf(item, buf, len)` | Tekst itemu do bufora |
| `sdlgui_menu_item_t sdlgui_menu_item_find_by_id(bar, id)` | DFS po podmenu; `NULL` + `last_error` |

Kolejność aktywacji: `action` → `commandId` → string `command`.

### Kursor: surface i kursor systemowy

| Funkcja | Opis |
|---------|------|
| `void sdlgui_cursor_set_surface(e, state, SDL_Surface*, hx, hy)` | Kopiuje piksele do tekstury; surface pozostaje własnością wywołującego; wraca do trybu overlay |
| `void sdlgui_cursor_set_system(e, SDL_SystemCursor)` | Pokazuje kursor systemowy, wyłącza overlay |
| `int sdlgui_cursor_is_system(e)` | `1` w trybie systemowym |

### Hooki draw/event i CustomControl

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_set_draw_hook(e, phase, cb, userdata)` | `BEFORE/REPLACE/AFTER`; każdy hook wymusza direct render (bez cache) |
| `void sdlgui_element_clear_draw_hooks(e)` | Usuwa wszystkie fazy |
| `void sdlgui_element_set_event_hook(e, cb, userdata)` | Przed propagacją do dzieci; `1` konsumuje |
| `void sdlgui_element_clear_event_hook(e)` | Usuwa hook |
| `void sdlgui_element_notify_command(e, int id)` | `WM_COMMAND` do najbliższego `FormDialog` |
| `sdlgui_element_t sdlgui_custom_control_create(gui, parent, x,y,w,h, paint, event, userdata)` | Fokusowalny owner-draw panel |

Callback draw dostaje renderer, prostokąt lokalny `{0,0,w,h}` i clip
przodków w współrzędnych lokalnych (rysowanie lokalne). Element z hookiem
nie używa cache'u; rotacja + hook to udokumentowane ograniczenie.

### FormDialog i runner modalny

| Funkcja | Opis |
|---------|------|
| `sdlgui_form_create(gui, title, x,y,w,h)` | Nowy formularz (overlay, top-level) |
| `sdlgui_form_add_widget(form, id, child)` | Przepina element top-level + nadaje control id |
| `sdlgui_form_add_static(form, id, text, x,y,w,h)` | Tworzy i rejestruje `Label` |
| `sdlgui_form_add_button(form, id, text, x,y,w,h)` | Tworzy i rejestruje `Button` (podłącza `on_command(id)`) |
| `sdlgui_form_add_edit(form, id, text, x,y,w,h)` | Tworzy i rejestruje `TextInput` |
| `sdlgui_form_add_custom(form, id, x,y,w,h)` | Tworzy i rejestruje `CustomControl` |
| `sdlgui_form_find_item(form, id)` | Element po control id |
| `sdlgui_form_get_item_rect(form, id, out)` | Prostokąt lokalny itemu |
| `sdlgui_form_set_item_visible(form, id, visible)` | Widoczność itemu (`1`/`0`) |
| `sdlgui_form_set_item_enabled(form, id, enabled)` | Aktywność itemu (`1`/`0`) |
| `sdlgui_form_set_item_text(form, id, text)` | Tekst itemu (przywraca przypisany rect — `Label` nie ucieka z auto-size) |
| `sdlgui_form_set_item_rect(form, id, x,y,w,h)` | Prostokąt itemu |
| `sdlgui_form_end(form, result)` / `sdlgui_form_get_result` / `sdlgui_form_is_closed` | Wynik i stan |
| `sdlgui_form_set_on_command(form, cb, userdata)` | `(form, id, userdata)` |
| `sdlgui_form_create_from_items(...)` | Budowa z `sdlgui_form_item_desc_t[]` |
| `void sdlgui_dialog_close_with_result(e, result)` | Działa na dowolnym `ModalDialog` |
| `int sdlgui_modal_run(gui, dialog, opts, result_out)` | Pętla modalna |

`sdlgui_modal_options_t`: `keep_background`, `clear_r/g/b`, `cancel_key`,
`cancel_result`, `frame_cb`, `event_filter`, `userdata`. Runner pompuje
`SDL_PollEvent` → `process_event` → `update` → `cleanup` → render/present aż
do zamknięcia dialogu; wynik jest kopiowany **przed** `cleanup()`. Działa
też z `sdlgui_attach()`.

### MenuList

| Funkcja | Opis |
|---------|------|
| `sdlgui_menu_list_create(gui, parent, x,y,w,h, title, items, count)` | Lista modalna (`sdlgui_menu_list_item_t`) |
| `sdlgui_menu_list_set_columns(e, n)` | Pozycje w wierszu (row-major) |
| `sdlgui_menu_list_set_title_width(e, px)` | Minimalna szerokość nagłówka |
| `sdlgui_menu_list_set_disabled_mask(e, uint32_t)` | Bit `i` wyłącza pozycję `i` |
| `sdlgui_menu_list_set_preselect(e, id)` | Preselekcja po id |
| `sdlgui_menu_list_set_cancel_id(e, id)` | Id zwracane przez Esc |
| `sdlgui_menu_list_set_timer_ms(e, ms)` | Timer (0 = wyłączony) |
| `int sdlgui_menu_list_get_selected_id(e)` | Ostatni wybór / id anulowania |
| `sdlgui_menu_list_set_on_select(e, cb, userdata)` | Klik/Enter/Esc |
| `sdlgui_menu_list_set_row_callback(e, cb, userdata)` | Własny render wiersza |
| `sdlgui_menu_list_set_on_tick(e, cb, userdata)` | Callback timera |

### TextInput: limit i filtr

| Funkcja | Opis |
|---------|------|
| `void sdlgui_text_input_set_max_length(e, size_t)` | Limit w znakach UTF-8 (0 = brak) |
| `void sdlgui_text_input_set_char_filter(e, cb, userdata)` | Filtr per codepoint (wpisywanie i wklejanie) |
| `void sdlgui_text_input_set_on_key(e, cb, userdata)` | Hook klawisza przed edycją; `1` konsumuje |
| `void sdlgui_text_input_set_cursor_pos(e, size_t)` | Pozycja kursora w znakach |
| `void sdlgui_text_input_set_selection(e, start, end)` | Selekcja w znakach, przycinana |

`locked` nadal wygrywa: zablokowany input nie woła `on_key` i nie przyjmuje
wpisywania.

### Label: zawijanie, auto-wysokość i preferred size

| Funkcja | Opis |
|---------|------|
| `void sdlgui_label_set_wrap_width(sdlgui_element_t e, int wrap_width)` | Zawijanie do `wrap_width` px; `<= 0` wyłącza. Przelicza rozmiar |
| `int sdlgui_label_get_wrap_width(sdlgui_element_t e)` | Bieżąca szerokość zawijania (`0` = brak/nieustawiona) |
| `void sdlgui_label_set_auto_height(sdlgui_element_t e, int enabled)` | Auto-wysokość zawijanego labela (domyślnie włączona) |
| `int sdlgui_label_is_auto_height(sdlgui_element_t e)` | `1` gdy auto-wysokość włączona |
| `int sdlgui_label_get_preferred_size(sdlgui_element_t e, int max_width, int* out_w, int* out_h)` | Czysty pomiar (bez mutacji): `max_width > 0` dodaje ograniczenie zawijania; `<= 0` bez ograniczenia; `out_*` mogą być `NULL`. `1` = sukces (wymiary), `0` = błąd (zera + `last_error`) |

`set_wrap_width`/`set_auto_height` wpływają na rozmiar i cache labela;
`get_preferred_size` używa tych samych reguł co rysowanie, ale nie zmienia
stanu widgetu.

### TextArea: font motywu, pasek przewijania i gettery fontu

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_text_area_create_theme(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Wariant z fontem z composed style/motywu (rozwiązywany dynamicznie, fallback do fontu motywu) |
| `void sdlgui_text_area_set_scrollbar_visible(sdlgui_element_t e, int visible)` | `1` wymusza pionowy pasek, `0` wyłącza (domyślnie auto przy overflow) |
| `int sdlgui_text_area_is_scrollbar_visible(sdlgui_element_t e)` | Czy pasek jest aktualnie widoczny |
| `int sdlgui_text_area_get_scroll_range(sdlgui_element_t e)` | Maksymalne przesunięcie w pikselach (`0` gdy treść się mieści) |
| `int sdlgui_text_area_get_scroll_offset(sdlgui_element_t e)` | Bieżące przesunięcie pionowe |
| `void sdlgui_text_area_set_scroll_offset(sdlgui_element_t e, int offset)` | Ustawia przesunięcie (clamp do `0..range`) |
| `void sdlgui_text_area_get_scrollbar_track_rect(sdlgui_element_t e, sdlgui_rect_t* out)` | Geometryczny prostokąt toru paska w koordynatach lokalnych widgetu |
| `void sdlgui_text_area_get_scrollbar_thumb_rect(sdlgui_element_t e, sdlgui_rect_t* out)` | Geometryczny prostokąt uchwytu w koordynatach lokalnych widgetu |
| `const char* sdlgui_text_area_get_font_path(sdlgui_element_t e)` | Efektywna ścieżka fontu (kopia thread-local, `""` przy błędzie) |
| `size_t sdlgui_text_area_get_font_path_buf(sdlgui_element_t e, char* buf, size_t buf_len)` | Jw. do bufora wywołującego |
| `int sdlgui_text_area_get_font_size(sdlgui_element_t e)` | Efektywny rozmiar fontu w pikselach |

Istniejące `sdlgui_text_area_create(..., font_path, font_size)` nadal przyjmuje
jawny font; wariant `_create_theme` nie ma parametrów fontu. `setScrollbarVisible(true)`
wymusza pasek także bez overflow; powrót do trybu auto nie jest dostępny.

### StringGrid / ListView: wiersze, metadata i callbacki

```c
typedef struct {
    const char* id;
    int enabled;
    int selected;
    int current;
    int has_background;
    SDL_Color background;
    int has_text_color;
    SDL_Color text_color;
    const char* icon;
} sdlgui_row_meta_t;

typedef struct {
    const char* const* cells;
    size_t cell_count;
    sdlgui_row_meta_t meta;
} sdlgui_grid_row_t;

typedef struct {
    const char* text;
    sdlgui_row_meta_t meta;
} sdlgui_list_view_item_t;

typedef struct {
    int has_background;
    SDL_Color background;
    int has_text_color;
    SDL_Color text_color;
    const char* icon;
} sdlgui_cell_meta_t;
```

Konwencje metadata: `id`/`icon` `NULL` lub `""` czyści (C API jawnie ustawia
puste id wiersza); `enabled` jest brane dosłownie — **`0` wyłącza wiersz**,
więc struktury zerowane trzeba wypełnić `enabled = 1` dla zwykłych wierszy
(`meta == NULL` daje domyślne `enabled = 1`); kolory działają tylko gdy
`has_background`/`has_text_color` są różne od zera; `text` `NULL`/`""` →
pusty. Stringi są kopiowane przy zapisie. Gettery `*_meta` zwracają `id`/`icon`
jako kopie thread-local (ważne do następnego wywołania gettera metadata na tym
wątku; `NULL` gdy puste).

#### StringGrid — wiersze zbiorczo

| Funkcja | Opis |
|---------|------|
| `void sdlgui_string_grid_set_rows(sdlgui_element_t e, const sdlgui_grid_row_t* rows, size_t row_count)` | Zastępuje wszystkie wiersze (teksty + metadata); liczba kolumn rośnie do najszerszego wiersza (nie maleje); `meta` zerowane/null = defaults |
| `void sdlgui_string_grid_set_row(sdlgui_element_t e, size_t row, const char* const* cells, size_t cell_count, const sdlgui_row_meta_t* meta)` | Nadpisuje komórki i metadata istniejącego wiersza (`meta == NULL` = defaults z `enabled=1`; puste `id`/`icon` czyści) |
| `void sdlgui_string_grid_insert_row(sdlgui_element_t e, size_t row, const char* const* cells, size_t cell_count, const sdlgui_row_meta_t* meta)` | Wstawia wiersz na pozycji `row` (poza zakresem = na końcu) |
| `void sdlgui_string_grid_remove_row(sdlgui_element_t e, size_t row)` | Usuwa wiersz i jego metadata (koryguje zaznaczenie) |

`cells` musi być nie-`NULL` gdy `cell_count > 0` (inaczej błąd w
`last_error` i brak zmiany). `selected`/`current` w metadata zaznaczają wiersz
przy zapisie (`set_rows`/`set_row`/`insert_row`).

#### StringGrid — metadata wierszy i komórek

| Funkcja | Opis |
|---------|------|
| `void sdlgui_string_grid_set_row_meta(e, size_t row, const sdlgui_row_meta_t* meta)` | Ustawia pełne metadata wiersza (puste `id`/`icon` czyści; `meta == NULL` = defaults z `enabled=1`) |
| `int sdlgui_string_grid_get_row_meta(e, size_t row, sdlgui_row_meta_t* out)` | `1` = wypełnione, `0` = błąd/zły indeks/`NULL` |
| `void sdlgui_string_grid_set_row_id(e, size_t row, const char* id)` | Identyfikator wiersza dla callbacków `WithId` |
| `const char* sdlgui_string_grid_get_row_id(e, size_t row)` | Kopia thread-local (`""` przy błędzie) |
| `size_t sdlgui_string_grid_get_row_id_buf(e, size_t row, char* buf, size_t buf_len)` | Jw. do bufora |
| `void sdlgui_string_grid_set_row_enabled(e, size_t row, int enabled)` / `int sdlgui_string_grid_is_row_enabled(e, size_t row)` | Włącz/wyłącz wiersz (wyłączenie zaznaczonego czyści zaznaczenie) |
| `void sdlgui_string_grid_set_row_selected(e, size_t row, int selected)` / `int sdlgui_string_grid_is_row_selected(e, size_t row)` | Zaznaczenie wiersza (respektuje `enabled`) |
| `void sdlgui_string_grid_set_current_row(e, size_t row)` / `int sdlgui_string_grid_is_row_current(e, size_t row)` | Bieżący/aktywny wiersz |
| `void sdlgui_string_grid_set_row_background_color(e, size_t row, int has_color, SDL_Color color)` | Tło wiersza; `has_color == 0` czyści override |
| `void sdlgui_string_grid_set_row_text_color(e, size_t row, int has_color, SDL_Color color)` | Kolor tekstu wiersza; `0` czyści |
| `void sdlgui_string_grid_set_row_icon(e, size_t row, const char* icon)` | Ikona wiersza (`NULL`/`""` czyści) |
| `void sdlgui_string_grid_set_cell_meta(e, size_t row, size_t col, const sdlgui_cell_meta_t* meta)` | Pełne metadata komórki |
| `int sdlgui_string_grid_get_cell_meta(e, size_t row, size_t col, sdlgui_cell_meta_t* out)` | `1` = wypełnione, `0` = błąd/zły indeks/`NULL` |
| `void sdlgui_string_grid_set_cell_background_color(e, size_t row, size_t col, int has_color, SDL_Color color)` / `void sdlgui_string_grid_set_cell_text_color(e, size_t row, size_t col, int has_color, SDL_Color color)` | Kolor komórki; `0` czyści |
| `void sdlgui_string_grid_set_cell_icon(e, size_t row, size_t col, const char* icon)` | Ikona komórki (`NULL`/`""` czyści) |

#### StringGrid — callbacki i hook rysowania

| Funkcja | Opis |
|---------|------|
| `void sdlgui_string_grid_set_on_cell_click_with_id(e, sdlgui_grid_cell_id_callback_t cb, void* userdata)` | Kliknięcie komórki z `id` wiersza |
| `void sdlgui_string_grid_set_on_cell_double_click_with_id(e, sdlgui_grid_cell_id_callback_t cb, void* userdata)` | Dwuklik komórki z `id` wiersza |
| `void sdlgui_string_grid_set_on_cell_edit(e, sdlgui_grid_edit_callback_t cb, void* userdata)` | Zakończona edycja komórki (`text` tylko w callbacku) |
| `void sdlgui_string_grid_set_on_cell_edit_with_id(e, sdlgui_grid_edit_id_callback_t cb, void* userdata)` | Zakończona edycja z `id` wiersza |
| `void sdlgui_string_grid_set_on_selection_change(e, sdlgui_grid_selection_callback_t cb, void* userdata)` | Zmiana zaznaczenia (zakres `start..end`) |
| `void sdlgui_string_grid_set_on_selection_change_with_id(e, sdlgui_grid_selection_id_callback_t cb, void* userdata)` | Zmiana zaznaczenia z `id` wiersza |
| `void sdlgui_string_grid_set_on_cell_activate(e, sdlgui_cell_callback_t cb, void* userdata)` | Aktywacja komórki (Enter/dwuklik) |
| `void sdlgui_string_grid_set_on_cell_activate_with_id(e, sdlgui_grid_cell_id_callback_t cb, void* userdata)` | Aktywacja z `id` wiersza |
| `void sdlgui_string_grid_set_cell_draw_hook(e, sdlgui_grid_cell_draw_hook_t hook, void* userdata)` | Hook rysowania komórki; `NULL` czyści |
| `void sdlgui_string_grid_clear_cell_draw_hook(e)` | Usuwa hook |
| `int sdlgui_string_grid_has_cell_draw_hook(e)` | `1` gdy hook ustawiony |

Hook rysowania jest wołany dla każdej rysowanej komórki po tle i domyślnym
tekście/ikonie, a przed nakładką zaznaczenia; clip obszaru komórek jest już
aktywny, a `rect` komórki jest przycięty do komórki (koordynaty okna, w
`StringGrid` rysowanym direct). Może dorysować nakładkę lub dekorację.

#### ListView — itemy i zaznaczenie

| Funkcja | Opis |
|---------|------|
| `void sdlgui_list_view_add_item_ex(e, const sdlgui_list_view_item_t* item)` | Dopisuje item (tekst + metadata; `item == NULL` = pusty/defaults) |
| `void sdlgui_list_view_insert_item_ex(e, size_t index, const sdlgui_list_view_item_t* item)` | Wstawia item na pozycji (poza zakresem = koniec) |
| `void sdlgui_list_view_update_item(e, size_t index, const sdlgui_list_view_item_t* item)` | Zastępuje tekst i metadata istniejącego itemu |
| `void sdlgui_list_view_set_item_meta(e, size_t index, const sdlgui_row_meta_t* meta)` | Zastępuje metadata (puste id/icon czyści) |
| `void sdlgui_list_view_set_items(e, const sdlgui_list_view_item_t* items, size_t count)` | Zastępuje całą listę; `items == NULL` przy `count > 0` → błąd |
| `void sdlgui_list_view_set_item_enabled(e, size_t index, int enabled)` / `int sdlgui_list_view_is_item_enabled(e, size_t index)` | Włącz/wyłącz item |
| `void sdlgui_list_view_set_item_id(e, size_t index, const char* id)` | Identyfikator itemu |
| `const char* sdlgui_list_view_get_item_id(e, size_t index)` | Kopia thread-local (`""` przy błędzie) |
| `size_t sdlgui_list_view_get_item_id_buf(e, size_t index, char* buf, size_t buf_len)` | Jw. do bufora |
| `void sdlgui_list_view_set_current_item(e, size_t index)` / `int sdlgui_list_view_is_item_current(e, size_t index)` | Bieżący item |
| `void sdlgui_list_view_set_item_background_color(e, size_t index, int has_color, SDL_Color color)` / `void sdlgui_list_view_set_item_text_color(e, size_t index, int has_color, SDL_Color color)` | Kolor itemu; `0` czyści |
| `void sdlgui_list_view_set_item_icon(e, size_t index, const char* icon)` | Ikona itemu (`NULL`/`""` czyści) |
| `void sdlgui_list_view_set_selected_row(e, size_t row)` | Programowe zaznaczenie wiersza (respektuje `enabled`) |
| `int sdlgui_list_view_get_selected_row(e)` | Zaznaczony wiersz lub `-1` |
| `void sdlgui_list_view_clear_selection(e)` | Czyści zaznaczenie |

`selected`/`current` w metadata zaznaczają item przy `add_item_ex`/`insert_item_ex`/
`update_item`/`set_item_meta`/`set_items`.

#### ListView — callbacki

| Funkcja | Opis |
|---------|------|
| `void sdlgui_list_view_set_on_row_activate(e, sdlgui_size_callback_t cb, void* userdata)` | Aktywacja (dwuklik / Enter na zaznaczonym włączonym) |
| `void sdlgui_list_view_set_on_row_click_with_id(e, sdlgui_row_id_callback_t cb, void* userdata)` | Kliknięcie wiersza z `id` |
| `void sdlgui_list_view_set_on_row_double_click_with_id(e, sdlgui_row_id_callback_t cb, void* userdata)` | Dwuklik wiersza z `id` |
| `void sdlgui_list_view_set_on_row_activate_with_id(e, sdlgui_row_id_callback_t cb, void* userdata)` | Aktywacja wiersza z `id` |
| `void sdlgui_list_view_set_on_row_selection_change(e, sdlgui_size_callback_t cb, void* userdata)` | Zmiana zaznaczenia wiersza |
| `void sdlgui_list_view_set_on_row_selection_change_with_id(e, sdlgui_row_id_callback_t cb, void* userdata)` | Zmiana zaznaczenia z `id` |

Warianty `*WithId` są niezależne od zwykłych (można ustawić oba). Wiersze
wyłączone są pomijane przez mysz, klawiaturę, typeahead i programowe
zaznaczanie.

### Canvas2D

```c
typedef struct {
    float scale;
    float offset_x;
    float offset_y;
} sdlgui_view_transform_t;
```

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_canvas2d_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy `Canvas2D` (direct-render, retencjonowana lista komend) |
| `void sdlgui_canvas2d_clear(sdlgui_element_t e)` | Czyści listę komend i oznacza brudną |
| `size_t sdlgui_canvas2d_get_command_count(sdlgui_element_t e)` | Liczba komend |
| `int sdlgui_canvas2d_has_commands(sdlgui_element_t e)` | Czy lista niepusta |
| `void sdlgui_canvas2d_fill_rect(e, float x, float y, float w, float h, SDL_Color color, float opacity)` | Wypełniony prostokąt |
| `void sdlgui_canvas2d_stroke_rect(e, float x, float y, float w, float h, SDL_Color color, float thickness, float opacity)` | Obramowanie prostokąta |
| `void sdlgui_canvas2d_line(e, float x1, float y1, float x2, float y2, SDL_Color color, float thickness, float opacity)` | Odcinek |
| `void sdlgui_canvas2d_polyline(e, const SDL_FPoint* points, size_t count, SDL_Color color, float thickness, int closed, float opacity)` | Łamana; punkty kopiowane, `points == NULL`/`count == 0` = no-op |
| `void sdlgui_canvas2d_text(e, float x, float y, const char* text, SDL_Color color, int font_size, const char* font_path, float opacity)` | Tekst; `text == NULL` → `""`; `font_size <= 0`/`font_path == NULL`/`""` → styl motywu |
| `void sdlgui_canvas2d_image(e, float x, float y, float w, float h, const char* path, float opacity)` | Obrazek z pliku (ścieżka ładowana leniwie przez `TextureManager`) |
| `void sdlgui_canvas2d_push_clip(e, float x, float y, float w, float h)` / `void sdlgui_canvas2d_pop_clip(e)` | Stos clipów (transform-aware; zbędny pop = no-op) |
| `void sdlgui_canvas2d_push_transform(e, float translate_x, float translate_y, float scale_x, float scale_y)` / `void sdlgui_canvas2d_pop_transform(e)` | Stos transformacji lokalnych |
| `void sdlgui_canvas2d_set_on_paint(e, sdlgui_callback_t cb, void* userdata)` | Hook przebudowy listy, gdy brudna; `NULL` czyści |
| `void sdlgui_canvas2d_set_on_rebuild(e, sdlgui_callback_t cb, void* userdata)` | Alias `set_on_paint` |
| `void sdlgui_canvas2d_mark_dirty(e)` | Oznacza listę komend jako brudną (`onPaint` zostanie wywołany przy malowaniu) |
| `int sdlgui_canvas2d_commands_dirty(e)` | `1` gdy lista brudna |
| `void sdlgui_canvas2d_set_view_transform(e, float scale, float offset_x, float offset_y)` | Bazowa transformacja widoku: `screen = world * scale + offset` |
| `void sdlgui_canvas2d_get_view_transform(e, sdlgui_view_transform_t* out)` | Bieżąca transformacja (przy błędzie identity `{1,0,0}`) |
| `void sdlgui_canvas2d_clear_view_transform(e)` | Przywraca identity |

`opacity` jest mnożone przez efektywne krycie widgetu; komendy `opacity <= 0`
lub `color.a == 0` nic nie rysują. `set_view_transform` współdziała ze stosami
clip/transform i grubością linii (skalowaną przez `scale`); tekst jest
skalowaną teksturą (bez re-rasteryzacji). C API nie ma wariantu
`canvas2d_image` z `SharedTexture` — tylko ścieżka pliku.

### ListDialog / ChoiceDialog

```c
typedef struct {
    const char* id;
    const char* text;
    int enabled;
    int current;
} sdlgui_list_dialog_item_t;

typedef void (*sdlgui_list_dialog_select_callback_t)(sdlgui_element_t element,
                                                     const char* id,
                                                     size_t index,
                                                     void* userdata);
```

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_list_dialog_create(sdlgui_t gui, const char* title, const char* prompt, const sdlgui_list_dialog_item_t* items, size_t item_count, int width, int height)` | Tworzy wycentrowany dialog, dodaje jako top-level overlay i ustawia fokus na liście. `title`/`prompt` `NULL` → `""`; `width`/`height <= 0` → `460x340`; `items == NULL` przy `item_count > 0` → `NULL` + błąd |
| `sdlgui_element_t sdlgui_choice_dialog_create(...)` | Alias `sdlgui_list_dialog_create` (te same argumenty) |
| `void sdlgui_list_dialog_set_title(e, const char* title)` / `const char* sdlgui_list_dialog_get_title(e)` / `size_t sdlgui_list_dialog_get_title_buf(e, char* buf, size_t buf_len)` | Tytuł; getter zwraca kopię thread-local (`""` przy błędzie) |
| `void sdlgui_list_dialog_set_prompt(e, const char* prompt)` / `const char* sdlgui_list_dialog_get_prompt(e)` / `size_t sdlgui_list_dialog_get_prompt_buf(e, char* buf, size_t buf_len)` | Prompt; getter kopia thread-local |
| `void sdlgui_list_dialog_set_items(e, const sdlgui_list_dialog_item_t* items, size_t item_count)` | Zastępuje pozycje (kopiuje stringi) |
| `size_t sdlgui_list_dialog_get_item_count(e)` | Liczba pozycji |
| `int sdlgui_list_dialog_get_selected_index(e)` | Indeks zaznaczonej/wybranej włączonej pozycji; `-1` gdy brak |
| `const char* sdlgui_list_dialog_get_selected_id(e)` | Identyfikator zaznaczonej pozycji (kopia thread-local; `NULL` gdy brak/błąd) |
| `size_t sdlgui_list_dialog_get_selected_id_buf(e, char* buf, size_t buf_len)` | Jw. do bufora |
| `int sdlgui_list_dialog_set_selected_id(e, const char* id)` | Zaznacza pierwszą włączoną pozycję o id; `1`/`0` |
| `int sdlgui_list_dialog_confirm(e)` | Potwierdza bieżący wybór (jak OK/Enter); `1` = potwierdzono i zamknięto, `0` = brak wybieralnej pozycji/nieotwarty |
| `void sdlgui_list_dialog_set_button_labels(e, const char* ok_label, const char* cancel_label)` | Etykiety przycisków (`NULL` → `""`) |
| `void sdlgui_list_dialog_set_on_select(e, sdlgui_list_dialog_select_callback_t cb, void* userdata)` | Wybór potwierdzony; `id`/`index` tylko w callbacku |
| `void sdlgui_list_dialog_set_on_cancel(e, sdlgui_callback_t cb, void* userdata)` | Anulowanie (Esc/Cancel) |
| `void sdlgui_list_dialog_set_on_selection_change(e, sdlgui_list_dialog_select_callback_t cb, void* userdata)` | Zmiana zaznaczenia na włączoną pozycję |

Konwencja wyniku C++: potwierdzenie → indeks pozycji (`>= 0`), anulowanie →
`-1` (czytane z `ModalDialog::getResult()` w C++ lub zwracane przez
`sdlgui_modal_run`). W C API bieżący wybór odczytasz przez
`sdlgui_list_dialog_get_selected_index`/`get_selected_id` oraz callbacki
`on_select`/`on_cancel`; `enabled` jest dosłowne (`0` wyłącza pozycję — dla
zwykłych pozycji ustaw `1`), `current != 0` preselekcjonuje pozycję.
Wyłączone pozycje są pomijane przez nawigację i nie mogą być potwierdzone;
brak wybieralnej pozycji czyni `confirm`/OK/Enter no-opem. `Esc` anuluje z
dowolnego fokusu; Tab cykl `ListView` → OK → Cancel.

### WorldView

| Funkcja | Opis |
|---------|------|
| `sdlgui_element_t sdlgui_world_view_create(sdlgui_t gui, sdlgui_element_t parent, int x, int y, int w, int h)` | Tworzy `WorldView` (kamera + zoom) |
| `void sdlgui_world_view_set_world_size(e, int w, int h)` / `int sdlgui_world_view_get_world_width(e)` / `int sdlgui_world_view_get_world_height(e)` | Rozmiar świata; clamp kamery |
| `void sdlgui_world_view_set_camera(e, int x, int y)` / `void sdlgui_world_view_get_camera(e, int* x, int* y)` | Kamera (world units, zaokrąglona); getter wpisuje `0` przy błędzie |
| `void sdlgui_world_view_pan_by(e, int dx, int dy)` | Pan w jednostkach świata |
| `void sdlgui_world_view_pan_by_screen(e, int dx, int dy)` | Pan o piksele ekranu (`cam += delta / zoom`) |
| `void sdlgui_world_view_center_on(e, int world_x, int world_y)` | Centruje na punkcie świata |
| `void sdlgui_world_view_set_zoom(e, float zoom)` / `float sdlgui_world_view_get_zoom(e)` | Zoom (domyślnie 1; getter `1` przy błędzie) |
| `void sdlgui_world_view_set_zoom_limits(e, float min_zoom, float max_zoom)` / `float sdlgui_world_view_get_min_zoom(e)` / `float sdlgui_world_view_get_max_zoom(e)` | Limity zoomu (domyślnie 0.25..8; gettery `1` przy błędzie) |
| `void sdlgui_world_view_zoom_by(e, float factor)` | Zoom wokół środka widoku |
| `void sdlgui_world_view_zoom_at(e, int viewport_x, int viewport_y, float factor)` | Zoom wokół punktu viewportu (zachowuje punkt świata pod kursorem) |
| `void sdlgui_world_view_get_view_transform(e, sdlgui_view_transform_t* out)` | `{zoom, -camX*zoom, -camY*zoom}`; przy błędzie identity |
| `void sdlgui_world_view_world_to_screen(e, int world_x, int world_y, int* sx, int* sy)` | Świat → lokalne viewportu (z zoomem, zaokrąglone; `0` przy błędzie) |
| `void sdlgui_world_view_screen_to_world(e, int screen_x, int screen_y, int* wx, int* wy)` | Lokalne viewportu → świat (z zoomem, zaokrąglone; `0` przy błędzie) |
| `void sdlgui_world_view_set_pan_by_drag_enabled(e, int enabled)` / `int sdlgui_world_view_is_pan_by_drag_enabled(e)` | Włącz/wyłącz gest LMB/MMB drag (domyślnie włączony) |
| `void sdlgui_world_view_set_wheel_zoom_enabled(e, int enabled)` / `int sdlgui_world_view_is_wheel_zoom_enabled(e)` | Włącz/wyłącz zoom kółkiem (domyślnie włączony) |
| `void sdlgui_world_view_set_wheel_zoom_factor(e, float factor)` / `float sdlgui_world_view_get_wheel_zoom_factor(e)` | Mnożnik kółka (domyślnie `1.1`; `<= 0`/nieskończone ignorowane; getter `1` przy błędzie) |
| `sdlgui_element_t sdlgui_world_view_create_canvas_content(e)` | Tworzy (lub zwraca istniejący) `Canvas2D` własności widoku, z `ViewTransform` zsynchronizowanym z kamerą/zoomem; canvas jest dzieckiem przycinanego viewportu (nad legacy world children) |
| `sdlgui_element_t sdlgui_world_view_get_canvas_content(e)` | Uchwyt canvasu lub `NULL` |
| `void sdlgui_world_view_set_on_camera_changed(e, sdlgui_callback_t cb, void* userdata)` | Callback przy efektywnej zmianie kamery/zoomu (no-opy i clamp nie odpalają); `NULL` czyści |

Wszystkie funkcje sprawdzają uchwyt i typ (`NULL`/zły typ → błąd w
`last_error`; gettery zwracają bezpieczne defaulty: `0` dla rozmiarów/kamery/
liczników, `1` dla zoomu/flag, wyjścia `0`/identity przy błędzie).
`world_to_screen`/`screen_to_world` działają na lokalnych współrzędnych
viewportu (dodaj pozycję bezwzględną widoku, by dostać współrzędne okna).
Canvas content jest własnością widoku — nie oznaczaj go do usunięcia osobno.
C API nie udostępnia `addWorldChild`; treść świata rysuj przez `Canvas2D`
(`create_canvas_content`) w koordynatach świata.

### Pointer callbacks, drag i kształt kursora

```c
typedef enum {
    SDLGUI_POINTER_BUTTON_NONE   = 0,
    SDLGUI_POINTER_BUTTON_LEFT   = 1,
    SDLGUI_POINTER_BUTTON_MIDDLE = 2,
    SDLGUI_POINTER_BUTTON_RIGHT  = 3,
    SDLGUI_POINTER_BUTTON_OTHER  = 4
} sdlgui_pointer_button_t;

typedef struct {
    int window_x;
    int window_y;
    int local_x;
    int local_y;
    sdlgui_pointer_button_t button;
    int click_count;
    uint32_t modifiers;
    float wheel_x;
    float wheel_y;
} sdlgui_pointer_event_t;

typedef enum {
    SDLGUI_CURSOR_DEFAULT           = 0,
    SDLGUI_CURSOR_POINTER           = 1,
    SDLGUI_CURSOR_SHAPE_TEXT        = 2,
    SDLGUI_CURSOR_MOVE              = 3,
    SDLGUI_CURSOR_RESIZE_HORIZONTAL = 4,
    SDLGUI_CURSOR_RESIZE_VERTICAL   = 5,
    SDLGUI_CURSOR_CROSSHAIR         = 6,
    SDLGUI_CURSOR_WAIT              = 7
} sdlgui_cursor_shape_t;
```

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_set_on_pointer_down(e, cb, userdata)` | `cb = sdlgui_pointer_callback_t`; `1` konsumuje, `0` bąbelkuje dalej i do legacy `handleEvent` |
| `void sdlgui_element_set_on_pointer_up(e, cb, userdata)` | Zwolnienie przycisku (bąbelkuje) |
| `void sdlgui_element_set_on_pointer_move(e, cb, userdata)` | Ruch wskaźnika (bąbelkuje) |
| `void sdlgui_element_set_on_wheel(e, cb, userdata)` | Kółko (`wheel_x`/`wheel_y`; bąbelkuje) |
| `void sdlgui_element_set_on_hover_enter(e, cb, userdata)` | Wejście kursora (notyfikacja, wynik ignorowany) |
| `void sdlgui_element_set_on_hover_leave(e, cb, userdata)` | Wyjście kursora (notyfikacja) |
| `void sdlgui_element_set_on_drag_start(e, cb, userdata)` | Start dragu na LMB (auto-capture) |
| `void sdlgui_element_set_on_drag_move(e, cb, userdata)` | Ruch dragu (także poza bounds) |
| `void sdlgui_element_set_on_drag_end(e, cb, userdata)` | Koniec dragu na LMB-up |
| `void sdlgui_element_set_cursor_shape(e, sdlgui_cursor_shape_t shape)` | Żądany kształt kursora na hooverze; nieprawidłowy shape/uchwyt → błąd |
| `sdlgui_cursor_shape_t sdlgui_element_get_cursor_shape(e)` | Ustawiony kształt (`SDLGUI_CURSOR_DEFAULT` przy błędzie) |
| `sdlgui_cursor_shape_t sdlgui_get_hovered_cursor_shape(gui)` | Ostatnio rozwiązany kształt dla hovera |
| `sdlgui_cursor_shape_t sdlgui_get_cursor_shape_at(gui, int x, int y)` | Kształt dla punktu okna |

`window_x`/`window_y` to współrzędne okna, `local_x`/`local_y` są przeliczane
per odbiorca bąbelkowania; `wheel_x`/`wheel_y` są zerowe poza kółkiem,
`click_count` zerowe poza press/release. Callbacki wskaźnika działają na
każdym typie elementu; bez aktywnego capture bąbelkują od najgłębszego
trafionego elementu do przodków (efektywnie widoczne i włączone). Zdefiniowany
callback drag automatycznie przechwytuje mysz na LMB-down (`moveOutside`,
`autoReleaseOnUp`), więc `drag_move` trwa poza obszarem do puszczenia LMB
(lub ukrycia/wyłączenia/usunięcia). Hover wywołuje wyjścia przed wejściami,
najgłębsze pierwsze. Kształt kursora: wygrywa najgłębszy nie-`Default` w
łańcuchu hoverowanych, włączonych elementów; `NULL cb` czyści callback.

**Nazwa `TEXT`**: `SDLGUI_CURSOR_TEXT` to historyczna wartość `5` w
`sdlgui_cursor_state_t` (stany kursora overlay) i pozostaje bez zmian. Dla
kształtów (`sdlgui_cursor_shape_t`) tekstowy kształt nazywa się
`SDLGUI_CURSOR_SHAPE_TEXT = 2`; nie ma aliasu `SDLGUI_CURSOR_TEXT` dla kształtu.
Stare wywołania `sdlgui_cursor_set_state(e, SDLGUI_CURSOR_TEXT)` i nowe
`sdlgui_element_set_cursor_shape(e, SDLGUI_CURSOR_SHAPE_TEXT)` są rozróżnione
w C i C++ bez makr ani konwersji.

### Relayout

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_invalidate_layout(sdlgui_element_t e)` | Oznacza element i przodków jako brudne do relayoutu; top-level trafia do kolejki managera |
| `void sdlgui_flush_layout(sdlgui_t gui)` | Uruchamia oczekujące passy layoutu (ograniczone, re-entrancy safe); `update`/`render` wołają go automatycznie |
| `void sdlgui_relayout_now(sdlgui_t gui)` | Wymusza natychmiastowy layout wszystkich top-leveli (pomijane, gdy trwa flush) |

Zmiany `set_visible`, `set_size`, anchorów, docków, layoutu i dzieci same
kolejkują relayout — ręczne wywołanie nie jest potrzebne; `flush_layout`/
`relayout_now` służą do wymuszenia geometrii od razu (np. przed odczytem
`sdlgui_element_get_rect`).

### ModalDialog: role, modalność, klik i scrim

```c
typedef enum {
    SDLGUI_DIALOG_BUTTON_ROLE_NONE = 0,
    SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT,
    SDLGUI_DIALOG_BUTTON_ROLE_CANCEL
} sdlgui_dialog_button_role_t;
```

| Funkcja | Opis |
|---------|------|
| `void sdlgui_element_set_dialog_button_role(e, sdlgui_dialog_button_role_t role)` | Rola przycisku (dowolny element); nieznana wartość → `ROLE_NONE`, zły uchwyt → błąd |
| `sdlgui_dialog_button_role_t sdlgui_element_get_dialog_button_role(e)` | Bieżąca rola (`ROLE_NONE` przy błędzie) |
| `int sdlgui_element_is_modal(e)` | `1` tylko dla otwartego, widocznego, nieskasowanego dialogu (`isModal()`) |
| `sdlgui_element_t sdlgui_get_active_modal(gui)` | Najwyższy aktywny modal (top-level, `isModal()`) lub `NULL`; błąd tylko dla `NULL gui` |
| `int sdlgui_button_perform_click(e)` | Programowy klik przycisku (jak Enter/Esc rola): `1` gdy klik dostarczono, `0` gdy disabled/ukryty/przez przodka/skasowany/zły uchwyt |
| `void sdlgui_dialog_set_scrim_enabled(e, int enabled)` | Włącza/wyłącza scrim pełnoekranowy (domyślnie wyłączony) |
| `int sdlgui_dialog_is_scrim_enabled(e)` | `1` gdy scrim włączony (`0` przy błędzie) |
| `void sdlgui_dialog_set_scrim_color(e, SDL_Color color)` | Kolor scrimu (domyślnie `{0,0,0,128}`) |
| `SDL_Color sdlgui_dialog_get_scrim_color(e)` | Bieżący kolor (przy błędzie domyślny `{0,0,0,128}`) |

Funkcje scrimu działają na każdym `ModalDialog` (DialogBox, ListDialog,
FormDialog, FileDialog, ColorDialog); zły typ/`NULL` → no-op lub default +
`last_error`. `Enter`/`KP_ENTER` aktywuje przycisk `ROLE_DEFAULT`, `Esc`
przycisk `ROLE_CANCEL` (albo fallback `onConfirm()`/`onCancel()`); aktywny
modal blokuje tło i łapie Tab (szczegóły w [composites.md](composites.md)).
`DialogBox` ma automatyczne role przycisków; `FormDialog` ma
`setDefaultButton`/`setCancelButton` w C++ (`sdlgui_form_*` nie eksportuje
tych setterów w C — role można ustawić przez
`sdlgui_element_set_dialog_button_role` na przycisku formularza).

## Przykład C: Canvas2D, ListDialog i pointer callbacks

Pełny przykład w czystym C: `examples/c/17_game_features.c` — `Canvas2D`
(kształty, clip, transform, tekst), `Panel` z pointer callbackami i
kształtem kursora `SDLGUI_CURSOR_CROSSHAIR`, oraz `sdlgui_list_dialog_create`/
`sdlgui_choice_dialog_create` z pozycjami, disabled row i callbackami
select/cancel.
