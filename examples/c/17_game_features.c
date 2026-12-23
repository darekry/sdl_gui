/*
 * 17_game_features.c — Canvas2D, ListDialog/ChoiceDialog and pointer callbacks
 * from pure C.
 *
 * A Canvas2D board draws grid/shapes/polyline/text using the retained API.
 * A Panel reports pointer callbacks and requests a crosshair cursor shape.
 * Buttons open a ListDialog and a ChoiceDialog with items and select/cancel
 * callbacks; a status label shows the latest event.
 *
 * Compile (requires dist/ artifacts from ./nob release):
 *   gcc -std=c11 -o 17_game_features examples/c/17_game_features.c \
 *       -Idist dist/libsdl_gui.a $(pkg-config --cflags --libs sdl3 sdl3-image sdl3-ttf)
 */

#include <sdl_gui.h>
#include <stdio.h>

typedef struct {
    sdlgui_t gui;
    sdlgui_element_t canvas;
    sdlgui_element_t status;
    int quit;
} AppCtx;

static void set_status(AppCtx* app, const char* text) {
    sdlgui_label_set_text(app->status, text);
}

static void draw_canvas_shapes(sdlgui_element_t canvas) {
    const SDL_Color background = {24, 28, 38, 255};
    const SDL_Color grid = {46, 54, 72, 255};
    const SDL_Color accent = {70, 190, 220, 255};
    const SDL_Color text = {225, 230, 242, 255};
    const SDL_FPoint polyline[] = {
        {20.0f, 230.0f}, {70.0f, 170.0f}, {120.0f, 225.0f},
        {180.0f, 160.0f}, {240.0f, 235.0f},
    };
    int i;

    sdlgui_canvas2d_clear(canvas);
    sdlgui_canvas2d_fill_rect(canvas, 0.0f, 0.0f, 340.0f, 260.0f, background, 1.0f);
    for (i = 0; i <= 340; i += 40) {
        sdlgui_canvas2d_line(canvas, (float)i, 0.0f, (float)i, 260.0f, grid, 1.0f, 1.0f);
    }
    for (i = 0; i <= 260; i += 40) {
        sdlgui_canvas2d_line(canvas, 0.0f, (float)i, 340.0f, (float)i, grid, 1.0f, 1.0f);
    }

    sdlgui_canvas2d_push_clip(canvas, 24.0f, 24.0f, 130.0f, 90.0f);
    sdlgui_canvas2d_fill_rect(canvas, 24.0f, 24.0f, 130.0f, 90.0f, (SDL_Color){34, 42, 58, 255}, 1.0f);
    for (i = -60; i < 160; i += 14) {
        sdlgui_canvas2d_line(canvas, 24.0f + (float)i, 114.0f,
                             24.0f + (float)i + 90.0f, 24.0f, accent, 2.0f, 0.7f);
    }
    sdlgui_canvas2d_pop_clip(canvas);
    sdlgui_canvas2d_stroke_rect(canvas, 24.0f, 24.0f, 130.0f, 90.0f, accent, 2.0f, 1.0f);

    sdlgui_canvas2d_push_transform(canvas, 190.0f, 90.0f, 1.25f, 1.25f);
    sdlgui_canvas2d_fill_rect(canvas, 0.0f, 0.0f, 70.0f, 70.0f, accent, 0.85f);
    sdlgui_canvas2d_stroke_rect(canvas, 0.0f, 0.0f, 70.0f, 70.0f, text, 2.0f, 1.0f);
    sdlgui_canvas2d_pop_transform(canvas);

    sdlgui_canvas2d_polyline(canvas, polyline,
                             sizeof(polyline) / sizeof(polyline[0]),
                             accent, 4.0f, 0, 1.0f);
    sdlgui_canvas2d_text(canvas, 12.0f, 8.0f, "Canvas2D (C API)", text, 14, NULL, 1.0f);
}

static void on_list_select(sdlgui_element_t dlg, const char* id, size_t index, void* data) {
    AppCtx* app = (AppCtx*)data;
    char buf[160];
    (void)dlg;
    snprintf(buf, sizeof buf, "ListDialog selected: %s (index %zu)", id ? id : "", index);
    set_status(app, buf);
}

static void on_list_cancel(sdlgui_element_t dlg, void* data) {
    AppCtx* app = (AppCtx*)data;
    (void)dlg;
    set_status(app, "ListDialog cancelled");
}

static void on_choice_select(sdlgui_element_t dlg, const char* id, size_t index, void* data) {
    AppCtx* app = (AppCtx*)data;
    char buf[160];
    (void)dlg;
    snprintf(buf, sizeof buf, "ChoiceDialog selected: %s (index %zu)", id ? id : "", index);
    set_status(app, buf);
}

static void on_choice_cancel(sdlgui_element_t dlg, void* data) {
    AppCtx* app = (AppCtx*)data;
    (void)dlg;
    set_status(app, "ChoiceDialog cancelled");
}

static void on_open_list(sdlgui_element_t btn, void* data) {
    AppCtx* app = (AppCtx*)data;
    static const sdlgui_list_dialog_item_t items[] = {
        {"north", "North settlement", 1, 0},
        {"east", "East settlement", 1, 0},
        {"ruins", "Ruins (unavailable)", 0, 0},
        {"south", "South settlement", 1, 1},
        {"west", "West settlement", 1, 0},
    };
    sdlgui_element_t dlg;
    (void)btn;
    dlg = sdlgui_list_dialog_create(app->gui, "ListDialog",
                                    "Pick one enabled entry.",
                                    items, sizeof(items) / sizeof(items[0]),
                                    420, 320);
    if (!dlg) {
        set_status(app, sdlgui_last_error());
        return;
    }
    sdlgui_list_dialog_set_on_select(dlg, on_list_select, app);
    sdlgui_list_dialog_set_on_cancel(dlg, on_list_cancel, app);
}

static void on_open_choice(sdlgui_element_t btn, void* data) {
    AppCtx* app = (AppCtx*)data;
    static const sdlgui_list_dialog_item_t items[] = {
        {"small", "Small map", 1, 0},
        {"medium", "Medium map", 1, 1},
        {"huge", "Huge map", 1, 0},
        {"random", "Random map (disabled)", 0, 0},
    };
    sdlgui_element_t dlg;
    (void)btn;
    dlg = sdlgui_choice_dialog_create(app->gui, "ChoiceDialog",
                                      "ChoiceDialog is an alias for ListDialog.",
                                      items, sizeof(items) / sizeof(items[0]),
                                      420, 300);
    if (!dlg) {
        set_status(app, sdlgui_last_error());
        return;
    }
    sdlgui_list_dialog_set_on_select(dlg, on_choice_select, app);
    sdlgui_list_dialog_set_on_cancel(dlg, on_choice_cancel, app);
}

static void on_clear_canvas(sdlgui_element_t btn, void* data) {
    AppCtx* app = (AppCtx*)data;
    (void)btn;
    sdlgui_canvas2d_clear(app->canvas);
    set_status(app, "Canvas cleared");
}

static void on_redraw_canvas(sdlgui_element_t btn, void* data) {
    AppCtx* app = (AppCtx*)data;
    (void)btn;
    draw_canvas_shapes(app->canvas);
    set_status(app, "Canvas shapes redrawn");
}

static int on_panel_pointer_move(sdlgui_element_t element,
                                 const sdlgui_pointer_event_t* event, void* data) {
    AppCtx* app = (AppCtx*)data;
    char buf[160];
    (void)element;
    snprintf(buf, sizeof buf, "Panel pointer move: local (%d, %d)", event->local_x, event->local_y);
    set_status(app, buf);
    return 0;
}

static int on_panel_pointer_down(sdlgui_element_t element,
                                 const sdlgui_pointer_event_t* event, void* data) {
    AppCtx* app = (AppCtx*)data;
    char buf[160];
    (void)element;
    snprintf(buf, sizeof buf, "Panel pointer down: button %d at (%d, %d)",
             (int)event->button, event->local_x, event->local_y);
    set_status(app, buf);
    return 0;
}

static int on_panel_hover_enter(sdlgui_element_t element,
                                const sdlgui_pointer_event_t* event, void* data) {
    AppCtx* app = (AppCtx*)data;
    (void)element;
    (void)event;
    set_status(app, "Pointer entered panel (crosshair cursor)");
    return 0;
}

int main(void) {
    sdlgui_t gui = sdlgui_create("C Game Features", 760, 460, 1);
    AppCtx app = {0};
    SDL_Renderer* ren;
    sdlgui_element_t panel;
    sdlgui_element_t btn_list;
    sdlgui_element_t btn_choice;
    sdlgui_element_t btn_clear;
    sdlgui_element_t btn_redraw;
    SDL_Event e;

    if (!gui) return 1;

    ren = sdlgui_get_renderer(gui);

    app.gui = gui;
    app.canvas = sdlgui_canvas2d_create(gui, NULL, 20, 20, 340, 260);
    if (!app.canvas) {
        sdlgui_destroy(gui);
        return 1;
    }
    draw_canvas_shapes(app.canvas);

    panel = sdlgui_panel_create(gui, NULL, 400, 20, 300, 110);
    sdlgui_element_set_background_color(panel, SDLGUI_STATE_NORMAL, (SDL_Color){40, 48, 64, 255});
    sdlgui_element_set_border(panel, SDLGUI_STATE_NORMAL, (SDL_Color){90, 110, 140, 255}, 1);
    sdlgui_element_set_cursor_shape(panel, SDLGUI_CURSOR_CROSSHAIR);
    sdlgui_element_set_on_pointer_move(panel, on_panel_pointer_move, &app);
    sdlgui_element_set_on_pointer_down(panel, on_panel_pointer_down, &app);
    sdlgui_element_set_on_hover_enter(panel, on_panel_hover_enter, &app);

    btn_list = sdlgui_button_create(gui, NULL, 400, 146, 300, 38, "Open ListDialog...");
    sdlgui_button_set_on_click(btn_list, on_open_list, &app);

    btn_choice = sdlgui_button_create(gui, NULL, 400, 194, 300, 38, "Open ChoiceDialog...");
    sdlgui_button_set_on_click(btn_choice, on_open_choice, &app);

    btn_clear = sdlgui_button_create(gui, NULL, 400, 242, 300, 38, "Clear Canvas");
    sdlgui_button_set_on_click(btn_clear, on_clear_canvas, &app);

    btn_redraw = sdlgui_button_create(gui, NULL, 400, 290, 300, 38, "Redraw Canvas");
    sdlgui_button_set_on_click(btn_redraw, on_redraw_canvas, &app);

    app.status = sdlgui_label_create(gui, NULL, 20, 360,
                                     "Hover/click the panel, open a dialog or edit the canvas.",
                                     -1);
    sdlgui_label_set_wrap_width(app.status, 700);

    while (!app.quit) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                app.quit = 1;
                break;
            }
            if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                sdlgui_handle_resize(gui, e.window.data1, e.window.data2);
                continue;
            }
            sdlgui_process_event(gui, &e);
        }
        sdlgui_update(gui);
        sdlgui_cleanup(gui);
        SDL_SetRenderDrawColor(ren, 36, 40, 52, 255);
        SDL_RenderClear(ren);
        sdlgui_render(gui);
        SDL_RenderPresent(ren);
    }

    sdlgui_destroy(gui);
    return 0;
}
