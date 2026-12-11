#define BARRELWING_FRONTEND_TEST
#include "desktop.cpp"

namespace {
void press(Game& game, SDL_Scancode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = key;
    game.handle(event);
    if (!game.step()) throw std::runtime_error("The game exited before the verification finished");
}

void capture(Game& game, SDL_Renderer* renderer, const std::filesystem::path& filename) {
    game.draw();
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, nullptr);
    check(surface, "Read SDL picture");
    check(SDL_SaveBMP(surface, filename.string().c_str()), "Write SDL picture");
    SDL_DestroySurface(surface);
    SDL_RenderPresent(renderer);
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::runtime_error("Pass the content directory and a new output directory");
        const Path content(argv[1]), output(argv[2]);
        if (std::filesystem::exists(output)) throw std::runtime_error("Use a new verification directory");
        std::filesystem::create_directories(output);
        check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD), "Initialize SDL");
        SDL_Window* window = nullptr;
        SDL_Renderer* renderer = nullptr;
        check(SDL_CreateWindowAndRenderer("Barrelwing verification", 640, 480, SDL_WINDOW_HIDDEN, &window, &renderer), "Open SDL window");
        SDL_SetRenderLogicalPresentation(renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        {
            Game game(renderer, content, output / "saves");
            capture(game, renderer, output / "title.bmp");
            press(game, SDL_SCANCODE_RETURN);
            capture(game, renderer, output / "profiles.bmp");
            press(game, SDL_SCANCODE_DOWN);
            press(game, SDL_SCANCODE_RETURN);
            press(game, SDL_SCANCODE_RETURN);
            for (int i = 0; i < 25; ++i) game.step();
            capture(game, renderer, output / "acorn-trail.bmp");
            press(game, SDL_SCANCODE_P);
            capture(game, renderer, output / "paused.bmp");
            game.shutdown();
        }
        {
            Journal disk(output / "saves");
            if (disk.save.selected != 1 || !disk.save.profiles[1].run || disk.save.profiles[0].run || disk.save.profiles[1].run->ticks < 25) {
                throw std::runtime_error("Profile 2 did not persist the delivery");
            }
        }
        {
            Game game(renderer, content, output / "saves");
            press(game, SDL_SCANCODE_RETURN);
            press(game, SDL_SCANCODE_RETURN);
            press(game, SDL_SCANCODE_RETURN);
            capture(game, renderer, output / "resumed.bmp");
            game.shutdown();
        }
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        std::cout << "SDL title, profile selection, start, pause, close and resume passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        SDL_Quit();
        return 1;
    }
}
