#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
#include <initializer_list>
#include <algorithm>
#include <array>

namespace ek::tailor {
struct Ring {
    float y,w,depth,z=0,crease=0;
};
// Elliptical sections with smooth normals, displaced independently along each seam.
inline void form(Color cloth,std::initializer_list<Ring> shape,int sides=14) {
    struct Point {Vector3 pos,n;unsigned char shade;};
    Point prev[24],curr[24];
    auto emit=[&](Point v,int i){
        rlColor4ub(cloth.r*v.shade/255,cloth.g*v.shade/255,cloth.b*v.shade/255,cloth.a==255?250:cloth.a);
        rlTexCoord2f(float(i)/sides,v.pos.y);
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
            emit(prev[i],i);emit(curr[i],i);emit(curr[j],i+1);
            emit(prev[i],i);emit(curr[j],i+1);emit(prev[j],i+1);
        }
        std::copy_n(curr,sides,prev);
    }
    rlEnd();
    rlTexCoord2f(0,0);
}
// One continuous sweep through both bones. The central arc spreads the bend
// over the elbow/knee instead of intersecting two rigid, capped cylinders.
inline void garment(Vector3 root,Vector3 joint,Vector3 end,Color color,bool sleeve) {
    struct Cut { float t,radius,fold; };
    static constexpr Cut profile[]={
        {-.27f,.06f,0},{-.19f,.77f,0},{-.05f,1.f,.01f},{.13f,1.04f,.035f},
        {.34f,.95f,.026f},{.52f,.92f,.055f},{.61f,.84f,.068f},{.67f,.92f,.05f},
        {.78f,.84f,.054f},{.91f,.87f,.035f},{1.f,.86f,.023f},{1.13f,.82f,.037f},
        {1.26f,.88f,.053f},{1.37f,.86f,.041f},{1.52f,.79f,.072f},
        {1.61f,.835f,.048f},{1.71f,.75f,.052f},{1.77f,.78f,.013f},
        {1.87f,.74f,.013f},{1.89f,.67f,.01f},{1.99f,.63f,.01f},{2.04f,.25f,0}
    };
    constexpr int rows=std::size(profile),sides=14;
    struct Vertex {Vector3 p,n;};
    Vertex v[rows][sides];
    const Vector3 upper=Vector3Subtract(joint,root),lower=Vector3Subtract(end,joint);
    Vector3 right{1,0,0};
    for(int j=0;j<rows;++j){
        auto [t,radius,fold]=profile[j];
        const float w=std::clamp((t-.6f)/.8f,0.f,1.f);
        // Integral of a linear tangent blend, exact on either straight part.
        float u=t>1.4f?t-1.f:.4f*w*w;
        auto center=Vector3Add(root,Vector3Add(Vector3Scale(upper,t-u),Vector3Scale(lower,u)));
        auto axis=Vector3Normalize(Vector3Lerp(upper,lower,w));
        auto front=Vector3Normalize(Vector3CrossProduct(right,axis));
        right=Vector3CrossProduct(axis,front);
        for(int i=0;i<sides;i++){
            float angle=i*2.f*PI/sides;
            float crease=fold*(sinf(3*angle+12*t)+.65f*cosf(5*angle-7*t));
            float r=(sleeve?.109f:.126f)*(radius+crease);
            auto round=Vector3Add(Vector3Scale(right,cosf(angle)*r),Vector3Scale(front,sinf(angle)*r*.96f));
            v[j][i].p=Vector3Add(center,Vector3Add(round,Vector3Scale(axis,crease*.066f)));
        }
    }
    for(int j=0;j<rows;++j)for(int i=0;i<sides;++i){
        auto along=Vector3Subtract(v[std::min(j+1,rows-1)][i].p,v[std::max(j-1,0)][i].p);
        auto around=Vector3Subtract(v[j][(i+1)%sides].p,v[j][(i+sides-1)%sides].p);
        v[j][i].n=Vector3Normalize(Vector3CrossProduct(along,around));
    }
    rlBegin(RL_TRIANGLES);
    for(int j=1;j<rows;j++){
        Color panel=sleeve&&j==18?Color{184,171,129,255}:sleeve&&j>=20?Color{49,52,46,255}:color;
        rlColor4ub(panel.r,panel.g,panel.b,242);
        auto emit=[&](int row,int i){
            const auto& a=v[row][i%sides];
            rlTexCoord2f(float(i)/sides,profile[row].t*.5f);
            rlNormal3f(a.n.x,a.n.y,a.n.z);
            rlVertex3f(a.p.x,a.p.y,a.p.z);
        };
        for(int i=0;i<sides;i++){
            emit(j-1,i);emit(j,i);emit(j,i+1);
            emit(j-1,i);emit(j,i+1);emit(j-1,i+1);
        }
    }
    rlEnd();
    rlTexCoord2f(0,0);
}
}
