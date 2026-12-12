class PixelFont {
    SDL_Renderer* renderer;
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> atlas{nullptr,SDL_DestroyTexture};
public:
    explicit PixelFont(SDL_Renderer* r) : renderer(r) {
        constexpr int pitch=96*8;
        std::array<Uint32,pitch*8> pixels{};
        for(size_t i=0;i<pixels.size();++i)
            pixels[i]=(glyphs[i/8] & (128u>>(i%8))) ? 0xffffffff : 0;
        atlas.reset(SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,pitch,8));
        check(atlas && SDL_UpdateTexture(atlas.get(),nullptr,pixels.data(),pitch*4)==0,"Load lettering");
        SDL_SetTextureBlendMode(atlas.get(),SDL_BLENDMODE_BLEND);
    }
    void draw(std::string_view label,float x,float y,SDL_Color c,float scale) {
        SDL_SetTextureColorMod(atlas.get(),c.r,c.g,c.b);
        for(unsigned char ch:label) {
            if(ch>32 && ch<127) {
                const SDL_Rect src{(ch-32)*8,0,8,8};
                const SDL_FRect dst{x,y,8*scale,8*scale};
                SDL_RenderCopyF(renderer,atlas.get(),&src,&dst);
            }
            x+=8*scale;
        }
    }
};
