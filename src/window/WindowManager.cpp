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

    // The renderer does not create a Vulkan surface or swapchain yet.
    // Do not request SDL_WINDOW_VULKAN until SDL's Vulkan support is verified
    // and the surface/swapchain initialization path is implemented.
    window = SDL_CreateWindow(
        "Orion", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        static_cast<int>(width), static_cast<int>(height),
        SDL_WINDOW_RESIZABLE);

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
