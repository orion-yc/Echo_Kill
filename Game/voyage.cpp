#include "voyage.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace ek {
static float gap(Vector3 a, Vector3 b) { return std::hypot(a.x-b.x,a.z-b.z); }
static constexpr Vector3 port{0,1.2f,-4.5f}, wreck{0,1.2f,-39}, counter{0,1.2f,6};

Act Voyage::target(int seat) const {
    const auto& p=crew[seat];
    if (p.driving) {
        if (gap(boat,port)<3.8f) return Act::Dock;
        if (gap(boat,wreck)<3.8f) return Act::Land;
        return Act::None;
    }
    if (p.carrying && gap(p.pos,counter)<2.1f) return Act::Deliver;
    if (!p.carrying && owner==-1 && gap(p.pos,parcel)<1.8f) return Act::Collect;
    if (helm==-1 && gap(p.pos,boat)<4.4f) return Act::Board;
    return Act::None;
}

std::string Voyage::action(int seat) const {
    static const char* text[]={"","登艇掌舵","靠岸回到作坊","登上沉船","搬起封箱","柜台交货"};
    return text[int(target(seat))];
}

static bool can_walk(Vector3 pos,Zone where) {
    if (where==Zone::Yard && (fabsf(pos.x)>6.75f || pos.z>9.1f || pos.z < -4.25f)) return false;
    if (where==Zone::Wreck && (fabsf(pos.x)>3.7f || pos.z < -48.8f || pos.z > -39.25f)) return false;
    for(auto b:solids)
        if (b.bottom<pos.y+1.8f && b.top>pos.y && pos.x>b.left-.31f && pos.x<b.right+.31f &&
            pos.z>b.nearZ-.31f && pos.z<b.farZ+.31f) return false;
    return true;
}

void Voyage::tick(int seat,Controls pad,float dt) {
    auto& p=crew[seat];
    p.walking=false;
    if (pad.use) {
        switch (target(seat)) {
        case Act::Board:
            p.driving=true; p.zone=Zone::Skiff; p.pos=boat; helm=seat; speed=0; break;
        case Act::Dock: case Act::Land: {
            const bool home=target(seat)==Act::Dock;
            p.driving=false; p.zone=home?Zone::Yard:Zone::Wreck;
            p.pos=home?Vector3{0,1.2f,-3.7f}:Vector3{0,1.2f,-39.8f};
            p.heading=home?PI:0; helm=-1; speed=0;
            boat={0,.62f,home?-7.f:-36.5f};
            course=home?0:PI;
            break;
        }
        case Act::Collect: owner=seat; p.carrying=true; break;
        case Act::Deliver: owner=-2; p.carrying=false; ++delivered; break;
        default: break;
        }
        return;
    }
    if(p.driving) {
        course += pad.side*dt*1.48f;
        speed += (pad.forward*(pad.forward>0 ? 8.6f:4.f)-speed)*(1-std::exp(-dt*3));
        boat.x=std::clamp(boat.x+sinf(course)*speed*dt,-25.f,25.f);
        boat.z=std::clamp(boat.z-cosf(course)*speed*dt,-36.5f,-7.f);
        p.pos=boat; p.heading=course;
        return;
    }
    Vector2 dir=Vector2Normalize({pad.side,pad.forward});
    if (Vector2LengthSqr(dir)<.01f) return;
    p.heading=pad.yaw+atan2f(dir.x,dir.y);
    float step=(p.carrying?2.6f:pad.run?5.4f:3.8f)*dt;
    Vector3 next=p.pos;
    next.x+=sinf(p.heading)*step;
    if(can_walk(next,p.zone)) p.pos=next;
    next=p.pos;
    next.z-=cosf(p.heading)*step;
    if(can_walk(next,p.zone)) p.pos=next;
    p.walking=true;
}

Camera3D follow(const Voyage& game,int seat,float yaw,float pitch) {
    const auto& p=game.crew[seat];
    Vector3 pivot=Vector3Add(p.pos,{0,p.driving?1.8f:1.48f,0});
    const Vector3 back={-sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
    float dist=p.driving?6.7f:3.4f;
    for (auto b:solids) {
        auto hit=GetRayCollisionBox({pivot,back},{{b.left,b.bottom,b.nearZ},{b.right,b.top,b.farZ}});
        if(hit.hit) dist=std::min(dist,std::max(.12f,hit.distance-.23f));
    }
    return {Vector3Add(pivot,Vector3Scale(back,dist)),pivot,{0,1,0},60,CAMERA_PERSPECTIVE};
}

bool route_check(std::string& result, std::vector<Voyage>& frames) {
    Voyage g;
    const auto& p=g.crew[0];
    auto move=[&](float x,float z){
        for(int i=0;i<420 && gap(p.pos,{x,0,z})>.12f;++i) {
            Controls in;
            in.forward=1;
            in.yaw=atan2f(x-p.pos.x,p.pos.z-z);
            g.tick(0,in,1.f/60);
        }
        return gap(p.pos,{x,0,z})<.14f;
    };
    auto use=[&](Act act){
        if (g.target(0)!=act) return false;
        g.tick(0,{.use=true},1.f/60);
        if (act!=Act::None) frames.push_back(g);
        return true;
    };
    auto cross=[&](Act destination){
        for(int i=0;i<330;++i) {
            g.tick(0,{.forward=1},1.f/60);
            if(i==120) {
                if (!use(Act::None) || !p.driving) return false;
                frames.push_back(g);
            }
            if (g.target(0)==destination) return use(destination);
        }
        return false;
    };
    result="walk from counter";
    if(!move(0,-3.8f) || !use(Act::Board)) return false;
    result="outbound";
    if(!cross(Act::Land) || !move(1.6f,-42.6f)) return false;
    result="salvage";
    if(!use(Act::Collect) || !p.carrying || !move(0,-39.8f) || !use(Act::Board)) return false;
    result="return";
    if(!cross(Act::Dock) || !move(0,5.35f)) return false;
    result="unload";
    if (!use(Act::Deliver) || !use(Act::None) || p.carrying || g.delivered!=1) return false;
    result="counter -> skiff -> wreck -> crate -> yard -> delivered once";
    return true;
}
}
