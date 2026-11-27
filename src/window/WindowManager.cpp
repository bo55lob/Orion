#include "window/WindowManager.h"

#include <iostream>

WindowManager::WindowManager() = default;

bool WindowManager::initialize(uint32_t width, uint32_t height) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::cerr << "SDL initialization failed: " << SDL_GetError() << '\n';
        return false;
    }
    sdlInitialized = true;

    window = SDL_CreateWindow(
        "Orion",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
<<<<<<< Updated upstream
        static_cast<int>(width),
        static_cast<int>(height),
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN
=======
        width,
        height,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI
>>>>>>> Stashed changes
    );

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
<<<<<<< Updated upstream
    if (sdlInitialized) {
        SDL_Quit();
        sdlInitialized = false;
    }
=======
    SDL_Quit();
>>>>>>> Stashed changes
}
