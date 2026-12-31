#include "render.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>

namespace ek {
namespace {
constexpr Color iron{36,44,48,255}, zinc{112,127,131,255}, verdigris{67,97,95,255};
constexpr Color primed{155,64,36,255}, ochre{211,144,44,255}, warm{255,176,83,255};
void strut(Vector3 a,Vector3 b,float radius,Color c){
    DrawCylinderEx(a,b,radius,radius,8,c);
}
void cable(Vector3 a,Vector3 b,float sag,Color c=iron){
    Vector3 prev=a;
    for(int n=1;n<=12;n++) {
        float f=n/12.f;
        Vector3 next=Vector3Lerp(a,b,f);
        next.y-=4*f*(1-f)*sag;
        strut(prev,next,.022f,c);prev=next;
    }
}
void lattice(Vector3 p,float h,float width) {
    for(int k=0;k<3;k++) {
        float a=k*2*PI/3;
        auto a0=Vector3Add(p,{cosf(a)*width,0,sinf(a)*width});
        auto a1=Vector3Add(p,{cosf(a+2*PI/3)*width,0,sinf(a+2*PI/3)*width});
        strut(a0,Vector3Add(a0,{0,h,0}),.07f,primed);
        for(int j=0;j<6;++j)
            strut(Vector3Add(a0,{0,h*j/6,0}),Vector3Add(a1,{0,h*(j+1)/6,0}),.039f,zinc);
    }
    DrawSphereEx(Vector3Add(p,{0,h+.1f,0}),.16f,6,8,warm);
}
void tube(Vector3 p,float h,float r,Color color){
    DrawCylinder(p,r,r,h,16,color);
    for(float y:{.06f,h*.45f,h-.09f})
        DrawCylinder(Vector3Add(p,{0,y,0}),r+.043f,r+.043f,.09f,16,iron);
}
void window(Vector3 at,float w,float h,bool glow) {
    DrawCube(at,w,h,.12f,iron);
    for(int i=0;i<4;++i)
        DrawCube(Vector3Add(at,{(i-1.5f)*w/4,0,-.072f}),w*.218f,h*.8f,.035f,
            glow?Color{255,173,85,255}:Color{47,85,98,255});
    DrawCube(Vector3Add(at,{0,-h*.5f,-.06f}),w+.13f,.09f,.22f,zinc);
}
}

void skyline(float t,bool lit,bool moving) {
    for(int i=0;i<58;i++) {
        float a=i*2*PI/58;
        float radius=76+13*sinf(i*13.3f);
        float x=cosf(a)*radius,z=-21+sinf(a)*radius;
        float h=3.3f+3.1f*cosf(12.73f*i)+2.7f*sinf(i*5.22f);
        h=1.8f+fabsf(h);
        rlPushMatrix();
        rlTranslatef(x,0,z);rlRotatef(90-a*RAD2DEG,0,1,0);
        if(moving){
            if(i%5==0) for(int k=0;k<3;k++) {
                float azimuth=t*.43f+k*2*PI/3;
                strut({2,h+17,.7f},{2+7.5f*cosf(azimuth),h+17+7.5f*sinf(azimuth),.75f},.147f,iron);
            }
            if(i%3==1) strut({-4,h+7,0},{-4,h+2+sinf(t*.25f+i),0},.05f,iron);
            rlPopMatrix();
            continue;
        }
        DrawCube({0,.07f,0},11,1.84f,8,iron);
        DrawCube({0,h*.5f+.7f,0},8,h,5,i%2?verdigris:primed);
        DrawCube({0,h+.85f,0},8.4f,.28f,5.3f,iron);
        if(i%3!=1) {
            DrawCube({0,h*.45f,0},8.6f,.22f,6.3f,iron);
            DrawCube({0,h*.55f,-2.54f},7.2f,.51f,.19f,iron);
            for(int j=-2;j<3;j++) DrawCube({j*1.8f,h*.5f,-2.7f},.12f,h+.65f,.39f,iron);
            if(i%2==0) DrawCube({-1.45f,h+1.6f,.6f},3.75f,1.25f,3.7f,verdigris);
        }
        if(i%5==0) {
            strut({2,h,1},{2,h+17,1},.28f,zinc);
        }
        if(lit||i%4==1) for(int j=-2;j<=2;++j)
            DrawCube({j*1.35f,h-.1f,-2.54f},.98f,.52f,.09f,warm);
        if(i%3==0) {
            for(int k=0;k<2;k++) tube({-1.15f+2.3f*k,h+1.f,0},h*.7f+2,1.08f,zinc);
        } else if(i%3==1) {
            strut({0,h,0},{0,h+8,0},.27f,iron);
            DrawCube({0,h+7,0},13,.38f,.32f,ochre);
            strut({0,h+9,0},{5,h+7,0},.07f,iron);
        } else if(i%2) lattice({0,h,0},h+4,.65f);
        rlPopMatrix();
    }
}

void fittings(const Voyage& w) {
    const bool expanded=w.book.warehouse==2;
    for(int j=0;j<3;++j){
        float y=1.2f+4*j;
        for(float x:{7.7f,12.1f,16.6f}) {
            DrawCube({x,y+1.94f,-4.44f},.16f,3.95f,.2f,iron);
            DrawCube({x,y+.3f,-4.46f},.23f,.5f,.24f,primed);
        }
        DrawCube({12,y+3.85f,-4.53f},10.25f,.26f,.32f,iron);
        if (j!=2) {
            DrawCube({14.22f,y+.85f,-4.5f},5.52f,1.7f,.1f,verdigris);
            window({14.3f,y+2.39f,-4.51f},4.43f,1.17f,j==1&&expanded);
        }
        for(float x:{7.2f,16.97f}) {
            for(int k=0;k<6;k++){
                float z=-4.07f+2.39f*k;
                DrawCube({x,y+1.96f,z},.2f,3.92f,.13f,iron);
                if(x>16&&j==1)
                    strut({x,y+.1f,z},{x,y+3.9f,z+2.28f},.055f,ochre);
            }
        }
    }
    lattice({8.12f,13.17f,2.6f},6.5f,.42f);
    for(int i=0;i<8;i++) {
        float z=-4.f+i*1.73f;
        DrawCube({6.81f,9.06f,z},.19f,8.16f,.13f,iron);
        if(i<7) {
            DrawCube({6.74f,7.28f,z+.85f},.13f,1.45f,1.38f,iron);
            for(int k=0;k<3;k++) DrawCube({6.66f,7.28f,z+.38f+.46f*k},.055f,1.14f,.39f,
                expanded?warm:verdigris);
        }
    }
    for(int i=0;i<4;i++)
        strut({6.48f,10.55f+.29f*i,-4.24f},{6.48f,10.55f+.29f*i,9.17f},.085f,i==3?primed:zinc);
    for(float x:{7.8f,10.86f,13.89f,16.76f}) {
        DrawCube({x,6.68f,9.61f},.22f,12.81f,.25f,iron);
        tube({x,1.3f,9.86f},11.61f,.18f,primed);
    }
    for(float y:{3.65f,7.66f,11.55f})
        DrawCube({12,y,9.6f},9.6f,.7f,.14f,expanded?warm:verdigris);
    cable({8.12f,17.7f,2.6f},{14.5f,16,-3.8f},1.34f);
    tube({11.52f,13.1f,5},3.6f,.7f,primed);
    tube({13.25f,13.1f,5},2.25f,.53f,zinc);
    for(float z:{-2.5f,1.f,5.f,8.f}){
        DrawCube({12,13.3f,z},10.4f,.09f,.19f,iron);
        DrawCube({11.99f,9.03f,z},9.76f,.25f,.25f,zinc);
    }
    for(float x:{-4.85f,4.85f}) {
        for(float z:{-.04f,9.37f}) {
            DrawCube({x,3.49f,z},.34f,4.61f,.29f,iron);
            for(float y:{1.35f,5.3f}) DrawCube({x,y,z},.48f,.29f,.36f,zinc);
        }
        window({x*.653f,3.42f,-.08f},2.17f,1.08f,true);
        tube({x*.921f,1.2f,-.22f},4.38f,.106f,primed);
        for (int i=0;i<7;i++){
            float z=.53f+i*1.29f;
            DrawCube({x*1.078f,3.42f,z},.13f,4.29f,.119f,iron);
            DrawCube({x*1.084f,1.76f,z},.19f,.22f,1.36f,primed);
        }
    }
    for(float y:{3.85f,4.76f})
        strut({-5.34f,y,.4f},{-5.34f,y,8.94f},.135f,y>4?zinc:primed);
    for(float x:{-4.6f,4.6f}) {
        strut({x,5.42f,-.37f},{x,5.02f,-1.07f},.092f,iron);
        DrawCube({x,5.54f,4.64f},.37f,.27f,10.27f,iron);
    }
    DrawCube({0,5.51f,-.47f},10.8f,.16f,.89f,zinc);
    DrawCube({0,5.35f,-.91f},10.7f,.22f,.12f,iron);
    for(int i=0;i<27;i++) DrawCube({-5.06f+.39f*i,5.81f,4.61f},.08f,.115f,10,verdigris);
    cable({-4.64f,5.29f,-.79f},{1.8f,5.24f,-.8f},.87f);
    cable({2.2f,5.23f,-.86f},{4.28f,6.51f,-3.f},.66f);
    for(float s:{-1.f,1.f}) {
        for(int i=0;i<12;i++) {
            float x=(i%2?3.06f:3.34f)*s;
            DrawCube({x,2.12f,2.29f+i*.17f},.085f,1.44f,.053f,iron);
        }
        for(float z:{2.25f,4.74f}){
            tube({s*3.5f,3.35f,z},.86f,.165f,primed);
            strut({s*3.5f,4.24f,z},{s*4.67f,4.24f,z},.119f,zinc);
            DrawCube({s*3.24f,1.43f,z},.69f,.43f,.57f,iron);
        }
        for(int j=0;j<4;j++){
            float z=6.12f+j*.81f;
            DrawCube({s*4.84f,2.73f,z},.05f,2.16f,.74f,verdigris);
            DrawCube({s*4.74f,2.64f,z},.18f,.08f,.63f,zinc);
            DrawCube({s*4.73f,3.38f,z},.15f,.06f,.31f,warm);
        }
    }
    // Overhead bus, looped wire and roof exhaust.
    for(int i=0;i<4;i++) cable({-4.76f,5.25f,2.7f+i*.18f},{3.19f,5.26f,.81f+i*.2f},
        .52f+i*.15f,i%2?iron:primed);
    tube({-3.74f,5.75f,2.8f},2.83f,.34f,iron);
    tube({-2.81f,5.75f,2.82f},2.16f,.27f,primed);
    lattice({2.79f,5.75f,7.14f},3.84f,.32f);
    for(int i=0;i<6;i++) {
        float x=2.5f+.63f*i;
        strut({x,6.13f,-3},{x+.53f,6.87f,-3},.064f,ochre);
        strut({x+.53f,6.87f,-3},{x+1.06f,6.13f,-3},.063f,iron);
    }
    strut({.3f,6.91f,-3},{6.4f,6.91f,-3},.097f,primed);
    for(float x:{-5.8f,5.8f}) {
        tube({x,1.2f,-3.7f},.5f,.2f,iron);
        cable({x,.82f,-4.55f},{x,.57f,-4.62f},.37f,ochre);
    }
    for(int i=-4;i<=4;i+=2)
        strut({i-.4f,.5f,-4.59f},{i+.4f,.5f,-4.59f},.19f,iron);
    if(expanded){
        for(int n=0;n<3;n++) tube({-6.08f,1.2f,6.66f+n*.95f},2.21f,.42f,verdigris);
        for(int k=0;k<9;k++) DrawCube({-3.8f+k*.9f,5.96f,1.38f},.82f,.2f,2.06f,iron);
        for(float h:{6.23f,6.68f}) strut({-4.5f,h,-.16f},{4.5f,h,-.16f},.045f,ochre);
        for(int k=-4;k<=4;++k) strut({float(k),5.7f,-.16f},{float(k),6.7f,-.16f},.045f,ochre);
        tube({1.47f,5.82f,4.36f},3.72f,.68f,verdigris);
        cable({2.79f,9.24f,7.14f},{8.12f,15,2.6f},1.65f);
    }
    // The rescue tender has a bent antenna, broken bulwarks and a listing engine housing.
    cable({1.6f,8.74f,-45.8f},{-3.79f,7.29f,-43.92f},.35f);
    cable({1.6f,8.74f,-45.8f},{3.9f,2.27f,-40.2f},.55f);
    for(float x:{-3.93f,3.93f}) {
        strut({x,.78f,-48.74f},{x,.78f,-39.03f},.26f,iron);
        for(int i=0;i<6;i++) {
            float z=-48.31f+i*1.68f;
            DrawCube({x,.73f,z},.46f,1,.125f,zinc);
        }
        tube({x*.74f,1.2f,-39.32f},.42f,.14f,iron);
    }
    strut({-1,4.6f,-47},{-2.5f,6.8f,-47.5f},.42f,iron);
    strut({-2.5f,6.8f,-47.5f},{-2.7f,7.1f,-47.58f},.48f,primed);
    for(int i=0;i<7;++i) {
        float x=-3.f+i;
        DrawCube({x,2.23f,-45.91f},.96f,1.64f,.12f,i%2?iron:verdigris);
        DrawCube({x,4.13f,-45.79f},.98f,.105f,.22f,zinc);
    }
    for(int i=0;i<3;i++) {
        float x=-18+(i-1)*5.5f;
        DrawCube({x,.47f,-38.62f},4.8f,.22f,4.8f,iron);
        for(int j=0;j<4;j++){
            DrawCube({x-1.7f+j*1.1f,1.47f,-38.67f},.16f,2,.23f,zinc);
            strut({x-1.68f+j*1.1f,2.3f,-38.67f},{x-.9f+j*1.1f,3.1f,-38.7f},.08f,iron);
        }
        if(!i) lattice({x,.42f,-38.9f},7,.53f);
    }
    for(int i=0;i<6;i++) {
        tube({16.35f+i,2.72f,-35},.34f,.2f,i%2?primed:zinc);
        DrawSphereEx({16.4f+i,4.39f-.3f*sinf(i*.64f),-31.85f},.078f,6,8,warm);
    }
    cable({15.5f,4.53f,-31.85f},{22.5f,4.53f,-31.85f},.43f);
    for(float x:{15.1f,22.95f}){
        strut({x,1.18f,-29.96f},{x,3.55f,-29.96f},.074f,iron);
        cable({x,3.56f,-29.96f},{x,4.75f,-35},.29f);
        DrawCube({x,3.42f,-30},.18f,.29f,.18f,warm);
    }
}
void buoys(float t) {
    // Small light buoys outside the playable hull envelope.
    for(int i=0;i<10;i++){
        float x=i%2?27.f:-27.f, z=-8-i*3;
        float y=.24f+.13f*sinf(t*2.15f+i);
        tube({x,y-.6f,z},.83f,.36f,primed);
        strut({x,y,z},{x,y+1.44f,z},.054f,ochre);
        DrawSphereEx({x,y+1.47f,z},.126f,6,8,warm);
    }
}
}
