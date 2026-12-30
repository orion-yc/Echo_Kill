#include "voyage.hpp"
#include <algorithm>
#include <cmath>

namespace ek {
static Vector3 station(Work job,int slot){
    float offset=(slot-1.5f)*.53f;
    switch(job) {
    case Work::Press: return {-2.32f,1.2f,3.44f+offset};
    case Work::Shop: return {offset,1.2f,5.48f};
    case Work::Repair: return {-3.12f+offset,1.2f,-3.11f};
    case Work::Salvage: return {1.92f+offset,1.2f,-3.1f};
    case Work::Refine: return {2.42f,1.2f,3.15f+offset};
    default:return {2.46f,1.2f,4.f+offset};
    }
}
void Voyage::possess(int i) {
    if(online!=1 || i<1 || i>3 || lift.moving()) return;
    std::swap(crew[0],crew[i]);
    std::swap(stalled[0],stalled[i]);
    auto change=[&](int& v){if(v==0)v=i;else if(v==i)v=0;};
    change(helm);change(owner);change(job.core);
}

const char* Voyage::status(int i) const {
    if(held&(1u<<i)) return "重连中";
    if(book.completed&(1<<i)) {
        if(book.jobs[i]==Work::Press && book.running) return grid.feed==1?"开机中":"等待通电";
        return "工时已用";
    }
    if(stalled[i]>1.2f) return "路径受阻";
    auto f=book.forecast();
    if(f.issue==Issue::Parts && (book.jobs[i]==Work::Press||book.jobs[i]==Work::Repair)) return "缺废件";
    if(f.issue==Issue::Common && book.jobs[i]==Work::Refine) return "缺一级货";
    if(f.issue==Issue::Cash && book.jobs[i]==Work::Upgrade) return "缺港币";
    if(online&(1u<<i)) return "手动";
    if(crew[i].driving||crew[i].carrying||crew[i].zone!=Zone::Yard) return "待接管";
    return crew[i].walking?"前往工位":"就位";
}
void Voyage::assistants(float dt) {
    if(dt<=0||job.ended) return;
    for(int i=1;i<4;i++) {
        if((online|held|lift.riders)&(1u<<i)) continue;
        auto& p=crew[i];
        p.walking=false;
        if(p.driving || p.carrying || p.zone!=Zone::Yard) continue;
        auto q=station(book.jobs[i],i);
        auto a=p.pos;
        if(a.y>1.4f) {stalled[i]+=dt;continue;}
        if(a.x>5.35f) q={4,1.2f,-1};
        else if(a.z>.6f && q.z<0) q={0,1.2f,.5f};
        else if(a.z<-.46f && q.z>0) q={0,1.2f,-.38f};
        else if(fabsf(a.z)<=.6f && fabsf(q.z)>1.f) q={0,1.2f,q.z>0?.76f:-.78f};
        if(std::hypot(a.x-q.x,a.z-q.z)<.105f) {stalled[i]=0;continue;}
        tick(i,{.forward=1,.yaw=atan2f(q.x-a.x,a.z-q.z)},dt*.74f);
        stalled[i]=(a.x==p.pos.x && a.z==p.pos.z)?stalled[i]+dt:0;
    }
}
bool companion_check(std::string& report) {
    Voyage w;
    report="unattended route";
    for(int n=0;n<420;n++) w.assistants(1.f/60);
    for(int i=1;i<4;++i){
        auto q=station(w.book.jobs[i],i);
        auto p=w.crew[i].pos;
        if(std::hypot(p.x-q.x,p.z-q.z)>.2f) {report+=std::to_string(i);return false;}
    }
    w.crew[0].carrying=true;w.owner=0;
    w.possess(2);
    if(w.owner!=2||!w.crew[2].carrying) return false;
    w.possess(2);w.possess(2);
    w.crew[0].driving=true;w.helm=0;w.possess(3);
    if(w.helm!=3||w.owner!=2||!w.crew[3].driving) return false;
    w.grid.switch_to(1);w.advance(0);
    if(w.grid.press) return false;
    w.crew[1].zone=Zone::Wreck;w.crew[1].pos={2.75f,1.2f,-45.25f};
    if(w.target(1)==Act::Rescue) return false;
    w.online=3;w.tick(1,{.use=true},.016f);w.tick(1,{.use=true},.016f);
    if(w.book.cash!=11||w.book.wall!=6||!w.book.rescued) return false;
    report="three priority paths, handoff of cargo and helm, time paused, rescue once";
    return true;
}
}
