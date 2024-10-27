#include <iostream>
#include <SDL2/SDL.h>
#include "libcolonize.h"

using namespace Colonize;

int main(int argc, char** argv) {

    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) < 0) {
        std::cout << "Error during SDL2 Initialization : " << SDL_GetError() << std::endl;
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("Colonization Assets Viewer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 800, 600, SDL_WINDOW_OPENGL);
    if(window == NULL)
    {
        std::cout << "Error during window creation : " << std::endl;
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if(renderer == NULL)
    {
        std::cout << "Error during renderer creation : " << std::endl;
        return 1;
    }

    // Main loop

    while(true) {
        SDL_Event e;
        if(SDL_WaitEvent(&e)) {
            if(e.type == SDL_QUIT)
            {
                break;
            }
        }
        SDL_RenderClear(renderer);
        SDL_RenderPresent(renderer);
    }

    testFunction();

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
}