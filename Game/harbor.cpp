#include "render.hpp"
#include "raymath.h"
#include <cmath>

namespace ek {
void Painter::draw(const Voyage& g,Camera3D cam,float t,int mask) const {
    ClearBackground({145,169,176,255});
    DrawRectangleGradientV(0,0,1280,480,{40,65,87,255},{166,183,183,255});
    for(auto shader:{surfaces,sea})
        SetShaderValue(shader,GetShaderLocation(shader,"eye"),&cam.position,SHADER_UNIFORM_VEC3);
    SetShaderValue(sea,GetShaderLocation(sea,"t"),&t,SHADER_UNIFORM_FLOAT);
    BeginMode3D(cam);
    BeginShaderMode(sea);
    DrawPlane({0,0,0},{460,460},WHITE);
    EndShaderMode();
    BeginShaderMode(surfaces);
    for(int i=0;i<74;++i) {
        float theta=2*PI*i/74, x=82*cosf(theta),z=82*sinf(theta)-23;
        float h=12+8*sinf(72.f*i);
        DrawCube({x,0,z},7.4f,h,8,{52,67,71,255});
        if(i%2==0) DrawCylinder({x,0,z},.44f,.74f,h,10,{49,57,63,255});
    }
    dock_model(g.grid);
    wreck_model(g.grid);
    boat_model(g.boat,g.course,t);
    if(g.owner==-1) cargo({g.parcel.x,g.parcel.y+.3f,g.parcel.z});
    if(g.delivered) cargo({-.6f,2.64f,6.5f});
    for(int i=0;i<4;++i) if(mask&(1<<i)){
        const auto& p=g.crew[i];
        if (Vector3Distance(cam.position,Vector3Add(p.pos,{0,1.48f,0}))>.6f)
            worker(p.pos,p.heading,p.walking?sinf(t*10):0,i,p.carrying);
    }
    EndShaderMode();
    EndMode3D();
    for(int i=0;i<4;++i) if(mask&(1<<i)) {
        const auto& p=g.crew[i];
        if (p.markTime<=0) continue;
        const auto to=Vector3Subtract(p.mark,cam.position);
        const auto front=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
        auto pt=GetWorldToScreen(p.mark,cam);
        if(Vector3DotProduct(to,front)<=.08f)
            pt={Vector3DotProduct(to,Vector3CrossProduct(front,{0,1,0}))>0 ? 1248.f:32.f,300.f+58*i};
        pt.x=Clamp(pt.x,32,1248); pt.y=Clamp(pt.y,100,615);
        DrawRing(pt,10,14,0,360,24,{255,175,62,255});
        DrawCircleV(pt,4,RAYWHITE);
        DrawText(TextFormat("P%d",i+1),int(pt.x)-9,int(pt.y)-32,18,RAYWHITE);
    }
}
}
