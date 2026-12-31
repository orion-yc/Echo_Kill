#include "journal.hpp"
#include <chrono>
#include <iomanip>
#include <algorithm>

namespace ek {
void VoyageJournal::open(const std::filesystem::path& root,int replayWeek){
    namespace fs=std::filesystem;
    std::error_code ec;
    auto folder=root/"Voyages";
    fs::create_directories(folder,ec);
    if(ec)return;
    const auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
    auto filename=replayWeek?"week-"+std::to_string(replayWeek):"run-"+std::to_string(stamp);
    file.open(folder/(filename+".csv"));
    if(!file)return;
    file<<"event,day,seat,mode,present,active_s,day_s,practice_s,buyer,paid,cash,parts,common,refined,"
          "wall,heat,helm,owner,boat_x,boat_z,press_s,crane_s,feed,battery,secured,recovered,task_cash,"
          "task_wall,rescued,ready,vote,queued,ending,stage,trial,held,stock_reserved,core_owner,finish_votes,remaining_s\n";
    file<<std::fixed<<std::setprecision(3);
}
void VoyageJournal::clock(double now){
    const auto dt=std::max(0.,now-previous);
    previous=now;
    if(!counting)return;
    if(phase==1)practiceTime+=dt;
    else if(phase!=2){
        elapsed+=dt;
        dayTime+=dt;
    }
}
void VoyageJournal::row(const char* event,const Voyage& w){
    auto& b=w.book;
    auto& j=w.job;
    auto& p=w.grid;
    auto& receipt=b.receipts[b.day-1];
    const bool task=j.live||j.ended;
    file<<event<<','<<b.day<<','<<seat+1<<','<<(mode==0?"solo":mode==1?"direct":"relay")
        <<','<<w.online<<','<<elapsed<<','<<dayTime<<','<<practiceTime
        <<','<<receipt.buyer<<','<<receipt.paid<<','<<b.cash<<','<<b.parts<<','<<b.common<<','<<b.refined
        <<','<<b.wall<<','<<b.heat<<','<<w.helm+1<<','<<w.owner+1<<','<<w.boat.x<<','<<w.boat.z
        <<','<<p.press<<','<<p.crane<<','<<p.feed<<','<<j.battery<<','<<p.secured<<','<<p.recovered
        <<','<<(task?j.cash:b.cash)<<','<<(task?j.wall:b.wall)<<','<<b.rescued<<','<<w.council.ready
        <<','<<w.council.votes[seat]<<','<<b.bench.queued<<','<<b.route<<','<<b.stage
        <<','<<(task&&!j.campaign)<<','<<w.held<<','<<j.reserved<<','<<j.core+1
        <<','<<j.finishVotes<<','<<(task?j.remaining:0.f)<<std::endl;
}
void VoyageJournal::reset(){
    started=counting=interrupted=extended=reserved=battery=rescue=cable=false;
    day=phase=stage=0;
    finishVotes=0;
    helm=owner=core=-1;
    dayTime=practiceTime=elapsed=0;
}
void VoyageJournal::leave(double now,const Voyage& world,bool lost){
    if(!file.is_open()||!started||interrupted)return;
    clock(now);
    row(lost?"disconnect":"leave",world);
    counting=false;interrupted=lost;
    if(!lost)reset();
}
void VoyageJournal::sample(double now,const Voyage& w,const Session& net,bool playing,bool menu){
    if(!file.is_open())return;
    clock(now);
    const bool solo=net.mode==Session::Offline;
    if(!playing||net.seat<0||(interrupted&&solo)) {counting=false;return;}
    auto& b=w.book;
    auto& j=w.job;
    int nextPhase=j.live?(j.campaign?3:1):j.ended?(j.campaign?4:2):0;
    int link=solo?0:net.code.starts_with("R")?2:1;
    bool arrival=!started||interrupted||role!=int(net.mode)||seat!=net.seat;
    counting=!(solo&&menu)&&!w.council.paused(net.present)&&b.stage!=3;
    role=int(net.mode);seat=net.seat;mode=link;
    if(arrival||b.day!=day||(closed&&!b.settled)){
        if(b.day!=day||(closed&&!b.settled))dayTime=0;
        const char* event=interrupted?"rejoin":arrival?(b.settled?"resume":solo?"start":"join"):
            b.day<=day?"retry":"dawn";
        row(event,w);
        closed=b.settled;
        started=true;interrupted=false;day=b.day;
    }else if(present!=w.online)row("crew",w);
    present=w.online;
    if(nextPhase!=phase){
        if(nextPhase==1)practiceTime=0;
        const char* names[]={"return","trial","trial_end","rush","rush_end"};
        row(names[nextPhase],w);
    }
    if(j.live||j.ended){
        if(w.grid.feed!=feed||battery!=j.battery||cable!=w.grid.secured)row("power",w);
        if(j.extended&&!extended)row("delay",w);
        if(j.reserved&&!reserved)row("reserve",w);
        if(j.core!=core)row("core",w);
        if(j.finishVotes!=finishVotes)row("finish_vote",w);
    }
    finishVotes=j.finishVotes;
    if(w.helm!=helm||w.owner!=owner)row("cargo",w);
    helm=w.helm;owner=w.owner;core=j.core;extended=j.extended;reserved=j.reserved;
    if(w.book.rescued&&!rescue)row("rescue",w);
    if(!closed&&b.settled)row("close",w);
    if(stage!=b.stage&&b.stage==3)row("ending",w);
    stage=b.stage;closed=b.settled;phase=nextPhase;feed=w.grid.feed;
    battery=j.battery;cable=w.grid.secured;rescue=b.rescued;
}
}
