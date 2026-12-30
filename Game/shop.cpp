#include "render.hpp"
#include <cmath>
namespace ek {
void shop_model(const Voyage& w,float t){
    const Color steel{79,95,99,255}, red{162,54,27,255}, lamp{255,191,76,255};
    DrawCube({13.5f,7.3f,4.78f},3.26f,.17f,1.87f,steel);
    for(int i=0;i<3;i++){
        DrawCylinderEx({12.65f+.85f*i,6.46f,3.88f},{12.65f+.85f*i,6.46f,3.61f},
            .31f,.31f,14,w.book.bench.symbol==i?lamp:red);
    }
    if(w.book.bench.salvage>0) {
        DrawCylinderEx({13,7.72f,4.5f},{14,7.72f,4.5f},.31f,.31f,12,red);
        for(int i=0;i<6;i++) DrawCube({13+.19f*i,7.72f,4.5f},.052f,.74f,.7f,steel);
    }
    DrawCube({13.7f,10.3f,6.2f},4,.11f,1.4f,{156,111,64,255});
    for(int i=0;i<3;++i) {
        DrawCube({12.64f+1.02f*i,10.38f,6},.65f,.05f,.62f,{220,211,181,255});
        bool active=w.book.assignedBuyer==i;
        DrawCube({12.64f+1.02f*i,10.43f,6},.18f,.09f,.16f,active?lamp:red);
    }
    DrawCylinderEx({9.6f,10.1f,2.8f},{10.04f,10.1f,2.8f},.61f,.61f,24,steel);
    for(int i=0;i<6;++i){
        float a=i*PI/3+(w.book.pump?t*3:0);
        DrawCylinderEx({10.07f,10.1f,2.8f},{10.07f,10.1f+.51f*cosf(a),2.8f+.51f*sinf(a)},
                       .052f,.052f,8,w.book.pump?lamp:red);
    }
    DrawCylinder({14.5f,10.5f,-3.8f},.13f,.2f,5.8f,14,steel);
    auto glow=w.book.beacon?lamp:red;
    DrawCylinder({14.5f,16.28f,-3.8f},.39f,.39f,.62f,14,glow);
    if(w.book.beacon) DrawSphereEx({14.5f,16.58f,-3.8f},.45f+.1f*sinf(4*t),10,16,lamp);
    const auto& m=w.book.bench;
    if(m.fitted(0,1)) {
        for(int i=0;i<10;i++) {
            float a=i*.628319f+w.grid.press*3.f;
            DrawCylinderEx({-2.83f,2.52f,2.48f},{-2.83f,2.52f+.6f*cosf(a),2.48f+.6f*sinf(a)},.03f,.03f,8,red);
        }
    }
    if(m.fitted(0,2)) DrawCube({-3.96f,3.38f,3.46f},1.81f,1.45f,2.93f,steel);
    if(m.fitted(0,3)) {
        Vector3 joint={-3.25f,4.14f,3.67f};
        DrawCylinderEx({-4.52f,3.42f,3.67f},joint,.145f,.145f,10,red);
        DrawCylinderEx(joint,{-2.62f,3.24f+.27f*sinf(t*2),3.67f},.11f,.1f,10,steel);
    }
    if(m.fitted(1,2)) DrawCylinderEx({3.5f,2.85f,-3.92f},{4.8f,2.85f,-3.92f},.46f,.46f,16,steel);
    if(m.fitted(2,1)) for(int i=0;i<2;++i) cargo({2.7f,1.5f,7.3f+i*.7f});
    if(m.fitted(2,2)) for(int i=0;i<7;++i) DrawCube({i-5.f,1.49f,-4.23f},.9f,.58f,.37f,steel);
    for(int i=-1;i<=1;i++) {
        DrawCube({-18.f+i*5.5f,-3.f,-38},5.1f,6.8f,6,steel);
        for(int f=0;f<4;f++) DrawCube({-20.f+i*5.5f+f*1.26f,.19f,-34.95f},.86f,.38f,.1f,red);
    }
    DrawCube({-18,.31f,-35},8,1.78f,6,{53,65,69,255});
    for(float x:{-21.75f,-14.25f}) {
        DrawCylinder({x,1.2f,-37.7f},.1f,.15f,4,10,red);
        if(m.fitted(1,1)) DrawSphere({x,5.2f,-37.7f},.33f,{78,232,255,255});
    }
    if(!m.explored) cargo({-18,1.5f,-36});
}
bool shop_check(std::string& report) {
    Voyage g;
    auto& b=g.book;
    b.day=3;
    auto& p=g.crew[0];
    auto use=[&]{g.tick(0,{.use=true},.02f);};
    report="service counter";
    p.pos={10.6f,9.2f,2.8f};
    use();use();
    if(!b.pump||b.parts!=1||b.wall!=6) return false;
    p.pos={13.6f,9.2f,4.6f};
    int base=b.quote(1).pay;
    use();g.tick(0,{.barter=true},.02f);
    if(b.assignedBuyer!=1||b.negotiated) return false;
    g.tick(0,{.special=true},.02f);
    for(int i=0;i<2;i++) g.tick(0,{.barter=true},.02f);
    if(b.forgery()!=1||b.quote(1).pay!=base+5) return false;
    p.pos={14.4f,9.2f,-2.74f};
    g.grid.switch_to(1);
    use();g.advance(8);
    if(g.grid.press!=6||!b.beacon) return false;
    use();g.advance(8);
    if(g.grid.press!=14||b.beacon) return false;
    report="pump once, D3 seal verified, offer +5, 8 s power on/off = 6/8";
    return true;
}
}
