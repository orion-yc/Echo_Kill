#include "render.hpp"
#include <cmath>

namespace ek {
void Painter::draw(const Voyage& g,Camera3D cam,float t,int count) const {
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
    dock_model();
    wreck_model();
    boat_model(g.boat,g.course,t);
    if(g.owner==-1) cargo({g.parcel.x,g.parcel.y+.3f,g.parcel.z});
    if(g.delivered) cargo({-.6f,2.64f,6.5f});
    for(int i=0;i<count;++i){
        const auto& p=g.crew[i];
        worker(p.pos,p.heading,p.walking?sinf(t*10):0,i,p.carrying);
    }
    EndShaderMode();
    EndMode3D();
}
}
