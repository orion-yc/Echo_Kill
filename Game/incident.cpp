#include "voyage.hpp"
#include "archive.hpp"
#include "portable.hpp"
#include <algorithm>

namespace ek {
void Voyage::second_week(){
    job={}; grid={};
    job.live=job.campaign=true;
    job.cash=book.cash;job.wall=book.wall;
    job.phase=online==1?1:0;
    landed=0;tow=false;rigAwarded=false;
    // The patrol supplies the materials for this rush job.
    book.beacon=false;
}
bool Voyage::release_stock(){
    if(!job.live||job.extended||job.reserved||grid.goods>=2) return false;
    if(book.locker>=2) book.locker-=2;
    else if(book.common>=2) book.common-=2;
    else return false;
    job.reserved=true;
    return true;
}
void Voyage::decision(int option){
    if(!job.campaign||!job.live||!job.phase||option<1||option>3) return;
    if(job.phase==1) {
        if(option==1){job.extended=true;job.cash-=4;job.remaining+=18;}
        if(option==2 && !release_stock()) return;
        job.phase=2;return;
    }
    if(job.phase==2) {job.plan=option;job.phase=3;return;}
    bool full=job.plan==1;
    job.phase=0;
    if(job.plan==2) job.core=-2;
    if(option==3) {job.battery=true;job.wall-=2;}
    const bool both=job.remaining>=Power::pressTime+Power::craneTime||job.battery||job.reserved;
    if(full&&(option==2||both)) {grid.secured=grid.recovered=true;grid.crane=Power::craneTime;}
    if(!job.reserved&&(!full||option!=2||both)) {
        grid.goods=2;grid.press=Power::pressTime;grid.scrap=0;
    }
    advance(job.remaining);
}
void Voyage::file_result(){
    if(!job.campaign||!job.ended) return;
    book.cash=job.cash;book.wall=std::clamp(job.wall,0,9);
    if(!book.wall)book.failure=2;
    book.mother=grid.recovered?3:job.core==-2?2:1;
    book.lightsLost=job.battery;
    if(book.mother==3) ++book.bench.blueprints;
    job={};grid={};
    grid.scrap=book.parts;grid.goods=book.common;
}
bool incident_check(std::string& report) {
    report="prior week";
    Ledger b;
    for(int buyer:{2,0,2,0,0,2,0}) {
        if(!b.work()||!b.ship(buyer)||!b.settle()) return false;
        if(b.day<7&&!b.dawn()) return false;
    }
    auto dir=init_storage(true)/"Incident";
    fs::create_directories(dir);
    if(!store_book(dir,b)) return false;
    for(int choice=0;choice<4;choice++) {
        Voyage w;
        if(!restore_book(dir,w.book)||!w.tomorrow()||w.job.phase!=1) return false;
        w.decision(2);
        if(w.job.phase!=1) return false;
        w.decision(choice==2?1:3);
        w.decision(choice==1?2:1);
        w.decision(choice==3?3:1);
        report="solo route "+std::to_string(choice);
        if(!w.job.ended||!w.job.order) return false;
        w.file_result();w.file_result();
        int expect[]={1,2,3,3};
        if(w.book.mother!=expect[choice]||w.book.day!=8||w.book.cash!=b.cash+(choice==2?5:9)||
           w.book.wall!=b.wall+(choice==3?0:2)||w.book.lightsLost!=(choice==3)) return false;
    }
    report="four positions";
    Voyage w;
    w.online=15;w.book=b;w.book.locker=2;
    if(!w.tomorrow()||!w.job.live||w.job.phase) return false;
    w.tick(0,{.barter=true},.01f);
    w.tick(0,{.special=true},.01f);
    if(!w.job.reserved||w.job.extended||w.book.locker) return false;
    w.crew[1].pos={-2,1.2f,3.5f};
    w.tick(1,{.use=true},.01f);w.advance(10);
    w.crew[2].pos={-1,1.2f,-42.7f}; w.crew[2].zone=Zone::Wreck;
    w.tick(2,{.use=true},.01f);
    w.crew[3].pos={2,1.2f,3.5f};
    w.tick(3,{.special=true},.01f);
    w.advance(80);
    if(!w.job.ended||!w.grid.recovered||!w.job.battery||!w.job.order) return false;
    w.file_result();
    if(w.book.mother!=3||w.book.wall!=b.wall||w.book.cash!=b.cash+9) return false;
    report="D7 save -> D8; four solo branches, four stations, 90 seconds, no double claim";
    return true;
}
}
