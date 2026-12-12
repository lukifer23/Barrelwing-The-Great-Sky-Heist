#include "sprint.hpp"
#include <iostream>
int main() {
    int cls,seed,count;
    for(int expected=0;expected<2;++expected) {
        if(!(std::cin>>cls>>seed>>count) || cls!=expected || seed<0 || seed>=1<<20 || count<1) return 1;
        bw::Sprint run(seed,cls);
        for(int i=1;i<=count;++i) {
            int tick,tap,y,v,score,acorns,hp,passes;
            int64_t distance;
            if(!(std::cin>>tick>>tap>>y>>v>>distance>>score>>acorns>>hp>>passes) ||
                tick!=i || !run.hearts || (tap!=0 && tap!=1)) return 2;
            run.step(tap,false);
            if(run.y!=y || run.velocity!=v || run.distance!=distance || run.score!=score ||
               run.coins*25!=acorns || run.hearts!=hp || run.passes!=passes) {
                std::cerr<<"Sprint mismatch class "<<cls<<" tick "<<i<<" Y "<<run.y<<" expected "<<y<<"\n";
                return 3;
            }
        }
        if(run.hearts || run.passes<1 || run.coins<1) return 4;
        std::cout<<run.code()<<" "<<count<<" exact ticks, score "<<run.score<<"\n";
    }
    std::cin>>std::ws;
    return std::cin.eof()?0:5;
}
