#pragma once

#include <cstdint>
#include <SDL2/SDL.h>

class WindowManager {
public:
    WindowManager();
    bool initialize(uint32_t width, uint32_t height);
    SDL_Window* getWindow() const;
    void shutdown();

private:
<<<<<<< Updated upstream
    SDL_Window* window = nullptr;
    bool sdlInitialized = false;
=======
    SDL_Window* window;
>>>>>>> Stashed changes
};
