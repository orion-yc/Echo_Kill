#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
#include <initializer_list>
#include <algorithm>

namespace ek::tailor {
struct Ring {
    float y,w,depth,z=0,crease=0;
};
// Elliptical sections with smooth normals, displaced independently along each seam.
inline void form(Color cloth,std::initializer_list<Ring> shape,int sides=14) {
    struct Point {Vector3 pos,n;unsigned char shade;};
    Point prev[24],curr[24];
    auto emit=[&](Point v){
        rlColor4ub(cloth.r*v.shade/255,cloth.g*v.shade/255,cloth.b*v.shade/255,250);
        rlNormal3f(v.n.x,v.n.y,v.n.z);
        rlVertex3f(v.pos.x,v.pos.y,v.pos.z);
    };
    rlBegin(RL_TRIANGLES);
    const auto first=shape.begin(),last=shape.end()-1;
    for(auto r=first;r<=last;++r) {
        auto a=r==first?r:r-1,b=r==last?r:r+1;
        float span=std::max(.0001f,b->y-a->y);
        for(int i=0;i<sides;++i) {
            float u=i*2*PI/sides,c=cosf(u),s=sinf(u);
            float ripple=r->crease*(.7f*sinf(u*5+r->y*35)+.3f*cosf(u*7-r->y*22));
            auto n=Vector3Normalize(Vector3{c*r->depth,
                -(c*c*r->depth*(b->w-a->w)+s*s*r->w*(b->depth-a->depth)+s*r->w*(b->z-a->z))/span,
                s*r->w});
            curr[i]={{c*(r->w+ripple),r->y+ripple*.6f,r->z+s*(r->depth+ripple)},n,
                (unsigned char)std::clamp(244.f+1850*ripple,160.f,255.f)};
        }
        if(r!=first) for(int i=0;i<sides;i++){
            int j=(i+1)%sides;
            emit(prev[i]);emit(curr[i]);emit(curr[j]);
            emit(prev[i]);emit(curr[j]);emit(prev[j]);
        }
        std::copy_n(curr,sides,prev);
    }
    rlEnd();
}
inline void limb(Vector3 a,Vector3 b,float w,Color color,bool cuff=false){
    auto axis=Vector3Subtract(b,a);
    float len=Vector3Length(axis);
    if(len<.001f) return;
    axis=Vector3Scale(axis,1/len);
    rlPushMatrix();
    rlTranslatef(a.x,a.y,a.z);
    if(fabsf(axis.y)>.99999f) {
        if(axis.y<0)rlRotatef(180,1,0,0);
    } else rlRotatef(acosf(axis.y)*RAD2DEG,axis.z,0,-axis.x);
    form(color,{{-.05f,.01f,.01f},{-.012f,w*.91f,w*.88f},{.23f*len,w,w*.93f,0,.006f},
        {.38f*len,w*.98f,w,0,.009f},{.49f*len,w*.875f,w*.93f,0,.011f},
        {.68f*len,w*.94f,w*.91f,0,.009f},{.86f*len,w*.79f,w*.79f,0,.005f},
        {len,w*.71f,w*.72f},{len+.028f,.008f,.008f}},10);
    if(cuff)form({164,150,109,255},{{len*.71f,.94f*w,.94f*w},{len*.82f,.87f*w,.87f*w}},10);
    rlPopMatrix();
}
}
