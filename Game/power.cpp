#include "voyage.hpp"
#include <algorithm>

namespace ek {
void Power::switch_to(int machine) {
    if(machine==feed) { feed=0; return; }
    if(machine==1) {
        if(press>=pressTime) return;
        if(!paid) {
            if(scrap<2) return;
            scrap-=2;
            paid=true;
        }
    } else if(machine!=2 || recovered) return;
    feed=machine;
}
void Power::advance(float dt) {
    if(dt<=0) return;
    if(feed==1 && paid && press<pressTime) {
        press=std::min(pressTime,press+dt);
        if(press>=pressTime) { goods+=2; feed=0; }
    } else if(feed==2 && secured && !recovered) {
        crane=std::min(craneTime,crane+dt);
        if(crane>=craneTime) { recovered=true; feed=0; }
    }
}

bool power_check(std::string& result) {
    Voyage g;
    auto& grid=g.grid;
    g.crew[0].pos={-2,1.2f,3.5f};
    g.crew[1].pos={2.48f,1.2f,-2.6f};
    auto use=[&](int i){g.tick(i,{.use=true},.02f);};
    result="premature crane";
    use(1); grid.advance(4);
    if(grid.crane!=0||grid.scrap!=2) return false;
    g.crew[2].pos={-1,1.2f,-42.7f}; g.crew[2].zone=Zone::Wreck;
    use(2);
    result="shared current";
    for(int i=0;i<32;i++) {
        use(0); grid.advance(.5f);
        if(grid.press!=(i+1)*.5f||grid.crane!=i*.5f||grid.scrap) return false;
        use(1); grid.advance(.5f);
        if(grid.press!=grid.crane || grid.scrap) return false;
    }
    use(1); grid.advance(120);
    if(grid.press!=16||grid.crane!=16||grid.feed!=0) return false;
    result="duplicate reward";
    use(0); grid.advance(32);
    use(1); grid.advance(36);
    for(int i=0;i<5;++i) {
        use(0); grid.advance(100); use(1); grid.advance(100);
    }
    if(!grid.recovered||grid.goods!=2||grid.scrap!=0||grid.feed) return false;
    Power empty;
    empty.scrap=1; empty.switch_to(1); empty.advance(60);
    if(empty.paid||empty.scrap!=1||empty.goods) return false;
    result="64 switches, 120s idle, 2 scrap -> 2 goods and one recovery";
    return true;
}
}
