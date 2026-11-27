#include "window/WindowManager.h"

#include <iostream>

WindowManager::WindowManager() = default;

bool WindowManager::initialize(uint32_t width, uint32_t height) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::cerr << "SDL initialization failed: " << SDL_GetError() << '\n';
        return false;
    }
    sdlInitialized = true;

    // Enable native IME support for editor text fields when available.
#ifdef SDL_HINT_IME_SHOW_UI
    SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");
#endif

    // The primary window is the complete editor workspace and Vulkan surface.
    window = SDL_CreateWindow(
        "Orion Engine", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        static_cast<int>(width), static_cast<int>(height),
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_VULKAN);
    if (window) SDL_SetWindowMinimumSize(window, 960, 640);

    if (!window) {
        std::cerr << "Window creation failed: " << SDL_GetError() << '\n';
        shutdown();
        return false;
    }
    return true;
}

SDL_Window* WindowManager::getWindow() const {
    return window;
}

void WindowManager::shutdown() {
    if (window) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }
    if (sdlInitialized) {
        SDL_Quit();
        sdlInitialized = false;
    }
}
