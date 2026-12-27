// A magenta clear exposes any uncovered column between repeated sky
// textures. Exercise the actual SDL software blitter at half-pixel offsets.
#define BARRELWING_SDL2
#include "../native/desktop.cpp"

int main() {
    check(SDL_Init(SDL_INIT_EVENTS)==0,"SDL");
    auto* surface=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
    check(surface,"Surface");
    auto* renderer=SDL_CreateSoftwareRenderer(surface);
    check(renderer,"Renderer");
    int checked=0;
    {
        Art art(renderer,{});
        const SDL_Rect row{0,50,width,1};
        std::array<Uint32,width> pixels;
        const auto test = [&](std::string_view sky, int span, int top, int depth) {
            for (int i=0; i<span; ++i) {
                SDL_SetRenderDrawColor(renderer,255,0,255,255);
                SDL_RenderClear(renderer);
                for (int x=layerX(i+.5f,0,span); x<width; x+=span) art.draw(sky,x,top,span,depth);
                check(SDL_RenderReadPixels(renderer,&row,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Read sky");
                if (std::ranges::find(pixels,0xffff00ffu)!=pixels.end())
                    throw std::runtime_error("Uncovered column in "+std::string(sky)+" at "+std::to_string(i+.5f));
                ++checked;
            }
        };
        test("bg_forest_clouds",288,-16,376);
        test("bg_forest_sky",288,0,360);
        test("bg_factory_mid",640,-24,384);
        test("bg_factory_sky",752,-58,423);
        test("bg_storm_sky",288,0,360);
    }
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    SDL_Quit();
    std::cout<<checked<<" background seam checks passed\n";
}
