// Exercise the real embedded cloud texture and SDL blitter at all half-pixel
// offsets. A magenta clear exposes uncovered columns at the repeat boundary.
#define BARRELWING_SDL2
#include "../native/desktop.cpp"

int main() {
    check(SDL_Init(SDL_INIT_VIDEO)==0,"SDL");
    auto* window=SDL_CreateWindow("Background test",0,0,width,height,SDL_WINDOW_HIDDEN);
    check(window,"Window");
    auto* renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    check(renderer,"Renderer");
    {
        Art art(renderer,{});
        const SDL_Rect row{0,50,width,1};
        std::array<Uint32,width> pixels;
        for(int i=0;i<288;++i) {
            SDL_SetRenderDrawColor(renderer,255,0,255,255);
            SDL_RenderClear(renderer);
            for(int tile=0;tile<3;++tile)
                art.draw("bg_forest_clouds",layerX(i+.5f,tile),-16,288,376);
            check(SDL_RenderReadPixels(renderer,&row,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Read sky");
            if(std::ranges::find(pixels,0xffff00ffu)!=pixels.end())
                throw std::runtime_error("Uncovered sky column at offset "+std::to_string(i+.5f));
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::cout<<"288 background seam checks passed\n";
}
