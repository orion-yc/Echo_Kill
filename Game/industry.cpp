#include "render.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>

namespace ek {
namespace {
constexpr Color tar{24,31,31,255},peel{174,68,32,255},chrome{150,160,151,255},panel{67,86,86,255},
                amber{252,178,87,255},green{67,147,125,255},brass{186,142,65,255};
void rod(Vector3 a,Vector3 b,float r,Color c){
    DrawCylinderEx(a,b,r,r,r>.08f?18:8,c);
}
void bend(Vector3 a,Vector3 b,Vector3 c,float r,Color paint) {
    rod(a,b,r,paint);rod(b,c,r,paint);
    DrawSphereEx(b,r*1.03f,6,10,paint);
    for(auto end:{a,c}) {
        Vector3 d=Vector3Normalize(Vector3Subtract(end,b));
        rod(Vector3Add(b,Vector3Scale(d,.12f)),Vector3Add(b,Vector3Scale(d,.18f)),r*1.34f,tar);
    }
}
void wheel(Vector3 p,float r,float spin,bool dial) {
    const Vector3 forward{0,0,-1};
    auto arc=[&](float a,float size){return Vector3Add(p,{cosf(a)*size,sinf(a)*size,0});};
    rod(Vector3Add(p,{0,0,.13f}),p,r*.94f,tar);
    if(dial) {
        rod(p,Vector3Add(p,{0,0,-.017f}),.89f*r,{227,210,158,255});
        for(int i=0;i<=14;++i) {
            float a=i*.305f-.56f;
            auto dz=Vector3Scale(forward,.024f);
            rod(Vector3Add(arc(a,.64f*r),dz),Vector3Add(arc(a,.82f*r),dz),.006f,i<4?peel:tar);
        }
        rod(Vector3Add(p,{0,0,-.034f}),Vector3Add(arc(spin,.74f*r),{0,0,-.034f}),.008f,tar);
    } else {
        for(int i=0;i<24;++i) {
            float a=spin+i*PI/12;
            rod(arc(a,r),arc(a+PI/12,r),.033f,peel);
            if(i%4==0) rod(p,arc(a,r),.024f,peel);
        }
    }
    rod(p,Vector3Add(p,{0,0,-.061f}),r*.145f,brass);
}
void rack(Vector3 p,int cols) {
    for(int j=0;j<=cols;j++) DrawCube({p.x+j*.86f,p.y+1.18f,p.z},.066f,2.42f,.57f,tar);
    for(int floor=0;floor<4;floor++){
        float y=p.y+.21f+.63f*floor;
        DrawCube({p.x+.43f*cols,y,p.z},.86f*cols,.076f,.6f,chrome);
        for(int k=0;k<cols;++k) {
            float x=p.x+k*.86f+.43f;
            if((k+floor)%3==0) {
                DrawCube({x,y+.21f,p.z},.67f,.34f,.48f,panel);
                DrawCube({x,y+.26f,p.z-.26f},.26f,.074f,.035f,brass);
            } else for(int i=-1;i<=1;++i){
                Vector3 a{x+i*.22f,y+.038f,p.z};
                auto b=Vector3Add(a,{0,.25f+.09f*cosf(i*7+k*8+floor),0});
                rod(a,b,.09f,i==0?peel:green);
                rod(b,Vector3Add(b,{0,.047f,0}),.062f,tar);
            }
        }
    }
}
}

void instruments(const Voyage& g,float t){
    for(float sign:{-1.f,1.f}){
        rlPushMatrix();
        rlTranslatef(sign*3,1.2f,3.51f);rlRotatef(90*sign,0,1,0);
        wheel({-.84f,1.45f,-.16f},.23f,1.8f+.3f*sinf(g.grid.press*2),true);
        wheel({.84f,1.45f,-.16f},.23f,.84f+.23f*sinf(t*1.7f),true);
        rlPopMatrix();
    }
    for(float x:{8.2f,8.9f}) wheel({x,10.68f,1.97f},.24f,t*.01f,true);
    wheel({13.68f,6.94f,3.53f},.18f,g.grid.press,false);
}
void industry(const Voyage& g){
    for(float sign:{-1.f,1.f}) {
        rlPushMatrix();
        rlTranslatef(sign*3,1.2f,3.51f);rlRotatef(90*sign,0,1,0);
        for(int i=0;i<9;i++) {
            DrawCube({-.93f,.53f+.066f*i,-.09f},.59f,.036f,.12f,tar);
            DrawCube({.93f,.53f+.066f*i,-.09f},.59f,.036f,.12f,tar);
        }
        for(float x:{-1.34f,1.34f})
            bend({x,.12f,-.081f},{x,2.54f,-.081f},{x,2.54f,1.1f},.067f,chrome);
        for(int i=0;i<6;i++){
            DrawCube({-.5f+i*.2f,1.52f,-.079f},.13f,.1f,.09f,i<2?amber:tar);
            DrawCube({-.5f+i*.2f,.45f,-.06f},.16f,.27f,.11f,i%2?green:tar);
        }
        rlPopMatrix();
    }
    rack({-3.52f,1.2f,8.71f},3);
    rack({8.14f,9.2f,8.57f},5);
    rack({11.6f,5.2f,8.67f},5);
    rack({16.8f,1.18f,-35.94f},5);
    for(int i=0;i<3;i++) {
        float x=12.65f+i*.85f;
        wheel({x,6.46f,3.56f},.25f,i*2.25f+g.book.bench.symbol*.785f,true);
        DrawCube({x,5.64f,3.87f},.78f,.6f,.17f,panel);
        DrawCube({x,5.82f,3.73f},.27f,.09f,.13f,tar);
        bend({x,7.3f,5.47f},{x,8.41f,5.47f},{x,8.41f,8.9f},.097f,i?chrome:peel);
    }
    for(float x:{8.2f,8.9f}) {
        bend({x,10.5f,2.53f},{x,11.93f,2.53f},{x,11.93f,8.82f},.16f,green);
        for(int i=0;i<6;i++) DrawCube({x,11.96f,2.56f+i*1.16f},.39f,.44f,.06f,tar);
    }
    for(int i=0;i<4;i++){
        float px=12.1f+i*.98f;
        DrawCube({px,9.8f,5.51f},.92f,.84f,.16f,green);
        DrawCube({px,9.91f,5.4f},.22f,.09f,.12f,brass);
        DrawCube({px,11.9f,8.95f},.95f,1.13f,.075f,tar);
        DrawCube({px,11.9f,8.89f},.81f,.98f,.08f,amber);
        DrawCube({px,11.9f,8.82f},.053f,1.01f,.07f,tar);
    }
    for(float z:{-43.f,-40.f}) {
        float x=z< -42?-20.8f:-15.64f;
        float h=z< -42?8.8f:4.25f;
        DrawCube({x,h*.5f-.63f,z},4.8f,h+1.26f,3.2f,{98,105,103,255});
        for(float y=1.5f;y<h;y+=2.5f){
            DrawCube({x,y-1,z+1.67f},5,.17f,.91f,tar);
            for(int k=-1;k<=1;k++) {
                DrawCube({x+k*1.45f,y,z+1.62f},1.05f,1.28f,.08f,tar);
                DrawCube({x+k*1.45f,y,z+1.66f},.065f,1.28f,.1f,chrome);
                if(y<h-1) DrawCube({x+k*1.45f,y+.13f,z+1.7f},1.05f,.06f,.08f,panel);
            }
        }
        for(int i=0;i<8;i++) {
            float off=sinf(i*61.9f)*1.92f;
            rod({x+off,h,z},{x+off+.27f*sinf(i),h+1+.73f*cosf(i*3.f),z},.037f,peel);
        }
    }
    wheel({2.1f,1.83f,5.93f},.17f,1.3f,true);
    for(int i=0;i<4;i++){
        float x=16.1f+1.91f*i;
        DrawCube({x,1.98f,-34.57f},1.84f,1.39f,.16f,green);
        wheel({x,2.21f,-34.38f},.23f,1.54f*i,i%2==0);
    }
}
}
