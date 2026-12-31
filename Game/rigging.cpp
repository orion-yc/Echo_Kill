#include "render.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace ek {
namespace {
constexpr Color frame{39,50,53,255},iron{79,93,97,255},brass{174,121,63,255},
    safety{190,91,44,255},ivory{204,194,151,255},rubber{22,30,32,255},steel{125,139,136,255};
constexpr float salvageZ=-42.7f;
constexpr int drive=1,head=2,both=drive|head;
void panel(float x,float y,float z,float w,float h,float d,Color c){
    DrawCube({x,y,z},w,h,d,c);
}
void shaft(Vector3 a,Vector3 b,float r,Color color,int n=10) {
    DrawCylinderEx(a,b,r,r,n,color);
}
void axle(float a,float b,float y,float z,float radius,Color material,int n=16) {
    shaft({a,y,z},{b,y,z},radius,material,n);
}
// The two pallets share a bed but each retains its own bolts and lifting eyes
// when separated for a hand-winch trip. Local Y=0 is the support plane.
void module(int part,bool core,bool mother){
    const bool motor=part==drive;
    const Color enamel=mother?Color{170,70,32,255}:Color{54,94,95,255};
    panel(0,.11f,0,1.54f,.16f,1.11f,frame);
    for(float s:{-1.f,1.f}){
        panel(0,.04f,s*.44f,1.66f,.08f,.15f,iron);
        panel(0,.225f,s*.51f,1.62f,.105f,.074f,enamel);
        for(float x:{-.68f,.68f}) {
            shaft({x,.184f,s*.42f},{x,.248f,s*.42f},.058f,steel,6);
            panel(x,1.04f,s*.526f,.077f,1.62f,.076f,enamel);
            panel(x,1.77f,s*.526f,.102f,.16f,.104f,brass);
            axle(x-.055f,x+.055f,1.81f,s*.526f,.032f,rubber,8);
        }
        panel(0,1.65f,s*.525f,1.43f,.092f,.08f,enamel);
        panel(0,1.641f,s*.573f,.79f,.04f,.012f,ivory);
        panel(s*.68f,1.65f,0,.08f,.092f,1.05f,iron);
        panel(s*.68f,.56f,0,.087f,.084f,1.05f,iron);
    }
    if(motor){
        // Sectioned flywheel, cast hub, cooling ribs, reduction case and return lines.
        axle(-.62f,.48f,.886f,0,.367f,iron,24);
        for(int k=0;k<9;k++)axle(-.56f+.091f*k,-.524f+.091f*k,.886f,0,.423f,enamel,20);
        axle(.38f,.488f,.886f,0,.488f,frame,28);
        axle(.482f,.506f,.886f,0,.456f,brass,28);
        axle(.504f,.518f,.886f,0,.405f,rubber,28);
        for(int k=0;k<8;k++) {
            float a=k*PI*.25f,c=cosf(a),s=sinf(a);
            shaft({.527f,.886f,0},{.527f,.886f+.392f*c,.392f*s},.032f,iron,8);
            axle(.515f,.56f,.886f+.43f*c,.43f*s,.021f,steel,6);
        }
        axle(.50f,.61f,.886f,0,.156f,enamel);
        axle(.61f,.67f,.886f,0,.097f,steel,8);
        panel(0,.345f,0,1.22f,.269f,.75f,iron);
        for(float z:{-.21f,.21f}){
            shaft({-.38f,1.17f,z},{-.38f,1.49f,z},.047f,brass);
            axle(-.38f,.43f,1.49f,z,.047f,brass);
            shaft({.43f,1.49f,z},{.43f,1.247f,z},.047f,brass);
        }
    }else{
        for(float z:{-.34f,.34f}){
            shaft({-.32f,.23f,z},{-.32f,1.53f,z},.152f,iron,16);
            for(float y:{.33f,1.18f,1.43f})shaft({-.32f,y,z},{-.32f,y+.064f,z},.174f,brass,16);
            shaft({.06f,.23f,z},{.06f,1.49f,z},.061f,steel);
        }
        panel(.188f,.834f,0,.54f,1.21f,.92f,enamel);
        panel(.472f,.968f,0,.048f,.762f,.785f,frame);
        for(float z:{-.202f,.202f}){
            axle(.5f,.54f,1.15f,z,.141f,rubber);
            axle(.54f,.551f,1.15f,z,.114f,ivory);
            shaft({.56f,1.15f,z},{.56f,1.224f,z+.047f},.011f,frame,6);
        }
        panel(.513f,.776f,0,.058f,.293f,.64f,rubber);
        if(core){
            panel(.581f,.776f,0,.136f,.212f,.586f,brass);
            for(int i=0;i<6;i++)panel(.66f,.782f,-.22f+i*.088f,.04f,.139f,.047f,i<2?ivory:frame);
        }
        for(int i=0;i<4;i++)panel(.474f,.305f+.067f*i,0,.037f,.021f,.61f,rubber);
    }
}
struct Route {
    int wreck=both,sled=0,dock=0,hoist=0;
};
Route route(const Voyage& world) {
    if(world.grid.secured)return {0,0,0,both};
    int landed=world.landed==2?both:world.landed?drive:0;
    int cargo=!world.tow?0:world.book.bench.fitted(1,2)?both:landed?head:drive;
    cargo&=~landed;
    return {both&~(landed|cargo),cargo,landed,0};
}
float ease(float t){
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}
// Coordinates are a pure function of the authoritative hoist timer. Time on
// the client, pauses, loss of power and reconnects cannot move a stopped load.
Vector3 highline(float progress){
    return {-2.9f+4*progress,7.12f-1.41f*progress-.38f*sinf(PI*progress),
            salvageZ+(-3.f-salvageZ)*progress};
}
struct RigPose { Vector3 carriage,load; };
RigPose pose(float seconds){
    float travel=ease((seconds-10.f)/(Power::craneTime-10.f));
    auto carriage=highline(travel);
    Vector3 load=carriage;
    load.y=1.42f+(carriage.y-2.465f-1.42f)*ease(seconds/10.f);
    return {carriage,load};
}
void rig(int parts,Vector3 pos,float course,bool core,bool mother) {
    if(!parts)return;
    rlPushMatrix();
    rlTranslatef(pos.x,pos.y,pos.z);
    rlRotatef(-course*RAD2DEG,0,1,0);
    for(int part:{drive,head})if(parts&part){
        rlPushMatrix();
        rlTranslatef(0,0,part==drive?.585f:-.585f);
        module(part,core,mother);
        rlPopMatrix();
    }
    rlPopMatrix();
}
void suspension(RigPose p){
    auto at=[&](float x,float y,float z){return Vector3Add(p.carriage,{x,y,z});};
    for(float side:{-1.f,1.f}){
        shaft(at(.12f*side,0,0),at(.31f*side,0,0),.167f,frame,16);
        shaft(at(.31f*side,0,0),at(.335f*side,0,0),.109f,safety,12);
        shaft(at(side*.115f,-.145f,0),{p.load.x+side*.115f,p.load.y+2.21f,p.load.z},.022f,steel,8);
        for(float z:{-1.111f,1.111f}){
            shaft({p.load.x+side*.68f,p.load.y+1.81f,p.load.z+z},
                  {p.load.x+side*.12f,p.load.y+2.21f,p.load.z},.028f,brass,8);
        }
    }
    panel(p.load.x,p.load.y+2.21f,p.load.z,.44f,.17f,.21f,safety);
    panel(p.carriage.x,p.carriage.y-.118f,p.carriage.z,.42f,.188f,.43f,iron);
}
}

void rigging_base(){
    for(float side:{-1.f,1.f}){
        shaft({5.13f,1.2f,-1.86f+side*1.19f},{5.13f,3.58f,-1.86f+side*1.19f},.074f,frame);
        shaft({5.13f,2.45f,-1.86f+side*1.19f},{6.72f,3.56f,-1.86f+side*1.19f},.067f,iron);
    }
    panel(5.86f,3.5f,-1.86f,1.86f,.16f,2.58f,safety);
    // Fixed receiving davit on the wreck, below the mainmast stays.
    for(float z:{salvageZ-1.22f,salvageZ+1.22f}){
        shaft({-3.79f,1.2f,z},{-3.79f,7.31f,z},.094f,frame);
        shaft({-3.79f,7.27f,z},{-2.9f,7.27f,salvageZ},.104f,safety);
        shaft({-3.79f,5.49f,z},{-3.04f,7.26f,salvageZ},.058f,iron);
        panel(-2.9f,1.303f,z,1.78f,.199f,.15f,safety);
    }
    panel(-2.9f,1.298f,salvageZ,1.79f,.201f,2.55f,frame);
    for(int n=0;n<13;n++)
        panel(-2.9f,1.407f,salvageZ-1.12f+n*.186f,1.75f,.025f,.073f,iron);
    for(float side:{-1.f,1.f}){
        Vector3 offset{.245f*side,0,0};
        for(int i=0;i<14;i++)shaft(Vector3Add(highline(i/14.f),offset),
            Vector3Add(highline((i+1)/14.f),offset),.026f,iron,7);
        shaft({1.1f+offset.x,5.71f,-3},{1.1f+offset.x,6,-3},.064f,frame);
    }
}

void rigging_model(const Voyage& g){
    const auto parts=route(g);
    const bool core=g.job.core==-1,mother=g.job.live||g.job.ended;
    rig(parts.wreck,{-2.9f,1.42f,salvageZ},0,core,mother);
    if(parts.hoist){
        auto p=pose(g.grid.crane);
        suspension(p);
        rig(parts.hoist,p.load,0,core,mother);
    }
    if(parts.sled){
        auto wake=Vector3Add(g.boat,{-4.f*sinf(g.course),-.21f,4.f*cosf(g.course)});
        shaft(g.boat,wake,.033f,brass,8);
        rlPushMatrix();
        rlTranslatef(wake.x,wake.y,wake.z);
        rlRotatef(-g.course*RAD2DEG,0,1,0);
        for(float x:{-.69f,.69f})shaft({x,-.27f,-1.39f},{x,-.27f,1.39f},.27f,frame,12);
        panel(0,0,0,1.93f,.103f,2.73f,iron);
        rlPopMatrix();
        rig(parts.sled,Vector3Add(wake,{0,.052f,0}),g.course,core,mother);
    }
    if(parts.dock)rig(parts.dock,{5.86f,3.58f,-1.86f},0,core,mother);
}

bool rigging_check(std::string& result){
    Voyage w;
    result="suspended load";
    w.grid.secured=true;
    w.grid.switch_to(2);
    w.advance(26);
    auto start=pose(0),mid=pose(w.grid.crane);
    if(start.load.y!=1.42f||mid.load.z<=-40||mid.load.z>=-6)return false;
    w.grid.switch_to(2);
    w.advance(30);
    if(Vector3Distance(mid.load,pose(w.grid.crane).load)>.0001f||w.grid.recovered)return false;
    w.grid.switch_to(2);w.advance(26);
    if(!w.grid.recovered||Vector3Distance(pose(w.grid.crane).load,{1.1f,3.245f,-3})>.001f)return false;
    for(int i=0;i<=520;i++){
        auto p=pose(i*.1f);
        if(p.load.z>salvageZ+.001f&&p.load.y<3.2f)return false;
        if(p.load.y+2.25f>p.carriage.y)return false;
    }
    result="manual split load";
    w=Voyage{};
    for(int trip=0;trip<2;trip++){
        w.tow=true;
        auto r=route(w);
        if(r.sled!=(trip?head:drive)||r.dock!=(trip?drive:0)||r.wreck!=(trip?0:head))return false;
        w.unload_rig();
    }
    if(route(w).dock!=both||route(w).wreck||route(w).sled)return false;
    w=Voyage{};
    w.book.bench.fit(1,2);w.tow=true;
    if(route(w).sled!=both||route(w).wreck)return false;
    result="521 clearance samples; 26s load held across 30s idle; deck, sled and dock mutually exclusive";
    return true;
}
}
