#include "performance.hpp"
#include "render.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <thread>

namespace ek {
Performance::Performance(int scenario,int tcp):scene(scenario),port(tcp) {
    if(scene<0||scene>3||port<32000||port>48000) throw std::invalid_argument("measurement");
    dir=init_storage(true)/"Performance"/std::to_string(port);
    fs::create_directories(dir);
    log.open(dir/"measurement.log");
    ms.reserve(36000);
}
bool Performance::open(Session& net) {
    if(GetRenderWidth()!=1920||GetRenderHeight()!=1080||IsWindowState(FLAG_VSYNC_HINT)) return false;
    log<<"scene="<<scene<<" 1920x1080 medium 100% vsync=0 cap=0 warmup=15s measure=60s"<<std::endl;
    if(scene==3) {
        if(!net.open(port,true))return false;
        log<<"listening "<<port<<std::endl;
    }
    return true;
}
bool Performance::arrange(Voyage& g,const Session& net,float& yaw){
    if(scene==3&&net.present!=15){
        if(prepared||GetTime()>24) throw std::runtime_error("incomplete multiplayer load");
        return false;
    }
    if(!prepared){
        prepared=true;
        auto& b=g.book;
        b.day=scene==2?7:scene==0?1:15;
        g.shiftSeconds=scene==2?205:0;
        if(scene==0) g.crew[0].pos={0,1.2f,2.5f};
        if(scene==1||scene==3) {
            b.parts=40;b.improved=true;b.warehouse=2;b.mother=3;b.extension=1;b.craneRights=1;
            b.bench.blueprints=3;b.bench.slots=2;
            b.bench.fit(0,1);b.bench.fit(0,3);b.bench.fit(1,2);b.bench.fit(2,1);
            b.beacon=true;
            for(int i=0;i<4;i++){
                auto& p=g.crew[i];
                p.pos=scene==1?Vector3{11.54f+i*1.25f,5.2f,2.6f}:Vector3{1.3f+.55f*i,1.2f,-1.6f};
                p.heading=scene==1?PI:1.25f;
            }
            if(scene==1){
                g.operate(0,1);g.operate(0,1);g.operate(0,1);
                yaw=PI-.54f;
            } else {
                g.grid.secured=true;g.grid.feed=2;
                yaw=.98f;
            }
        }
        if(scene==2) {
            b.beacon=true;
            g.helm=0;g.boat={-8.f,.62f,-21.f};g.speed=8.6f;
            auto& p=g.crew[0];p.zone=Zone::Skiff;p.driving=true;p.pos=g.boat;
        }
    }
    if(scene==1) {
        if(!g.book.running) throw std::runtime_error("queue idle");
        if(!g.lift.moving())g.lift.goal=g.lift.y<5?9.2f:1.2f;
        g.crew[0].gesture=int(Act::Bench);
        g.crew[0].actionTime=.64f-fmodf(float(GetTime()),.64f);
    }
    if(scene==3&&g.grid.recovered) {
        g.grid.crane=0;g.grid.recovered=false;g.grid.feed=2;
    }
    return true;
}
bool Performance::finish_frame() {
    if(!prepared)return false;
    const auto now=GetTime();
    if(!start){
        start=now;
        log<<"first_frame_s="<<std::chrono::duration<double>(Clock::now()-launched).count()<<std::endl;
    }
    if(now-start<15)return false;
    if(!sampling){sampling=previous=now;log<<"sampling"<<std::endl;return false;}
    ms.push_back((now-previous)*1000.);
    previous=now;
    if(now-sampling<60)return false;
    std::ofstream raw(dir/"frames.csv");
    raw<<"frame,ms\n";
    for(size_t i=0;i<ms.size();i++)raw<<i+1<<","<<ms[i]<<"\n";
    raw.close();
    if(!raw)throw std::runtime_error("frame log");
    std::sort(ms.begin(),ms.end());
    auto quantile=[&](double q){return ms[size_t(ceil(q*ms.size()))-1];};
    double fps=ms.size()/(now-sampling);
    log<<"seconds="<<now-sampling<<" frames="<<ms.size()<<" fps="<<fps<<" p50_ms="<<quantile(.5)
       <<" p99_ms="<<quantile(.99)<<" worst_ms="<<ms.back()
       <<" budget="<<(fps>=60&&quantile(.99)<=33.3?"PASS":"FAIL")<<std::endl;
    return true;
}
int performance_client(int port){
    init_storage(true);
    Session net;Voyage g;
    if(!net.join("127.0.0.1",port))return 110;
    bool active=false;
    auto begin=std::chrono::steady_clock::now();
    while(std::chrono::steady_clock::now()-begin<std::chrono::seconds(115)){
        net.poll(g);
        if(net.mode==Session::Offline)return active?0:111;
        if(net.present==15&&g.grid.crane>1)active=true;
        if(net.seat>0) net.step(g,{.ping=g.crew[net.seat].markTime<=0},.016f);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    return 112;
}
}
