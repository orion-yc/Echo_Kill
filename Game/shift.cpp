#include "economy.hpp"
#include "voyage.hpp"
#include <algorithm>

namespace ek {
bool Ledger::assign(int worker,Work work) {
    if(failure || worker<0 || worker>=4 || worked || (completed&(1<<worker)) ||
       work<Work::Salvage || work>=Work::Count) return false;
    if(work==Work::Refine && !canRefine) return false;
    if(work==Work::Upgrade && (improved || std::find(jobs.begin(),jobs.end(),work)!=jobs.end())) return false;
    jobs[worker]=work;
    return true;
}

bool Ledger::reserve(Work work,unsigned eligible) {
    if(failure || worked || (work!=Work::Press && work!=Work::Salvage)) return false;
    if(work==Work::Press && (running || parts<2)) return false;
    int which=-1;
    for(int i=0;i<4;i++) if((eligible&(1u<<i)) && !(completed&(1<<i))) {
        if(which<0) which=i;
        if(jobs[i]==work) { which=i; break; }
    }
    if(which<0) return false;
    jobs[which]=work;
    completed|=1<<which;
    if(work==Work::Press) { parts-=2; running=true; }
    else parts+=3+salvageBonus;
    return true;
}

Forecast Ledger::forecast() const {
    Forecast f{Issue::None,0,cash,parts,common,refined,wall,heat};
    if(worked||failure) return f;
    if(running||bench.queued) { f.issue=Issue::Busy; return f; }
    int counts[int(Work::Count)]{};
    for(int i=0;i<4;++i) if(!(completed&(1<<i))) counts[int(jobs[i])]++;
    auto n=[&](Work work){ return counts[int(work)]; };
    auto error=[&](Issue kind,int amount=0) { f.issue=kind; f.shortage=amount; return f; };
    if(n(Work::Upgrade)>1) return error(Issue::OneUpgrade);
    f.upgrade=n(Work::Upgrade)>0;
    if(f.upgrade) {
        if(improved) return error(Issue::Locked);
        if(cash<12) return error(Issue::Cash,12-cash);
        f.cash-=12;
    }
    f.parts+=n(Work::Salvage)*(3+salvageBonus);
    f.runs=n(Work::Press);
    f.parts-=2*(f.runs+n(Work::Repair));
    if(f.parts<0 && bench.fitted(2,1)) {f.parts+=6; f.borrowed=true;}
    if(f.parts<0) return error(Issue::Parts,-f.parts);
    if(f.parts>=2 && bench.fitted(0,3)) {
        f.parts-=2; ++f.runs; f.automated=true;
    }
    f.common+=f.runs*(2+int(improved)+int(bench.fitted(0,1)));
    if(extension==1&&f.runs>0) ++f.common;
    if(n(Work::Refine) && !canRefine) return error(Issue::Locked);
    f.common-=2*n(Work::Refine);
    if(f.common<0) return error(Issue::Common,-f.common);
    f.refined+=2*n(Work::Refine);
    f.wall=std::min(9,wall+n(Work::Repair)+int(bench.fitted(2,2))+
                    int(extension==2&&n(Work::Repair)>0));
    f.heat=std::max(0,heat-n(Work::Shop)-(bench.fitted(0,2)?f.runs:0));
    f.cash+=3*n(Work::Shop);
    return f;
}

bool Ledger::work() {
    if(failure||worked||(day==14&&!expanded())) return false;
    auto f=forecast();
    if(f.issue!=Issue::None) return false;
    cash=f.cash; parts=f.parts; common=f.common; refined=f.refined;
    wall=f.wall; heat=f.heat; pressCount+=f.runs;
    pendingUpgrade=f.upgrade;
    if(f.borrowed) bench.debt+=4;
    completed=15; worked=true;
    return true;
}

bool Ledger::dawn() {
    if(!worked || day>=21) return false;
    if(!settled) settle();
    if(failure) return false;
    if((day==7||day==14)&&cash>=bench.debt){
        auto checkpoint=std::make_shared<Ledger>(*this);
        checkpoint->weekStart.reset();
        weekStart=std::move(checkpoint);
    }
    ++day;
    cash-=bench.debt;
    bench.debt=0;
    if(cash<0) failure=1;
    canRefine=pressCount>=2 && port!=2;
    improved|=pendingUpgrade;
    pendingUpgrade=false;
    for(auto& duty:jobs) if(duty==Work::Upgrade) duty=Work::Shop;
    waveBonus=nextWave; salvageBonus=nextCatch;
    nextWave=nextCatch=completed=assignedBuyer=0;
    if(port==1) assignedBuyer=1;
    ordered=-1;
    worked=settled=inspected=false;
    pump=verified=negotiated=false;
    rescued=false;
    bench.sampleClaimed=false;
    return true;
}

bool Voyage::tomorrow() {
    if(job.live || job.ended || !book.dawn()) return false;
    shiftSeconds=0;
    council={};
    grid.paid=false;
    grid.press=0;
    grid.feed=0;
    grid.scrap=book.parts;
    grid.goods=book.common;
    if(owner==-2) {
        owner=-1; delivered=0;
        parcel={1.6f,1.2f,-43};
    }
    if(!book.failure&&book.day==8&&!book.mother) second_week();
    return true;
}

bool growth_check(std::string& report) {
    report="upgrade threshold and delayed yield";
    Ledger g;
    g.jobs={Work::Salvage,Work::Press,Work::Upgrade,Work::Shop};
    g.cash=11;
    if(g.work()||g.cash!=11||g.forecast().shortage!=1) return false;
    g.cash=12;
    if(!g.work()||g.common!=2||g.cash!=3||g.improved||g.parts!=3||g.canRefine) return false;
    if(!g.ship(2)||!g.dawn()||!g.improved||g.jobs[2]!=Work::Shop||g.jobs[0]!=Work::Salvage) return false;
    if(g.assign(3,Work::Upgrade)||g.assign(3,Work::Refine)) return false;
    report="two runs then refine on following morning";
    if(!g.work()||g.common!=3||g.parts!=7||g.canRefine||g.pressCount!=2) return false;
    if(!g.dawn()||!g.assign(3,Work::Refine)||!g.work()||g.common!=4||g.refined!=2) return false;
    Ledger pair;
    pair.jobs={Work::Press,Work::Salvage,Work::Press,Work::Shop};
    if(!pair.work()||pair.pressCount!=2||pair.canRefine||!pair.dawn()||!pair.canRefine) return false;
    report="11/12 coin boundary; next-day +1 and refining across single/double shifts";
    return true;
}

bool work_check(std::string& report) {
    report="preview ordering";
    Ledger a,b;
    const Work shift[]={Work::Repair,Work::Shop,Work::Press,Work::Salvage};
    for(int i=0;i<4;i++) {
        if(!a.assign(i,shift[i])||!b.assign(3-i,shift[3-i])) return false;
    }
    auto f=a.forecast();
    if(f.issue!=Issue::None || f.parts!=1 || f.common!=2 || f.cash!=11 || f.wall!=6 ||
        a.parts!=2 || !a.work() || !b.work() || a.work() || a.assign(1,Work::Press) ||
        a.parts!=b.parts || a.cash!=b.cash || b.common!=f.common || b.wall!=f.wall) return false;
    report="physical work reserved once";
    Voyage g;
    auto& p=g.crew[0];
    p.pos={-2,1.2f,3.5f};
    g.tick(0,{.use=true},.016f);
    if(g.book.work()||!g.book.running||g.book.parts||g.book.assign(1,Work::Shop)) return false;
    g.advance(49); g.advance(49);
    if(g.book.pressCount!=1||g.book.common!=2||g.book.running) return false;
    p.pos={0,1.2f,5}; p.carrying=true; g.owner=0;
    g.tick(0,{.use=true},.016f);
    if(g.book.completed!=3||g.book.parts!=3||!g.book.work()||g.book.parts!=1||
       g.book.common!=2||g.book.pressCount!=1) return false;
    Ledger c;
    c.canRefine=true;
    c.cash=13;
    if(!c.assign(2,Work::Refine)||!c.assign(3,Work::Upgrade)||c.assign(0,Work::Upgrade)||
       !c.work()||c.refined!=2||!c.pendingUpgrade||c.cash!=1) return false;
    report="production cannot spend the buyer's reward in advance";
    Ledger shortage;
    shortage.common=2;
    shortage.jobs={Work::Repair,Work::Press,Work::Shop,Work::Shop};
    auto preview=shortage.forecast();
    if(shortage.ship(2)||preview.issue!=Issue::Parts||preview.shortage!=2||shortage.work()||
       shortage.cash!=8||shortage.common!=2||shortage.parts!=2||shortage.worked) return false;
    if(!shortage.assign(0,Work::Salvage)||!shortage.work()||shortage.parts!=3||
       !shortage.ship(2)||shortage.parts!=5||shortage.common!=2) return false;
    report="repair cap, shop money and no short delivery";
    Ledger shop;
    shop.heat=1; shop.wall=9; shop.common=1; shop.parts=4;
    shop.jobs={Work::Repair,Work::Repair,Work::Shop,Work::Shop};
    if(!shop.work()||shop.ship(0)||shop.cash!=14||shop.wall!=9||shop.parts!=0||
       shop.heat!=0||shop.common!=1||shop.ordered!=-1) return false;
    report="six jobs; two parts short, rescheduled; reward after work; short sale kept stock + shop cash";
    return true;
}
}
