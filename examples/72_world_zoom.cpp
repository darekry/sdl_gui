/**
 * @file 72_world_zoom.cpp
 * @brief WorldView camera + zoom over Canvas2D content authored in world space.
 *
 * An 800x600 world is shown in a 480x400 viewport. Canvas2D commands use world
 * coordinates; the view's ViewTransform maps them exactly like worldToScreen.
 * Drag to pan, wheel to zoom, or use the buttons. Camera/zoom labels refresh
 * from setOnCameraChanged.
 */

#include "sdl_app.hpp"
#include "gui_manager.hpp"
#include "theme.hpp"
#include "world_view.hpp"
#include "canvas2d.hpp"
#include "button.hpp"
#include "label.hpp"

#include "std.hpp"

int main(int, char**) {
    try {
        SDLApp app("WorldView - pan drag / wheel zoom + Canvas2D world", 900, 500);
        SDL_Renderer* renderer = app.getRenderer();
        GUIManager guiManager(renderer, Viewport{900, 500});
        guiManager.setTheme(Theme::createDefaultTheme());

        auto title = std::make_unique<Label>(guiManager, 20, 20,
            "800x600 world in a 480x400 viewport - Canvas2D drawn in world coordinates", 16);
        guiManager.addElement(std::move(title));

        WorldView* view = guiManager.create<WorldView>(20, 60, 480, 400);
        view->setWorldSize(800, 600);
        view->setPanByDragEnabled(true);
        view->setWheelZoomEnabled(true);

        Canvas2D* canvas = view->createCanvasContent();
        canvas->setOnPaint([](Canvas2D* c) {
            c->clear();
            const SDL_Color background{28, 34, 46, 255};
            const SDL_Color gridColor{52, 62, 84, 255};
            const SDL_Color textColor{225, 230, 242, 255};
            c->fillRect(0.0f, 0.0f, 800.0f, 600.0f, background);

            for (int x = 0; x <= 800; x += 100) {
                const float fx = static_cast<float>(x);
                c->line(fx, 0.0f, fx, 600.0f, gridColor, 1.0f);
            }
            for (int y = 0; y <= 600; y += 100) {
                const float fy = static_cast<float>(y);
                c->line(0.0f, fy, 800.0f, fy, gridColor, 1.0f);
            }

            c->fillRect(80.0f, 80.0f, 160.0f, 110.0f, {70, 130, 205, 255});
            c->strokeRect(80.0f, 80.0f, 160.0f, 110.0f, {235, 240, 255, 255}, 2.0f);
            c->text(100.0f, 124.0f, "World rect A", textColor, 14);

            c->fillRect(360.0f, 260.0f, 220.0f, 140.0f, {75, 155, 110, 255});
            c->strokeRect(360.0f, 260.0f, 220.0f, 140.0f, {20, 70, 45, 255}, 3.0f);
            c->text(380.0f, 318.0f, "World rect B", textColor, 14);

            const SDL_FPoint path[] = {
                {620.0f, 90.0f}, {720.0f, 180.0f}, {640.0f, 250.0f}, {740.0f, 360.0f},
            };
            c->polyline(path, {240, 170, 80, 255}, 4.0f);
            c->text(640.0f, 380.0f, "polyline", textColor, 14);
            c->text(20.0f, 20.0f, "800x600 world (world coordinates)", textColor, 16);
        });

        auto camLabel = std::make_unique<Label>(guiManager, 520, 60, "camera: 0, 0", 16);
        auto camRef = guiManager.makeRef(camLabel.get());
        guiManager.addElement(std::move(camLabel));

        auto zoomLabel = std::make_unique<Label>(guiManager, 520, 90, "zoom: 1.00", 16);
        auto zoomRef = guiManager.makeRef(zoomLabel.get());
        guiManager.addElement(std::move(zoomLabel));

        auto mouseLabel = std::make_unique<Label>(guiManager, 520, 120, "mouse->world: -, -", 14);
        auto mouseRef = guiManager.makeRef(mouseLabel.get());
        guiManager.addElement(std::move(mouseLabel));

        auto refreshCamera = [camRef, zoomRef](WorldView* v) {
            if (camRef) {
                camRef->setText("camera: " + std::to_string(v->getCamX()) + ", " +
                                std::to_string(v->getCamY()));
            }
            if (zoomRef) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "zoom: %.2f", static_cast<double>(v->getZoom()));
                zoomRef->setText(buf);
            }
        };
        view->setOnCameraChanged(refreshCamera);
        refreshCamera(view);

        auto zoomIn = std::make_unique<Button>(guiManager, 520, 164, 120, 36, "Zoom +");
        zoomIn->setOnClickCallback([view](GUIElement*) { view->zoomBy(1.25f); });
        guiManager.addElement(std::move(zoomIn));

        auto zoomOut = std::make_unique<Button>(guiManager, 650, 164, 120, 36, "Zoom -");
        zoomOut->setOnClickCallback([view](GUIElement*) { view->zoomBy(0.8f); });
        guiManager.addElement(std::move(zoomOut));

        auto center = std::make_unique<Button>(guiManager, 520, 212, 120, 36, "Center map");
        center->setOnClickCallback([view](GUIElement*) { view->centerOn(400, 300); });
        guiManager.addElement(std::move(center));

        auto reset = std::make_unique<Button>(guiManager, 650, 212, 120, 36, "Reset");
        reset->setOnClickCallback([view](GUIElement*) {
            view->setZoom(1.0f);
            view->setCamera(0, 0);
        });
        guiManager.addElement(std::move(reset));

        auto hint = std::make_unique<Label>(guiManager, 520, 264,
            "Built-in gestures: drag with LMB/MMB to pan 1:1 in screen space and use "
            "the mouse wheel to zoom around the cursor. Labels update through "
            "setOnCameraChanged; arrows/WASD also pan.",
            14);
        hint->setWrapWidth(350);
        guiManager.addElement(std::move(hint));

        bool quit = false;
        SDL_Event e;
        while (!quit) {
            Uint64 frameStart = SDL_GetTicks();
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) {
                    quit = true;
                    break;
                }
                if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                    switch (e.key.key) {
                        case SDLK_LEFT: case SDLK_A: view->panBy(-32, 0); break;
                        case SDLK_RIGHT: case SDLK_D: view->panBy(32, 0); break;
                        case SDLK_UP: case SDLK_W: view->panBy(0, -32); break;
                        case SDLK_DOWN: case SDLK_S: view->panBy(0, 32); break;
                        default: break;
                    }
                }
                if (e.type == SDL_EVENT_MOUSE_MOTION) {
                    const SDL_Point abs = view->getAbsolutePosition();
                    const int localX = static_cast<int>(e.motion.x) - abs.x;
                    const int localY = static_cast<int>(e.motion.y) - abs.y;
                    if (mouseRef) {
                        if (localX >= 0 && localY >= 0 &&
                            localX < view->getWidth() && localY < view->getHeight()) {
                            const SDL_Point w = view->screenToWorld(localX, localY);
                            mouseRef->setText("mouse->world: " + std::to_string(w.x) + ", " +
                                              std::to_string(w.y));
                        } else {
                            mouseRef->setText("mouse->world: -, -");
                        }
                    }
                }
                if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                    guiManager.handleResize(e.window.data1, e.window.data2);
                    continue;
                }
                guiManager.processEvent(e);
            }
            guiManager.update();
            guiManager.cleanup();
            SDL_SetRenderDrawColor(renderer, 36, 40, 52, 255);
            SDL_RenderClear(renderer);
            guiManager.render();
            SDL_RenderPresent(renderer);
            app.endFrame(frameStart);
        }
    } catch (const std::runtime_error& ex) {
        std::cerr << "Error: " << ex.what() << std::endl;
        return 1;
    }
    return 0;
}
