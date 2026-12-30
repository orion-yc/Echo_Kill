#include "economy.hpp"
#include "voyage.hpp"
#include <algorithm>

namespace ek {
bool Ledger::assign(int worker,Work work) {
    if(worker<0 || worker>=4 || worked || (completed&(1<<worker)) ||
       work<Work::Salvage || work>=Work::Count) return false;
    if(work==Work::Refine && !canRefine) return false;
    if(work==Work::Upgrade && (improved || std::find(jobs.begin(),jobs.end(),work)!=jobs.end())) return false;
    jobs[worker]=work;
    return true;
}

bool Ledger::reserve(Work work) {
    if(worked || (work!=Work::Press && work!=Work::Salvage)) return false;
    if(work==Work::Press && (running || parts<2)) return false;
    int which=-1;
    for(int i=0;i<4;i++) if(!(completed&(1<<i))) {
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
    if(worked) return f;
    if(running) { f.issue=Issue::Busy; return f; }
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
    if(f.parts<0) return error(Issue::Parts,-f.parts);
    f.common+=f.runs*(improved?3:2);
    if(n(Work::Refine) && !canRefine) return error(Issue::Locked);
    f.common-=2*n(Work::Refine);
    if(f.common<0) return error(Issue::Common,-f.common);
    f.refined+=2*n(Work::Refine);
    f.wall=std::min(9,wall+n(Work::Repair));
    f.heat=std::max(0,heat-n(Work::Shop));
    f.cash+=3*n(Work::Shop);
    return f;
}

bool Ledger::work() {
    if(worked) return false;
    auto f=forecast();
    if(f.issue!=Issue::None) return false;
    cash=f.cash; parts=f.parts; common=f.common; refined=f.refined;
    wall=f.wall; heat=f.heat; pressCount+=f.runs;
    pendingUpgrade=f.upgrade;
    completed=15; worked=true;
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
    report="six jobs, reversed assignment, locked manual shifts, no second payout";
    return true;
}
}
