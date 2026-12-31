#include "passage.hpp"
#include "settings.hpp"
#include <cmath>

namespace ek {
Passage::Passage(int w,int n,int id,int tcp,int ending):week(w),count(n),index(id),port(tcp),plan(ending){
    if(w<1||w>3||n<1||n>4||id<0||id>=n||tcp<32000||tcp>48000||plan<1||plan>4)
        throw std::invalid_argument("passage");
    data=init_storage(true)/("Passage-"+std::to_string(n)+"-"+std::to_string(tcp))/std::to_string(id);
    fs::create_directories(data);
    log.open(data/("week-"+std::to_string(w)+".log"));
    if(count==2) {
        pilot=1;
        std::ofstream(data/"relay.txt")<<"127.0.0.1\n";
    }
    logged=(week-1)*7;
}
int Passage::input(const Voyage& g,const Session& net,bool menu,bool entering,bool ledger,bool chart,bool market,bool routes,
                   const std::string& address){
    const double now=GetTime();
    if(!start) start=now;
    const bool host=!index,solo=count==1;
    const bool relay=count==2;
    const unsigned all=(1u<<count)-1;
    const int seat=net.seat;
    auto& b=g.book;
    const int d=b.day,route=plan==4?3:plan;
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
           <<" position="<<pos.x<<","<<pos.y<<","<<pos.z<<" route="<<b.route<<" stage="<<b.stage
           <<" vote="<<g.council.ready<<" menu="<<menu<<" ledger="<<ledger
           <<" press="<<g.grid.press<<" crane="<<g.grid.crane<<" status="<<net.notice<<std::endl;
        return -1;
    };
    if(now-start>(week==2&&!solo?285:90)) return fail("timeout");
    const bool remap=count==3&&!host;
    if(remap&&!entered) {
        // Navigate the real options page. The third and second clients use
        // different bindings even if the host allocated their seats in reverse.
        const int keys[]={KEY_F9,KEY_TAB,KEY_UP,KEY_UP,KEY_ENTER,KEY_SPACE,KEY_F10};
        if(week==1&&setupKey<int(std::size(keys))){
            if(index==2&&setupKey==3)++setupKey;
            int wanted=keys[setupKey];
            key(wanted);
            if(prior==wanted)++setupKey;
            return 0;
        }
        if(prefs.keys[index==1?Book:Chart]!=KEY_SPACE||prefs.keys[Drop]!=(index==1?KEY_B:KEY_M))
            return fail("binding not saved or restored");
    }
    if(!entered&&menu&&net.mode==Session::Offline) {
        if(!host) {
            if(!entering)return key(KEY_J);
            if(!relay)return key(KEY_ENTER);
            if(invite.empty()){
                std::ifstream in(data.parent_path()/("invite-"+std::to_string(week)+".txt"));
                if(!(in>>invite)||invite.size()!=8||invite[0]!='R')return fail("relay code");
            }
            if(!invite.starts_with(address))return fail("typed code differs");
            if(address.size()<invite.size())return key(invite[address.size()]);
            return key(KEY_ENTER);
        }
        if(week>1&&b.day==1) return key(KEY_C);
        return key(solo?KEY_ENTER:relay?KEY_G:KEY_H);
    }
    if(!entered&&host&&!solo&&net.mode==Session::Offline)
        return key(KEY_ESCAPE);
    if(seat<0) return key(0);
    if(!entered&&host&&!solo&&net.mode==Session::Host) {
        if(relay){
            if(net.notice!="中继已就绪")return key(0);
            std::ofstream out(data.parent_path()/("invite-"+std::to_string(week)+".txt"));
            out<<net.code<<std::endl;
            if(!out)return fail("relay invite file");
        }
        log<<"listening "<<port<<std::endl;
        entered=1;
    }
    if(relay&&week==2&&entered==2&&!recovered){
        if(!host&&!requested&&g.helm==pilot&&g.boat.z<-15.f&&g.grid.paid){
            std::ofstream signal(data.parent_path()/"interrupt.txt");
            signal<<net.code<<std::endl;
            if(!signal)return fail("request drop");
            requested=true;
            previousZ=g.boat.z;previousPress=g.grid.press;
            previousCash=g.job.cash;previousParts=g.grid.scrap;previousWall=g.job.wall;
            log<<"requested TCP interruption while sailing z="<<previousZ<<" press="<<previousPress<<std::endl;
        }
        if(net.present!=all&&((host&&(g.held&2u))||(!host&&requested&&net.mode==Session::Offline))){
            if(!lostAt){
                lostAt=now;
                if(host){
                    previousZ=g.boat.z;previousPress=g.grid.press;
                    previousCash=g.job.cash;previousParts=g.grid.scrap;previousWall=g.job.wall;
                }
                log<<"TCP gap held="<<g.held<<" seat="<<seat<<std::endl;
            }
            if(now-lostAt>8)return fail("rejoin timed out");
            if(!host&&menu&&now-lostAt>.8)return key(KEY_U);
            return key(0);
        }
        if(lostAt&&net.present==all){
            if(seat!=index||g.helm!=pilot||!g.crew[pilot].driving||g.crew[pilot].pos.z!=g.boat.z||
               fabsf(g.boat.z-previousZ)>(host?.01f:2.f)||g.grid.press<previousPress||
               g.job.cash!=previousCash||g.grid.scrap!=previousParts||g.job.wall!=previousWall||
               (!host&&net.code!=invite))return fail("reconnect changed state");
            recovered=true;
            log<<"restored by U seat="<<seat<<" helm="<<g.helm<<" z="<<g.boat.z
               <<" press="<<g.grid.press<<" cash="<<g.job.cash<<" scrap="<<g.grid.scrap
               <<" wall="<<g.job.wall<<std::endl;
        }
    }
    if(!solo&&net.present!=all){
        if(doneAt) return 1;
        if(entered==2) return fail("disconnected");
        return key(0);
    }
    if(entered!=2){
        entered=2;
        if(relay&&(!net.code.starts_with("R")||(!host&&net.code!=invite)))return fail("not relayed");
        log<<"ready seat="<<seat<<" day="<<d<<" cash="<<b.cash<<" wall="<<b.wall<<std::endl;
        if(remap)log<<"loaded SPACE="<<(index==1?"book":"chart")<<" week="<<week<<std::endl;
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
            log<<"finish route="<<b.route<<" stage="<<b.stage<<" mask="<<net.present
               <<" witness="<<b.witness<<" time="<<now-start<<std::endl;
            if(week==3&&(b.route!=route||b.witness!=(plan==3)))return fail("wrong ending");
        }
        if(now-doneAt>(week==3?(host?6.5:8.):(host?1.2:2.6)))return 1;
        return key(0);
    }
    const auto& p=g.crew[seat].pos;
    if(g.job.live||g.job.ended){
        if(g.job.ended){
            if(relay&&!recovered)return fail("missing relay recovery");
            if(!g.job.order||!g.grid.recovered||(!solo&&(!atSea||!pressSeen||!craneSeen))) return fail("lost rush job");
            if(!doneAt){
                doneAt=now;
                log<<"D8 delay="<<g.job.extended<<" press="<<g.grid.press<<" crane="<<g.grid.crane
                   <<" sea="<<atSea<<" recovered="<<g.grid.recovered
                   <<" votes="<<g.job.finishVotes<<" remaining="<<g.job.remaining<<std::endl;
            }
            return key(host&&now-doneAt>.9?KEY_R:0);
        }
        if(solo) return key(KEY_ONE);
        if(g.can_finish())return key((g.job.finishVotes&(1u<<seat))?0:KEY_F5);
        if(g.job.extended&&g.job.remaining<=nextReport) {
            log<<"rush t="<<g.job.remaining<<" pilot="<<g.helm<<" secured="<<g.grid.secured
               <<" feed="<<g.grid.feed<<" press="<<g.grid.press<<" crane="<<g.grid.crane<<std::endl;
            nextReport-=15;
        }
        pressSeen|=g.grid.feed==1;
        craneSeen|=g.grid.feed==2;
        atSea|=g.crew[pilot].zone==Zone::Wreck;
        if(seat==0&&!g.job.extended)return key(KEY_F);
        if(seat==0&&count==4)return key(0);
        if(seat==(relay?0:1)&&!g.grid.paid){
            if(g.target(seat)==Act::Press) return key(KEY_E);
            if(p.z>3.8f) return key(KEY_W,true);
            return key(KEY_A,true);
        }
        if(!relay&&seat==1)return key(0);
        if(seat==pilot){
            if(g.grid.secured) return key(0);
            auto act=g.target(seat);
            if((act==Act::Board&&g.crew[seat].zone==Zone::Yard)||act==Act::Land||act==Act::Cable) return key(KEY_E);
            if(g.crew[seat].zone==Zone::Wreck&&p.x>-.95f) return key(KEY_A,true);
            if(g.crew[seat].zone==Zone::Yard&&p.x>.32f) return key(KEY_A,true);
            if(g.crew[seat].zone==Zone::Yard&&p.x<-.32f) return key(KEY_D,true);
            return key(KEY_W,true);
        }
        if(g.grid.feed==2||g.grid.recovered) return key(0);
        if(g.target(seat)==Act::Crane) return key(g.grid.press>=Power::pressTime?KEY_E:0);
        if(p.z>.5f&&p.x>.25f) return key(KEY_A,true);
        if(p.z>.5f&&p.x<-.25f) return key(KEY_D,true);
        if(p.z>-2.35f) return key(KEY_W,true);
        return key(KEY_D,true);
    }
    doneAt=0;
    if(b.route){
        if(!host) return key(0);
        if(g.at_goal(seat)){
            const int action=plan==4&&b.stage==1?KEY_F:KEY_E;
            if(lastStage!=b.stage){
                log<<"station "<<b.stage+1<<" key="<<char(action)<<" x="<<p.x<<" y="<<p.y<<" z="<<p.z<<std::endl;
                lastStage=b.stage;
            }
            return key(action);
        }
        if(b.route==3){
            if(!b.stage)return key(KEY_S,true);
            if(b.stage==1)return key(KEY_D,true);
            return key(p.x>.25f?KEY_A:KEY_W,true);
        }
        if(b.route==1){
            if(g.lift.moving())return key(0);
            if(p.y<1.5f||(b.stage==1&&p.y<6.f)){
                // Approach both landings through the clear aisle facing the lift.
                if(p.z>-.95f)return key(KEY_W,true);
                if(p.x<9.55f)return key(KEY_D,true);
                if(p.x>9.85f)return key(KEY_A,true);
                if(p.z>-2.8f)return key(KEY_W,true);
                return key(KEY_E);
            }
            if(!b.stage){
                if(p.z<-1.2f)return key(KEY_S,true);
                return key(p.x<13.35f?KEY_D:KEY_S,true);
            }
            if(b.stage==1)return key(KEY_D,true);
            if(p.z<0.f)return key(KEY_S,true);
            return key(p.x>10.45f?KEY_A:KEY_S,true);
        }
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
    if(host&&plan!=1&&(d==15||d==16||(route==3&&(d==18||d==19)))&&b.assisted!=d){
        if(!routes) return key(KEY_K);
        return key(route==3&&d!=18?KEY_THREE:KEY_TWO);
    }
    if(routes) return key(KEY_K);
    if(chart)return fail("ready opened chart");
    if(!ledger) {
        if(remap&&readyStep>0&&readyStep<4)return fail("ready closed book");
        return key(prefs.keys[Book]);
    }
    const bool ready=(g.council.ready&(1u<<seat))!=0;
    if(count==3&&d==1){
        if(host){
            readySeen|=g.council.ready;
            withdrawn|=readySeen&~g.council.ready;
            if((withdrawn&6)!=6)return key(0);
            if(!readyStep){
                log<<"host saw two ready withdrawals PASS"<<std::endl;
                readyStep=4;
            }
        }else if(readyStep==0&&ready)return fail("opening book readied order");
    }
    const int orders[]={2,0,2,0,0,2,0};
    const int desired=b.final_vote()?route-1:orders[(d-1)%7];
    if(b.final_vote()&&!(b.routes()&(1u<<desired)))return fail("ending locked");
    if(d==21&&!b.worked&&controller(2,all)==seat&&b.jobs[2]!=Work::Refine) return key(KEY_F3);
    if(g.council.votes[seat]!=desired) return key(KEY_ONE+desired);
    if(remap&&d==1&&readyStep<4){
        if(readyStep==1||readyStep==3) {
            if(ready==(readyStep==1))++readyStep;
            if(readyStep==4)log<<"ready withdrawn, ledger still open PASS"<<std::endl;
            return key(0);
        }
        key(KEY_F6);
        if(prior==KEY_F6)++readyStep;
        return 0;
    }
    if(!solo&&!ready) return key(remap?KEY_F6:KEY_SPACE);
    if(host&&g.council.approved(net.present)&&b.assignedBuyer==desired) return key(KEY_ENTER);
    return key(0);
}
}
