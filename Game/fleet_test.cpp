#include "session.hpp"
#include "invite.hpp"
#include "portable.hpp"
#include <chrono>
#include <fstream>
#include <thread>

namespace ek {
int fleet_test(int count,int index,int port) {
    using namespace std::chrono_literals;
    if(count<2||count>4||index<0||index>=count) return 100;
    std::ofstream log(init_storage(true)/("fleet-"+std::to_string(count)+"-"+std::to_string(index)+".log"));
    Session net;
    Voyage w;
    const unsigned all=(1u<<count)-1;
    std::string code=encode_room(0x7f000001);
    if(!(index?net.join(code,port):net.open(port,true))) return 101;
    if(!index) log<<"listening "<<port<<std::endl;
    bool pilot=false,boarded=false,left=false,gap=false,confirmed=false;
    bool checkedFirst=false,arranged=false,thirdLeft=false,sawPair=false,restored=false;
    const std::array<Work,4> changed{Work::Salvage,Work::Press,Work::Repair,Work::Salvage};
    int grace=0;
    for(int t=0;t<2600;++t){
        std::this_thread::sleep_for(5ms);
        net.poll(w);
        if(net.mode==Session::Offline) return confirmed?0:102;
        if(net.seat<0) continue;
        if(!pilot && net.seat==1) pilot=true;
        if(!index && w.helm==1 && !(net.present&2)) gap=true;
        Controls cmd;
        if(net.present==all && w.book.day==1) {
            if(pilot && !left) {
                if(w.helm==1 && w.boat.z<-13) {
                    left=true;
                    log<<"pilot disconnected z="<<w.boat.z<<std::endl;
                    net.leave();
                    std::this_thread::sleep_for(175ms);
                    if(!net.join(code,port)) return 103;
                    continue;
                }
                if(!boarded && w.target(1)==Act::Board) boarded=cmd.use=true;
                else if(!boarded&&w.crew[1].pos.x<-.26f)cmd.side=1;
                else if(!boarded&&w.crew[1].pos.x>.26f)cmd.side=-1;
                else if(!boarded||w.helm==1) cmd.forward=1;
            }
            if(w.helm==1 && w.boat.z<-12 && (!pilot||left)) {cmd.ready=1;cmd.ballot=0;}
        }
        if(w.book.day==2 && !checkedFirst) {
            if(w.book.cash!=13 || w.book.parts!=1 || w.book.wall!=7 || w.book.common!=0 ||
               w.book.receipts[0].buyer!=0 || w.crew[0].pos.z<4 || w.crew[1].pos.z>=-12 ||
               w.helm!=1 || (pilot&&(!left||net.seat!=1))) return 104;
            log<<"seat "<<net.seat<<" day 2 cash 13 parts 1 stock 0 wall 7 pilot 1 PASS"<<std::endl;
            checkedFirst=true;
            confirmed=count!=3;
        }
        if(count==3 && w.book.day==2) {
            const int seat=net.seat;
            if(net.present==7&&!arranged){
                if(assigned_to(0,7)!=9||assigned_to(1,7)!=2||assigned_to(2,7)!=4)return 120;
                log<<"D2 seat="<<seat<<" roles=P1:1,4 P2:2 P3:3"<<std::endl;
                if(seat==2) {
                    // The third worker switches from shop to repair, then locks the vote.
                    net.step(w,{.duty=2,.ballot=2,.ready=1},.016f);
                    net.step(w,{.duty=2,.ballot=0},.016f);
                }
                if(seat==1)cmd.ballot=1;
                arranged=true;
            }
            if(!index&&net.present==7&&w.book.jobs[3]!=Work::Salvage) {
                // P1 has a second worker: repair -> upgrade -> salvage.
                cmd.duty=3;cmd.ballot=2;
            }
            if(net.present==7&&w.book.jobs==changed&&w.council.votes[0]==2&&
               w.council.votes[1]==1&&w.council.votes[2]==2) {
                if(seat==2&&!thirdLeft&&(w.council.ready&4)){
                    thirdLeft=true;
                    log<<"P3 left after changing to repair and locking buyer 2"<<std::endl;
                    net.leave();
                    std::this_thread::sleep_for(235ms);
                    if(!net.join(code,port))return 121;
                    continue;
                }
                if(sawPair||thirdLeft){
                    if(thirdLeft&&seat!=2)return 122;
                    if(!restored){
                        log<<"D2 2/1/1 restored, jobs=salvage,press,repair,salvage votes=2,1,2"<<std::endl;
                        restored=true;
                    }
                    cmd.ready=1;
                }
            }
            if(net.present==3&&arranged){
                if(w.book.jobs!=changed||assigned_to(0,3)!=5||assigned_to(1,3)!=10)return 123;
                if(!sawPair)log<<"P3 absent: P1 took worker 3, P2 took worker 4, jobs retained"<<std::endl;
                sawPair=true;
            }
        }
        if(count==3&&w.book.day==3){
            auto& b=w.book;
            if(!restored||!checkedFirst||b.cash!=22||b.parts!=5||b.wall!=6||b.common||b.refined||
                b.receipts[1].buyer!=2||b.receipts[1].paid!=16||b.receipts[1].crew!=changed||
                b.jobs!=changed||b.receipts[2].day||b.pressCount!=2||b.salvageBonus!=1)return 124;
            if(!confirmed)log<<"D3 seat="<<net.seat<<" cash=22 parts=5 stock=0 wall=6 press=2 PASS"<<std::endl;
            confirmed=true;
        }
        if(confirmed)cmd.pause=1;
        net.step(w,cmd,.016f);
        if(!index && gap && net.present==all && w.book.day==1 && w.council.approved(all)) {
            if(!w.book.work()||!w.book.ship(w.book.assignedBuyer)||!w.book.settle()||!w.tomorrow()) return 105;
            log<<"pilot resumed before dawn"<<std::endl;
        }
        if(count==3&&!index&&restored&&w.book.day==2&&net.present==7&&w.council.approved(7)){
            if(w.book.assignedBuyer!=2||!w.book.work()||!w.book.ship(w.book.assignedBuyer)||
               !w.book.settle()||w.book.work()||!w.tomorrow())return 125;
        }
        if(confirmed&&w.council.paused(all)&&++grace>(index?30:10)) return 0;
    }
    log<<"timeout: "<<net.present<<" seat="<<net.seat<<" helm="<<w.helm<<" votes="<<w.council.ready
       <<" pilot="<<w.crew[1].pos.x<<","<<w.crew[1].pos.z<<std::endl;
    return 106;
}
}
