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
        if(w.book.day==2) {
            if(w.book.cash!=13 || w.book.parts!=1 || w.book.wall!=7 || w.book.common!=0 ||
               w.book.receipts[0].buyer!=0 || w.crew[0].pos.z<4 || w.crew[1].pos.z>=-12 ||
               w.helm!=1 || (pilot&&(!left||net.seat!=1))) return 104;
            if(!confirmed) log<<"seat "<<net.seat<<" day 2 cash 13 parts 1 stock 0 wall 7 pilot 1 PASS"<<std::endl;
            confirmed=true;
            cmd.pause=1;
        }
        net.step(w,cmd,.016f);
        if(!index && gap && net.present==all && w.book.day==1 && w.council.approved(all)) {
            if(!w.book.work()||!w.book.ship(w.book.assignedBuyer)||!w.book.settle()||!w.tomorrow()) return 105;
            log<<"pilot resumed before dawn"<<std::endl;
        }
        if(confirmed&&w.council.paused(all)&&++grace>(index?30:10)) return 0;
    }
    log<<"timeout: "<<net.present<<" seat="<<net.seat<<" helm="<<w.helm<<" votes="<<w.council.ready
       <<" pilot="<<w.crew[1].pos.x<<","<<w.crew[1].pos.z<<std::endl;
    return 106;
}
}
