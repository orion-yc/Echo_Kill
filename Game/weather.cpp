#include "render.hpp"
#include <algorithm>
#include <cmath>

namespace ek {
bool Voyage::outage() const {
    return (grid.paid&&grid.press<Power::pressTime&&grid.feed!=1) ||
           (grid.secured&&!grid.recovered&&grid.feed!=2&&!job.battery);
}
float Voyage::darkness() const {
    if(book.settled || job.live || job.ended) return 1.f;
    float a=std::clamp((shiftSeconds-100.f)/95.f,0.f,1.f);
    return a*a*(3-2*a);
}
float Voyage::rainfall() const {
    if(job.live || book.swell()>=3) return 1;
    if(book.swell()==2) return .57f+.14f*std::sin(shiftSeconds*.073f);
    return .06f;
}

void indicators(const Voyage& g,float t) {
    bool alarm=g.outage()||g.book.inspected||(g.job.live&&g.job.remaining<15);
    auto lamp=alarm ? Color{255,32,13,255}:Color{67,192,144,255};
    if(alarm && sinf(t*5)<-.35f) lamp={139,28,19,255};
    for(Vector3 p: {Vector3{0,4.84f,-.14f},{-2.89f,3.64f,3.56f},{3.35f,3.6f,-2.58f},
                    {13.5f,7.64f,3.92f},{10.97f,12.07f,2.54f}}) {
        DrawCylinder(p,.109f,.155f,.115f,10,{42,53,58,255});
        DrawSphereEx({p.x,p.y+.161f,p.z},.133f,8,12,lamp);
    }
}

void weather_fx(const Voyage& g,const Camera3D& camera,float t){
    auto p=camera.position;
    bool inside=(fabsf(p.x)<5.25f&&p.z>.1f&&p.z<9.48f&&p.y<5.8f)
        ||(p.x>=7 && p.x<17 && p.z>=-4.4f && p.z<9.5f && p.y<13);
    if(inside || g.rainfall()<.2f)return;
    auto width=GetRenderWidth(),height=GetRenderHeight();
    float rain=g.rainfall();
    for(int i=0;i<int(rain*740);++i){
        float k=(i%23)*.041f;
        float x=fmodf(i*197.185f+t*(125+56*k),width+40.f)-32;
        float y=fmodf(i*83.17f+t*(520+400*k),height+50.f)-24;
        float len=8+k*24;
        DrawLineV({x,y},{x+len*.23f,y+len},{185,214,235,(unsigned char)(32+53*k)});
    }
}
void weather_hud(Font ui,const Voyage& g) {
    const char* period=g.darkness()>.72f?"夜间":g.darkness()>.18f?"黄昏":"白天";
    const char* clouds=g.rainfall()>.9f?"暴雨":g.rainfall()>.2f?"阵雨":"多云";
    DrawTextEx(ui,TextFormat("%s  /  %s    浪潮 %d",period,clouds,g.book.swell()),
        {945,400},17,1,RAYWHITE);
    if(g.outage()||g.book.inspected){
        DrawRectangle(942,431,314,40,{116,30,18,230});
        const bool pressIdle=g.grid.paid&&g.grid.press<Power::pressTime&&g.grid.feed!=1;
        const bool craneIdle=g.grid.secured&&!g.grid.recovered&&g.grid.feed!=2&&!g.job.battery;
        DrawTextEx(ui,g.book.inspected?"临检已执行，查看收工账目":
            pressIdle&&craneIdle?"生产与吊装暂停，请恢复供电":
            craneIdle?"吊机失电，等待切换供电":"生产暂停，请恢复供电",
            {954,442},17,1,RAYWHITE);
    }
}
}
