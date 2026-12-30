#include "voyage.hpp"
#include <cmath>
#include <algorithm>

namespace ek {
void Voyage::use_lift(int seat,bool down) {
    if(lift.moving()) return;
    auto at=crew[seat].pos;
    int current=int(std::round((at.y-1.2f)/4));
    int target=Lift::inside(at)?current+((down||current==2)?-1:1):current;
    lift.goal=Lift::level(std::clamp(target,0,2));
    if(!lift.moving()) return;
    for(int i=0;i<4;i++) if(Lift::inside(crew[i].pos)&&fabsf(crew[i].pos.y-lift.y)<.12f)
        lift.riders|=1u<<i;
}
void Voyage::move_lift(float dt) {
    if(!lift.moving()) return;
    float delta=lift.goal-lift.y;
    lift.y=fabsf(delta)<=dt*2.5f?lift.goal:lift.y+copysignf(dt*2.5f,delta);
    for(int i=0;i<4;i++) if(lift.riders&(1u<<i)) crew[i].pos.y=lift.y;
    if(!lift.moving()) lift.riders=0;
}
bool lift_check(std::string& report) {
    Voyage w;
    w.online=7;
    w.crew[0].pos={9,1.2f,-3};w.crew[1].pos={10,1.2f,-3};w.crew[2].pos={9,1.2f,-1};
    w.owner=1;w.crew[1].carrying=true;
    auto move=[&](int seat,float x,float z) {
        auto& p=w.crew[seat];
        for(int i=0;i<600;i++) {
            if(std::hypot(p.pos.x-x,p.pos.z-z)<.09f) return true;
            w.tick(seat,{.forward=1,.yaw=atan2f(x-p.pos.x,p.pos.z-z)},.016f);
        }
        return false;
    };
    report="shared lift";
    w.tick(0,{.use=true},.02f);
    if(w.lift.riders!=3) return false;
    w.advance(.8f); w.tick(1,{.forward=1,.special=true},.02f);
    if(w.crew[1].pos.z!=-3 || w.lift.goal!=5.2f) return false;
    w.advance(1);
    if(w.crew[0].pos.y!=5.2f||w.crew[1].pos.y!=5.2f||w.lift.moving()) return false;
    if(!move(0,9,-1)||!move(1,10,-1)) return false;
    if(move(2,9,-3)||w.target(2)!=Act::Call) return false;
    w.tick(2,{.use=true},.01f);w.advance(2);
    if(!move(2,9,-3)||w.crew[2].pos.y!=1.2f) return false;
    report="two staircases";
    if(!move(1,16,-1)||!move(1,16,8)||!move(1,20,8)||!move(1,20,-3)||
       !move(1,16,-3)||w.crew[1].pos.y!=9.2f||!w.crew[1].carrying) return false;
    if(!move(1,20,-3)||!move(1,20,8)||!move(1,18,8)||!move(1,18,-3)||
       !move(1,16,-3)||w.crew[1].pos.y!=1.2f||w.owner!=1) return false;
    report="two riders, call from empty bay, cargo on 40 steps both ways";
    return true;
}
}
