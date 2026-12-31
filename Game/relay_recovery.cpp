#include "session.hpp"
#include "portable.hpp"
#include <chrono>
#include <fstream>
#include <thread>

namespace ek {
// Test only: the separate loopback broker exits when the first pair closes.
// The runner then starts a fresh, empty broker on the same port.
int relay_recovery_test(int port){
    using namespace std::chrono;
    std::ofstream log(init_storage(true)/"relay-recovery.log");
    Session host,pilot,porter;
    Voyage shop,boat,deck;
    if(!host.relay("127.0.0.1",port))return 140;
    const auto room=host.code;
    auto tick=[&](){
        std::this_thread::sleep_for(milliseconds(5));
        host.poll(shop);
        if(host.mode!=Session::Host||host.code!=room)return false;
        host.step(shop,{},.005f);
        for(auto [peer,state]:{std::pair{&pilot,&boat},std::pair{&porter,&deck}}){
            peer->poll(*state);
            if(peer->mode==Session::Client)peer->step(*state,{},.005f);
        }
        return true;
    };
    auto until=[&](auto done){
        auto limit=steady_clock::now()+seconds(12);
        while(!done()){
            if(!tick()||steady_clock::now()>limit)return false;
        }
        return true;
    };
    auto enter=[&](Session& peer,int seat){
        if(!peer.relay("127.0.0.1",port,room))return false;
        if(!until([&]{return peer.seat==seat;}))return false;
        for(int i=0;i<32;++i)if(!tick())return false;
        return true;
    };
    if(!until([&]{return host.notice=="中继已就绪";})||!enter(pilot,1)||!enter(porter,2))return 141;
    shop.helm=1;
    shop.boat.z=-18.5f;
    shop.crew[1].pos=shop.boat;
    shop.crew[1].driving=true;shop.crew[1].zone=Zone::Skiff;
    shop.owner=2;shop.crew[2].carrying=true;
    if(!shop.book.reserve(Work::Press))return 142;
    shop.grid.switch_to(1);
    if(!until([&]{return boat.helm==1&&deck.owner==2&&boat.grid.press>.25f&&deck.grid.press>.25f;}))return 143;
    const float progress=shop.grid.press;
    log<<"before: seats="<<host.present<<" helm="<<shop.helm<<" owner="<<shop.owner
       <<" position="<<shop.boat.z<<" press="<<progress<<std::endl;
    pilot.leave();
    if(!until([&]{return host.present==1&&shop.held==6&&porter.mode==Session::Offline;})){
        log<<"outage: host="<<(host.mode==Session::Host)<<" room kept="<<(host.code==room)
           <<" held="<<shop.held<<std::endl;
        return 144;
    }
    log<<"outage: room kept, both seats held, press="<<shop.grid.press<<std::endl;
    if(!until([&]{return host.notice=="中继已就绪";}))return 145;
    // Rejoin in reverse order to ensure each client's own seat is restored.
    if(!enter(porter,2)||!enter(pilot,1))return 146;
    for(auto state:{&shop,&boat,&deck}){
        if(state->online!=7||state->held||state->helm!=1||state->owner!=2||
           state->boat.z!=-18.5f||!state->crew[1].driving||!state->crew[2].carrying||
           state->grid.press<=progress||!state->book.running||state->book.parts!=0||
           state->book.cash!=8||state->book.wall!=5)return 147;
    }
    log<<"restored: same room, P3 then P2, helm=1 owner=2 z=-18.5 cash=8 parts=0 wall=5 press="
       <<shop.grid.press<<" PASS"<<std::endl;
    return 0;
}
}
