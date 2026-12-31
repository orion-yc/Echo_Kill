#include "passage.hpp"
#include <cmath>

namespace ek {
Passage::Passage(int w,int n,int id,int tcp):week(w),count(n),index(id),port(tcp){
    if(w<1||w>3||(n!=1&&n!=4)||id<0||id>=n||tcp<32000||tcp>48000)
        throw std::invalid_argument("passage");
    data=init_storage(true)/("Passage-"+std::to_string(n)+"-"+std::to_string(tcp))/std::to_string(id);
    fs::create_directories(data);
    log.open(data/("week-"+std::to_string(w)+".log"));
    logged=(week-1)*7;
}
int Passage::input(const Voyage& g,const Session& net,bool menu,bool entering,bool ledger,bool market,bool routes){
    const double now=GetTime();
    if(!start) start=now;
    const bool host=!index,solo=count==1;
    const int seat=net.seat;
    auto& b=g.book;
    const int d=b.day;
    auto key=[&](int code,bool continuous=false) {
        if(prior&&(!continuous||code!=prior)){
            PlayAutomationEvent({0,1,{prior}});
            if(prior==code){prior=0;return 0;}
            prior=0;
        }
        if(!continuous&&now-lastPress<.14) return 0;
        if(code&&prior!=code) {
            PlayAutomationEvent({0,2,{code}});
            prior=code;
            if(!continuous) lastPress=now;
        }
        return 0;
    };
    auto fail=[&](const char* what){
        auto pos=g.crew[seat<0?0:seat].pos;
        log<<"FAIL "<<what<<" seat="<<seat<<" day="<<d<<" mask="<<net.present
           <<" position="<<pos.x<<","<<pos.z
           <<" vote="<<g.council.ready<<" menu="<<menu<<" ledger="<<ledger
           <<" press="<<g.grid.press<<" crane="<<g.grid.crane<<" status="<<net.notice<<std::endl;
        return -1;
    };
    if(now-start>(week==2&&!solo?285:90)) return fail("timeout");
    if(!entered&&menu&&net.mode==Session::Offline) {
        if(!host) return key(entering?KEY_ENTER:KEY_J);
        if(week>1&&b.day==1) return key(KEY_C);
        return key(solo?KEY_ENTER:KEY_H);
    }
    if(!entered&&host&&!solo&&net.mode==Session::Offline)
        return key(KEY_ESCAPE);
    if(seat<0) return key(0);
    if(!entered&&host&&!solo&&net.mode==Session::Host) {
        log<<"listening "<<port<<std::endl;
        entered=1;
    }
    if(!solo&&net.present!=15){
        if(doneAt) return 1;
        if(entered==2) return fail("disconnected");
        return key(0);
    }
    if(entered!=2){
        entered=2;
        log<<"ready seat="<<seat<<" day="<<d<<" cash="<<b.cash<<" wall="<<b.wall<<std::endl;
    }
    if(menu) return key(KEY_ENTER);
    if(b.failure) return fail("company lost");
    if(d<logged||d>logged+1) return fail("day discontinuity");
    if(d==logged&&d<week*7) {
        if(!b.settled) return fail("unsettled checkpoint");
        if(!host||now-settledAt<.62) return key(0);
        return key(ledger?KEY_N:KEY_B);
    }
    if(b.settled&&d>logged) {
        auto& r=b.receipts[d-1];
        if(r.day!=d||r.cash!=b.cash||r.wall!=b.wall||r.common!=b.common||r.parts!=b.parts) return fail("receipt");
        log<<"D"<<d<<",buyer="<<r.buyer<<",paid="<<r.paid<<",cash="<<r.cash<<",parts="<<r.parts
           <<",stock="<<r.common<<",refined="<<r.refined<<",wall="<<r.wall<<",heat="<<r.heat<<std::endl;
        logged=d;settledAt=now;
        return key(0);
    }
    if((d==week*7&&week<3&&b.settled)||b.stage==3) {
        if(!doneAt) {
            doneAt=now;
            log<<"finish route="<<b.route<<" stage="<<b.stage<<" mask="<<net.present<<" time="<<now-start<<std::endl;
            if(week==3&&b.route!=2) return fail("wrong ending");
        }
        if(now-doneAt>(host?1.2:2.6)) return 1;
        return key(0);
    }
    const auto& p=g.crew[seat].pos;
    if(g.job.live||g.job.ended){
        if(g.job.ended){
            if(!g.job.order||!g.grid.recovered||(!solo&&(!atSea||!pressSeen||!craneSeen))) return fail("lost rush job");
            if(!doneAt){
                doneAt=now;
                log<<"D8 delay="<<g.job.extended<<" press="<<g.grid.press<<" crane="<<g.grid.crane
                   <<" sea="<<atSea<<" recovered="<<g.grid.recovered<<std::endl;
            }
            return key(host&&now-doneAt>.9?KEY_R:0);
        }
        if(solo) return key(KEY_ONE);
        if(g.job.extended&&g.job.remaining<=nextReport) {
            log<<"rush t="<<g.job.remaining<<" pilot="<<g.helm<<" secured="<<g.grid.secured
               <<" feed="<<g.grid.feed<<" press="<<g.grid.press<<" crane="<<g.grid.crane<<std::endl;
            nextReport-=15;
        }
        pressSeen|=g.grid.feed==1;
        craneSeen|=g.grid.feed==2;
        atSea|=g.crew[2].zone==Zone::Wreck;
        if(seat==0) return key(!g.job.extended?KEY_F:0);
        if(seat==1){
            if(g.grid.paid) return key(0);
            if(g.target(seat)==Act::Press) return key(KEY_E);
            if(p.z>3.8f) return key(KEY_W,true);
            return key(KEY_A,true);
        }
        if(seat==2){
            if(g.grid.secured) return key(0);
            auto act=g.target(seat);
            if((act==Act::Board&&g.crew[seat].zone==Zone::Yard)||act==Act::Land||act==Act::Cable) return key(KEY_E);
            if(g.crew[seat].zone==Zone::Wreck&&p.x>-.95f) return key(KEY_A,true);
            if(g.crew[seat].zone==Zone::Yard&&p.x>.32f) return key(KEY_A,true);
            return key(KEY_W,true);
        }
        if(g.grid.feed==2||g.grid.recovered) return key(0);
        if(g.target(seat)==Act::Crane) return key(g.grid.press>=Power::pressTime?KEY_E:0);
        if(p.z>.5f&&p.x>.25f) return key(KEY_A,true);
        if(p.z>-2.35f) return key(KEY_W,true);
        return key(KEY_D,true);
    }
    doneAt=0;
    if(b.route){
        if(!host) return key(0);
        if(g.at_goal(seat)) return key(KEY_E);
        if(!b.stage){
            if(p.z>-1.92f) return key(KEY_W,true);
            return key(KEY_D,true);
        }
        if(b.stage==1){
            if(p.x>.22f) return key(KEY_A,true);
            return key(KEY_S,true);
        }
        return key(KEY_W,true);
    }
    if(host&&d==8&&!b.expanded()){
        if(!market) return key(KEY_Y);
        return key(!b.extension?KEY_FOUR:KEY_FIVE);
    }
    if(market) return key(KEY_Y);
    if(host&&(d==15||d==16)&&b.assisted!=d){
        if(!routes) return key(KEY_K);
        return key(KEY_TWO);
    }
    if(routes) return key(KEY_K);
    if(!ledger) return key(KEY_B);
    const int orders[]={2,0,2,0,0,2,0};
    const int desired=b.final_vote()?1:orders[(d-1)%7];
    if(b.final_vote()&&!(b.routes()&2))return fail("shipyard locked");
    if(d==21&&!b.worked&&(seat==2||solo)&&b.jobs[2]!=Work::Refine) return key(KEY_F3);
    if(g.council.votes[seat]!=desired) return key(KEY_ONE+desired);
    if(!solo&&!(g.council.ready&(1u<<seat))) return key(KEY_SPACE);
    if(host&&g.council.approved(net.present)&&b.assignedBuyer==desired) return key(KEY_ENTER);
    return key(0);
}
}
