#include "render.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace ek {
namespace {
constexpr Color iron{43,54,59,255},hull{42,86,94,255},rust{162,62,28,255},rail{213,143,47,255},
    zinc{145,160,154,255},rubber{25,28,29,255},lamp{255,180,86,255},cool{152,225,255,255};
void bar(Vector3 a,Vector3 b,float r,Color c){
    DrawCylinderEx(a,b,r,r,8,c);
}
void plate(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color paint){
    auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
    rlBegin(RL_TRIANGLES);
    rlNormal3f(n.x,n.y,n.z);
    rlColor4ub(paint.r,paint.g,paint.b,255);
    for(auto v:{a,b,c,a,c,d})rlVertex3f(v.x,v.y,v.z);
    rlEnd();
}
void fender(Vector3 center,Vector3 axis){
    auto arc=[&](int j){
        float a=2*PI*j/16;
        return Vector3Add(center,Vector3Add(Vector3Scale(axis,.39f*cosf(a)),{0,.39f*sinf(a),0}));
    };
    for(int j=0;j<16;j++)bar(arc(j),arc(j+1),.154f,rubber);
    for(int j:{2,6}){
        auto eye=arc(j);
        bar(eye,Vector3Add(eye,{0,.59f,0}),.038f,zinc);
    }
}
void tow_post(float x,float z){
    DrawCube({x,1.28f,z},1.66f,.16f,.9f,iron);
    for(float dx:{-.46f,.46f}){
        DrawCylinder({x+dx,1.34f,z},.19f,.23f,.61f,14,rust);
        DrawCylinder({x+dx,1.92f,z},.28f,.28f,.12f,14,rail);
    }
    bar({x-.92f,1.78f,z},{x+.92f,1.78f,z},.081f,iron);
}
}

void tug_hull(){
    // Broad shoulders keep the existing dock above the waterline. Each side
    // then tapers through a double chine to a blunt towing bow.
    struct Rib { float half,z; };
    const Rib ribs[]={{.04f,-13.3f},{3.6f,-13.15f},{6.8f,-12.42f},{9.5f,-11.05f},
        {12.f,-9.1f},{13.68f,-6.68f},{14.35f,-4.49f},{14.35f,.12f},{14.35f,5.8f},{14.35f,9.65f}};
    for(float s:{-1.f,1.f}){
        auto point=[&](Rib r,float y){
            float k=y<0?.93f:1.f;
            return Vector3{7+s*r.half*k,y,r.z*k};
        };
        for(int i=1;i<int(std::size(ribs));i++){
            const auto a=ribs[i-1],b=ribs[i];
            auto strip=[&](float low,float high,Color color){
                auto l=point(a,low),r=point(b,low),u=point(a,high),v=point(b,high);
                if(s>0)plate(l,u,v,r,color);else plate(l,r,v,u,color);
            };
            strip(-1.7f,.24f,rust);strip(.24f,1.18f,hull);strip(1.18f,1.45f,iron);
            strip(1.45f,1.56f,rail);
            auto l=point(a,1.18f),r=point(b,1.18f);
            constexpr float center=7.f;
            if(i<=6){
                Vector3 c{center,1.18f,l.z},d{center,1.18f,r.z};
                if(s>0)plate(c,d,r,l,hull);else plate(c,l,r,d,hull);
            }
            bar(point(a,1.14f),point(b,1.14f),.095f,rubber);
            bar(point(a,1.55f),point(b,1.55f),.048f,zinc);
            for(int j=0;j<3;++j){
                float u=j/3.f;
                auto p=Vector3Lerp(l,r,u);
                bar(p,{p.x,2.13f,p.z},.036f,zinc);
            }
            for(float h:{1.81f,2.13f})bar(point(a,h),point(b,h),.033f,rail);
            auto dir=Vector3Normalize(Vector3Subtract(r,l));
            auto mid=Vector3Lerp(l,r,.5f);
            fender({mid.x+.18f*s*dir.z,.77f,mid.z-.18f*s*dir.x},dir);
        }
        const float x=7+6.6f*s;
        tow_post(x,-9.7f);
        bar({x,1.18f,-11.5f},{x,3.63f,-11.5f},.09f,iron);
        for(float y:{2.35f,2.85f,3.44f})DrawCylinder({x,y,-11.5f},.13f,.13f,.13f,10,rail);
        DrawCylinder({x,3.57f,-11.5f},.17f,.19f,.32f,12,s<0?Color{255,29,13,255}:cool);
        DrawCylinder({x,3.89f,-11.5f},.22f,.18f,.09f,12,iron);
        for(int i=0;i<5;++i)DrawCube({7+s*(1.3f+i*.44f),1.196f,-10},.23f,.023f,1.08f,rail);
    }
    for(float x:{4.15f,9.85f}){
        DrawCube({x,1.55f,-12.97f},1.24f,2.96f,.82f,iron);
        for(int j=0;j<8;++j)DrawCube({x,.32f+.35f*j,-13.44f},1.43f,.26f,.47f,rubber);
        DrawCube({x,3.09f,-13.08f},1.39f,.2f,.98f,rail);
        DrawCube({x,2.67f,-12.49f},.84f,.28f,.17f,lamp);
    }
    // Drum and two cheek plates of the towing winch.
    DrawCube({7,1.31f,-6.8f},4.1f,.24f,2.18f,iron);
    for(int j=0;j<23;j++){
        float x=5.9f+j*.1f;
        bar({x,2.06f,-6.8f},{x+.094f,2.06f,-6.8f},.56f,zinc);
    }
    for(float s:{-1.f,1.f}){
        float x=7+s*1.29f;
        DrawCylinderEx({x,2.06f,-6.8f},{x+.14f*s,2.06f,-6.8f},.77f,.77f,20,rust);
        DrawCube({x+.29f*s,1.89f,-6.8f},.24f,1.05f,1.37f,rail);
    }
}

Camera3D departure_camera(int route,float age){
    const float travel=1.f-std::exp(-age*.15f);
    if(route==1)return {{-44+4*travel,11.2f+travel,-40},{-25,3.8f,-64},{0,1,0},47,CAMERA_PERSPECTIVE};
    if(route==2)return {{-13-7*travel,7.6f+3.6f*travel,-29-6*travel},{12,4,-4},{0,1,0},48,CAMERA_PERSPECTIVE};
    const float z=escape_skiff(age).z;
    return {{-9.1f,3.64f,z-4.95f},{-1.72f,1.28f,z+.87f},{0,1,0},46,CAMERA_PERSPECTIVE};
}
Vector3 escape_skiff(float age){
    return {-4.25f,.62f,-8.25f-13.f*(1.f-std::exp(-age*.1f))};
}

void lower_quarter(float age){
    // A continuous feeder passes over the pontoons. The relays close in order.
    Vector3 previous{-31,6,-61};
    for(int i=0;i<5;++i){
        const float x=-31+7.45f*i,z=-61.f-1.3f*sinf(i*1.75f);
        const bool live=age>.38f+i*.79f;
        float h=i%2?5.94f:4.5f;
        const Vector3 pole{x-2.9f,h+2.55f,z+2.4f};
        if(i){
            auto p=previous;
            for(int j=1;j<=12;++j){
                float u=j/12.f;
                auto q=Vector3Lerp(previous,pole,u);q.y-=3.9f*u*(1-u);
                bar(p,q,.046f,iron);p=q;
            }
        }
        previous=pole;
        DrawCube({x,.31f,z},7.24f,1.34f,7.84f,hull);
        DrawCube({x,(h+1)*.5f,z-.59f},6.33f,h-1,4.78f,i%2?rust:hull);
        DrawCube({x,h+.09f,z-.59f},6.73f,.18f,5.3f,zinc);
        bar({pole.x,.99f,pole.z},pole,.082f,iron);
        DrawSphereEx(pole,.158f,7,10,live?cool:rubber);
        for(float side:{-1.f,1.f}){
            for(int k=0;k<=4;++k){
                float u=x-3.15f+1.575f*k;
                if(side>0)bar({u,.98f,z+3.61f},{u,2.02f,z+3.61f},.04f,rail);
                bar({u,.97f,z+side*1.88f},{u,h+.14f,z+side*1.88f},.065f,iron);
            }
            bar({x-3.49f,1.99f,z+side*3.6f},{x+3.49f,1.99f,z+side*3.6f},.044f,rail);
        }
        for(float y=2.36f;y<h;y+=1.56f){
            DrawCube({x,y-.61f,z+1.93f},6.65f,.15f,.52f,iron);
            for(int j=0;j<8;++j){
                float wx=x+(j-3.5f)*.77f;
                int room=(j*11+int(y*7)+i*3)%13;
                Color pane=!live||room==2?iron:room==5?cool:room<6?Color{255,201,130,255}:lamp;
                DrawCube({wx,y,z+1.834f},.63f,.83f,.09f,pane);
                DrawCube({wx,y+.12f,z+1.9f},.7f,.052f,.08f,iron);
            }
        }
        for(int j=0;j<5;++j){
            const float ux=x+(j-2)*1.34f;
            DrawCube({ux,.74f,z+3.95f},.75f,.17f,.074f,live?lamp:iron);
        }
        DrawCylinder({x+1.3f,h,z},.73f,.78f,1.48f,16,zinc);
        DrawCylinder({x+1.3f,h+1.42f,z},.86f,.86f,.14f,16,iron);
        bar({x+.3f,h,z+.38f},{x+.3f,h+2.33f,z+.38f},.135f,rust);
        for(float y=1.12f;y<h+.6f;y+=.42f)
            bar({x+2.4f,y,z+2.15f},{x+2.97f,y,z+2.15f},.039f,zinc);
        for(float dx:{2.4f,2.97f})
            bar({x+dx,1,z+2.15f},{x+dx,h+.69f,z+2.15f},.055f,rail);
        for(int j=0;j<3;++j)DrawCube({x-1.81f,h+.47f+.17f*j,z},1.94f,.14f,1.4f,iron);
    }
}
}
