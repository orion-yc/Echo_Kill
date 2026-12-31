#include "voyage.hpp"
#include <algorithm>
#include <cmath>

namespace ek {
bool Voyage::can_begin() const {
    auto p=crew[0].pos;
    return book.day==1&&!book.worked&&!job.live&&!job.ended&&!grid.paid&&!grid.secured&&!grid.feed&&
        !delivered && owner==-1 && std::hypot(p.x,p.z-6)<2.1f;
}
bool Voyage::can_finish() const {
    return job.live&&!job.phase&&!held&&(job.reserved||grid.goods>=2)&&
           (grid.recovered||job.core==-2);
}

Secondary Voyage::alternative(int seat) const {
    if(!job.live) return Secondary::None;
    const auto& p=crew[seat];
    if (p.zone==Zone::Yard && std::hypot(p.pos.x,p.pos.z-6)<2.1f) {
        if(job.core==seat) return Secondary::Store;
        if(!job.extended&&!job.reserved&&!(grid.goods>=2&&(grid.recovered||job.core==-2)))
            return Secondary::Delay;
    }
    if (p.zone==Zone::Yard && std::hypot(p.pos.x-3,p.pos.z-3.5f)<1.8f &&
        !job.battery && job.core==-1 && !grid.recovered) return Secondary::Battery;
    if (target(seat)==Act::Cable) return Secondary::Strip;
    return Secondary::None;
}

void Voyage::extra(int seat) {
    switch(alternative(seat)) {
    case Secondary::Delay: job.extended=true; job.cash-=4; job.remaining+=18; break;
    case Secondary::Battery:
        job.battery=true;
        job.wall-=2;
        // The crane now owns a separate supply. Release its mains contactor;
        // a paused production line still needs a deliberate restart.
        if(grid.feed==2)grid.feed=0;
        break;
    case Secondary::Strip:
        job.core=seat;
        if(grid.feed==2) grid.feed=0;
        break;
    case Secondary::Store: job.core=-2; break;
    default: break;
    }
}

void Voyage::advance(float dt) {
    if(book.failure || job.ended || job.phase>0 || dt<=0) return;
    shiftSeconds=std::min(3600.f,shiftSeconds+dt);
    move_lift(dt);
    grid.advance((job.live?std::min(dt,job.remaining):dt)*(book.beacon?.75f:1.f),job.battery);
    if(!job.live) {
        if(grid.recovered&&!rigAwarded) {
            rigAwarded=true;
            ++book.bench.salvage;
        }
        if(book.running && grid.press>=Power::pressTime) {
            book.running=false;
            book.common+=2+int(book.improved)+int(book.bench.fitted(0,1));
            if(book.bench.fitted(0,2)) book.heat=std::max(0,book.heat-1);
            ++book.pressCount;
        }
        run_queue();
        grid.scrap=book.parts;
        grid.goods=book.common;
        return;
    }
    job.remaining=std::max(0.f,job.remaining-dt);
    if(job.remaining>0&&!(can_finish()&&online&&(job.finishVotes&online)==online))return;
    job.live=false; job.ended=true; job.order=grid.goods>=2||job.reserved;
    if(job.order) {
        if(!job.reserved) grid.goods-=2;
        job.cash+=9;
        job.wall=std::min(9,job.wall+2);
    }
    else { if(!job.extended) job.cash-=4; job.wall--; }
    grid.feed=0;
}
void Power::switch_to(int machine) {
    if(machine==feed) { feed=0; return; }
    if(machine==1) {
        if(press>=pressTime) return;
        if(!paid) {
            if(scrap<2) return;
            scrap-=2;
            paid=true;
        }
    } else if(machine!=2 || recovered) return;
    feed=machine;
}
void Power::advance(float dt,bool battery) {
    if(dt<=0) return;
    if(press_running()) {
        press=std::min(pressTime,press+dt);
        if(press>=pressTime) { goods+=2; feed=0; }
    }
    if(crane_running(battery)) {
        crane=std::min(craneTime,crane+dt);
        if(crane>=craneTime) { recovered=true; if(feed==2) feed=0; }
    }
}

bool power_check(std::string& result) {
    Voyage g;
    auto& grid=g.grid;
    g.crew[0].pos={-2,1.2f,3.5f};
    g.crew[1].pos={2.48f,1.2f,-2.6f};
    auto use=[&](int i){g.tick(i,{.use=true},.02f);};
    result="premature crane";
    use(1); grid.advance(4);
    if(grid.crane!=0||grid.scrap!=2) return false;
    g.crew[2].pos={-1,1.2f,-42.7f}; g.crew[2].zone=Zone::Wreck;
    use(2);
    result="shared current";
    for(int i=0;i<32;i++) {
        use(0); grid.advance(.5f);
        if(grid.press!=(i+1)*.5f||grid.crane!=i*.5f||grid.scrap) return false;
        use(1); grid.advance(.5f);
        if(grid.press!=grid.crane || grid.scrap) return false;
    }
    use(1); grid.advance(120);
    if(grid.press!=16||grid.crane!=16||grid.feed!=0) return false;
    result="duplicate reward";
    use(0); grid.advance(32);
    use(1); grid.advance(36);
    for(int i=0;i<5;++i) {
        use(0); grid.advance(100); use(1); grid.advance(100);
    }
    if(!grid.recovered||grid.goods!=2||grid.scrap!=0||grid.feed) return false;
    Power empty;
    empty.scrap=1; empty.switch_to(1); empty.advance(60);
    if(empty.paid||empty.scrap!=1||empty.goods) return false;
    result="emergency hoist, release mains and resume press";
    Voyage backup;
    backup.tick(0,{.start=true},.016f);
    backup.crew[1].pos={-2,1.2f,3.5f};
    backup.crew[2].zone=Zone::Wreck;
    backup.crew[2].pos={-1,1.2f,-42.7f};
    backup.crew[3].pos={2.6f,1.2f,-2.6f};
    auto interact=[&](int seat){backup.tick(seat,{.use=true},.016f);};
    auto& circuit=backup.grid;
    interact(1);interact(2);backup.advance(4);
    if(!circuit.crane_paused(false)||!backup.outage()||circuit.press!=4)return false;
    interact(3);backup.advance(6);
    if(!circuit.press_paused()||circuit.crane!=6)return false;
    backup.crew[0].pos={2,1.2f,3.5f};
    for(int n=0;n<2;n++)backup.tick(0,{.special=true},.016f);
    if(!backup.job.battery||backup.job.wall!=3||circuit.feed||!circuit.crane_running(true)||
       !backup.outage()||backup.target(3)==Act::Crane)return false;
    backup.advance(2);interact(1);interact(3);backup.advance(12);
    if(!circuit.press_running()||!circuit.crane_running(true)||backup.outage()||
       circuit.crane!=20||circuit.press!=16||circuit.scrap)return false;
    backup.advance(32);
    if(circuit.crane_running(true)||circuit.press_running()||!circuit.recovered||
       circuit.goods!=2||circuit.feed||backup.outage())return false;
    result="64 switches, 120s idle, battery takeover at 6s, press resumed, both complete once";
    return true;
}
bool contract_check(std::string& result) {
    Voyage ready;
    ready.online=ready.council.ready=3;
    ready.tick(0,{.start=true},.016f);
    ready.crew[1].pos={-2,1.2f,3.5f};
    ready.tick(1,{.use=true},.016f);
    if(!ready.job.live||ready.council.ready||ready.grid.feed!=1){
        result="trial locked by previous ready votes";return false;
    }
    result="early filing, core must reach the desk, retained seats and daily stock";
    ready.job.campaign=true;
    ready.book.locker=2;
    ready.crew[1].zone=Zone::Wreck;
    ready.crew[1].pos={-1,1.2f,-42.7f};
    ready.tick(1,{.special=true},.016f);
    ready.advance(48);
    if(ready.job.core!=1||ready.can_finish()||ready.release_stock()||ready.book.locker!=2)return false;
    ready.crew[1].zone=Zone::Yard;
    ready.crew[1].pos={0,1.2f,5};
    ready.tick(1,{.special=true},.016f);
    if(!ready.can_finish()||ready.job.core!=-2)return false;
    ready.online=1;ready.held=2;
    ready.tick(0,{.finish=1},.016f);ready.advance(1);
    if(ready.job.finishVotes||!ready.job.live)return false;
    ready.online=3;ready.held=0;
    ready.tick(0,{.finish=1},.016f);
    auto timed=ready;
    timed.advance(43);
    ready.tick(1,{.finish=1},.016f);ready.advance(.02f);
    if(!ready.job.ended||ready.job.remaining<40||timed.job.remaining!=0||
       ready.job.cash!=timed.job.cash||ready.job.wall!=timed.job.wall)return false;
    ready.file_result();ready.file_result();
    if(ready.book.mother!=2||ready.book.cash!=17||ready.book.locker!=2||ready.job.finishVotes)return false;
    for(int path=0;path<5;path++) {
        result="route "+std::to_string(path);
        Voyage w;
        auto& j=w.job;
        w.tick(0,{.start=true},.016f);
        if(!j.live || j.remaining!=90) return false;
        // Known station placements isolate the order, crane and timer rules.
        auto station=[&](int seat,Vector3 pos,bool extra=false) {
            auto& p=w.crew[seat];
            p.pos=pos;
            p.zone=pos.z<-20?Zone::Wreck:Zone::Yard;
            w.tick(seat,{.use=!extra,.special=extra},.016f);
        };
        if(path==3) {
            station(0,{0,1.2f,5},true); station(0,{0,1.2f,5},true);
            if(j.remaining!=108 || j.cash!=4) return false;
        }
        if(path!=1) station(0,{-2,1.2f,3.5f});
        if(path==4) station(2,{2,1.2f,3.5f},true);
        if(path>0) station(1,{-1,1.2f,-42.7f},path==2);
        if(path==2) {
            if(w.grid.secured||j.core!=1||w.target(1)==Act::Cable) return false;
            station(1,{0,1.2f,5},true);
        }
        if(path==1) station(0,{2.6f,1.2f,-2.6f});
        w.advance(49);
        if(path==3) station(0,{2.6f,1.2f,-2.6f});
        w.advance(j.remaining-.1f);
        if(!j.live||j.ended) return false;
        w.advance(.25f);
        w.advance(120);
        const int cash[]={17,4,17,13,17}, walls[]={7,4,7,7,5};
        if(!j.ended||j.live||j.order!=(path!=1)||j.cash!=cash[path]||j.wall!=walls[path]||
           w.grid.recovered!=(path==1||path>=3)||(j.core==-2)!=(path==2)||w.grid.goods!=0) return false;
    }
    result="order 17/7, crane 4/4, core 17/7, extended 13/7, battery 17/5 (cash/wall)";
    return true;
}
}
