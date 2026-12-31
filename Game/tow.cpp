#include "voyage.hpp"
#include <algorithm>
#include <cmath>

namespace ek {
void Voyage::unload_rig() {
    if(!tow||grid.recovered) return;
    tow=false;
    landed=std::min(2,landed+(book.bench.fitted(1,2)?2:1));
    if(landed==2) {
        grid.recovered=true;
        grid.crane=Power::craneTime;
        if(grid.feed==2) grid.feed=0;
    }
}

bool tow_check(std::string& report) {
    Voyage w;
    auto& p=w.crew[0];
    auto walk=[&](float x,float z){
        for(int i=0;i<200;i++) {
            if(std::hypot(x-p.pos.x,z-p.pos.z)<.12f) return true;
            w.tick(0,{.forward=1,.yaw=atan2f(x-p.pos.x,p.pos.z-z)},1.f/30);
        }
        return false;
    };
    auto sail=[&](Act end){
        if(w.target(0)!=Act::Board) return false;
        w.tick(0,{.use=true},.016f);
        for(int i=0;i<350;i++) {
            w.tick(0,{.forward=1,.ping=i==50},1.f/30);
            w.advance(1.f/30);
            if(i==50 && !p.markTime) return false;
            if(w.target(0)==end) {
                w.tick(0,{.use=true},.016f);
                w.advance(.016f);
                return true;
            }
        }
        return false;
    };
    for(int trip=0;trip<2;trip++) {
        report="outbound winch";
        if(!walk(0,-3.7f)||!sail(Act::Land)||!walk(-1.15f,-42.7f)) return false;
        if(w.target(0)!=Act::Cable) return false;
        w.tick(0,{.special=true},.016f);w.tick(0,{.special=true},.016f);
        if(!w.tow||w.grid.secured||w.landed!=trip) return false;
        report="return loaded";
        if(!walk(0,-39.9f)||!sail(Act::Dock)) return false;
        w.unload_rig();w.advance(1);
        if(w.landed!=trip+1||w.tow||w.grid.recovered!=(trip==1)||
           w.book.bench.salvage!=trip+1) return false;
    }
    report="third trip must not pick up an empty tow";
    if(!sail(Act::Land)||!walk(-1.15f,-42.7f)||w.target(0)==Act::Cable)return false;
    w.tick(0,{.special=true},.016f);
    if(w.tow||!walk(0,-39.9f)||!sail(Act::Dock)||w.tow||w.book.bench.salvage!=2)return false;
    report="two full crossings, one machine, mark afloat, third trip returns without phantom tow";
    return true;
}
}
