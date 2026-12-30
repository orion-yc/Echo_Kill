#include "render.hpp"
#include "raymath.h"
#include "trace.hpp"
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
        if(g.book.route==1&&g.book.stage==3) {
            for(int k=0;k<4;k++) DrawCube({x-2.4f+1.5f*k,h*.39f,z+(z<0?4.02f:-4.02f)},
                .78f,.91f,.1f,{255,198,102,255});
        }
        if(i%2==0) DrawCylinder({x,0,z},.44f,.74f,h,10,{49,57,63,255});
    }
    const int ending=g.book.stage==3?g.book.route:0;
    if(ending==2) {
        DrawCube({5,-.28f,2},34,1.3f,14,{40,54,61,255});
        for(float x:{-6.f,4.f,14.f}) {
            DrawCylinderEx({x,.05f,9.4f},{x,.05f,12.55f},.64f,.86f,16,{44,58,60,255});
            for(int i=0;i<12;i++) {
                float z=fmodf(t*6.f+i*1.3f,16.f);
                DrawSphereEx({x+sinf(i*3.f),.03f,12.f+z},.14f+z*.037f,5,8,{154,194,204,255});
            }
        }
    }
    dock_model(g.grid);
    if(g.book.sign){
        const Color styles[]={{197,142,69,255},{84,203,169,255},{228,138,63,255},{123,111,191,255}};
        DrawCube({0,5,-.07f},3.3f,.62f,.18f,styles[g.book.sign]);
        for(int i=0;i<g.book.sign;++i) DrawCube({-.45f+i*.45f,5,-.185f},.18f,.36f,.08f,WHITE);
    }
    lift_model(g.lift);
    shop_model(g,t);
    if(g.book.route==3 && ((g.book.stage==1)||(g.book.stage>=2&&!g.book.witness)))
        worker({2.7f,1.2f,5.3f},PI,0,3,false);
    market_model(g.book);
    wreck_model(g.grid);
    if(g.online!=1&&!g.book.rescued&&!g.book.worked)
        worker({2.75f,1.2f,-45.25f},PI,0,3,false);
    if (ending==3) {
        boat_model({-5,.62f,-12},0,t);
        worker({-5,.62f,-12},0,0,0,false);
        if(g.book.witness) worker({-5,.62f,-10.94f},0,0,3,false);
    } else boat_model(g.boat,g.course,t);
    if(g.tow) {
        auto wake=Vector3Add(g.boat,{-3.85f*sinf(g.course),-.18f,3.85f*cosf(g.course)});
        DrawCylinderEx(g.boat,wake,.048f,.048f,8,{155,129,71,255});
        DrawCube(wake,1.62f,.6f,1.44f,{43,55,66,255});
        DrawCube(Vector3Add(wake,{0,.64f,0}),1.27f,.69f,1.26f,{181,72,34,255});
    }
    if(g.owner==-1) cargo({g.parcel.x,g.parcel.y+.3f,g.parcel.z});
    if(g.delivered) cargo({-.6f,2.64f,6.5f});
    for(int i=0;i<4;++i) if(mask&(1<<i)){
        if(ending==3 && (i==0||i==3)) continue;
        const auto& p=g.crew[i];
        if (Vector3Distance(cam.position,Vector3Add(p.pos,{0,1.48f,0}))>.6f)
            worker(p.pos,p.heading,p.walking?sinf(t*10):0,i,p.carrying);
    }
    EndShaderMode();
    EndMode3D();
    int last=returned_on(g.book,g.book.day);
    if(!last) last=next_record(g.book,0,-1);
    if(last && cam.position.z>0 && cam.position.z<6.48f &&
       cam.target.z>cam.position.z && fabsf(cam.position.x)<3.5f) {
        auto shown=trace(g.book,last);
        Vector2 marker=GetWorldToScreen({-.2f-.45f*shown.buyer,2.64f+shown.buyer*.65f,8.91f},cam);
        DrawRing(marker,11,14,0,360,28,ORANGE);
        auto tag=GetWorldToScreen({-1.1f,2.48f,5.92f},cam);
        DrawRectangle(int(tag.x)-67,int(tag.y)-17,134,34,{230,212,172,255});
        DrawText(TextFormat("M   # %05d",shown.code),int(tag.x)-55,int(tag.y)-10,20,{37,37,31,255});
    }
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
