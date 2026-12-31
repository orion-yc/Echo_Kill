#include "session.hpp"
#include "portable.hpp"
#include "render.hpp"
#include "invite.hpp"
#include "archive.hpp"
#include <chrono>
#include <fstream>
#include <thread>

namespace ek {
static bool planning_burst(Session& host,Voyage& world,Session& client,Voyage& peer,std::ofstream& report){
    // Delay the host tick until several valid client messages share one receive frame.
    auto flush=[&]{
        for(int k=0;k<12;++k){
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
            host.poll(world);
        }
        host.step(world,{},.04f);
        for(int k=0;k<8;++k){
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            client.poll(peer);
        }
    };
    auto send=[&](Controls input){client.step(peer,input,.04f);};
    if(host.present!=7||client.seat!=2||world.book.jobs[2]!=Work::Shop)return false;
    send({.duty=2}); // shop -> repair
    send({.duty=2}); // repair -> upgrade, refinement locked
    send({.duty=2,.ballot=2}); // upgrade -> salvage
    send({.ready=1});
    send({.duty=2,.ballot=1}); // the order and worker are locked
    flush();
    report<<"3 seats burst: job="<<int(world.book.jobs[2])<<" vote="<<world.council.votes[2]
          <<" ready="<<world.council.ready<<std::endl;
    if(world.book.jobs[2]!=Work::Salvage||world.council.votes[2]!=2||world.council.ready!=4||
       peer.book.jobs!=world.book.jobs||peer.council.votes!=world.council.votes||peer.council.ready!=4)return false;
    send({.ready=0});
    send({.duty=2,.ballot=0});
    send({.duty=2});
    flush();
    return world.book.jobs[2]==Work::Shop&&peer.book.jobs==world.book.jobs&&
        !world.council.ready&&world.council.votes[2]==0;
}
int invite_test(int port){
    std::ofstream report(init_storage(true)/"invite.log");
    unsigned ip=0;
    if(!decode_room(encode_room(0xc0a8013e),ip)||ip!=0xc0a8013e||
       decode_room("L00INVALID",ip)||decode_room("R1234567",ip)) return 50;
    Session host;
    std::array<Session,4> clients;
    std::array<Voyage,4> replicas;
    Voyage world;
    world.crew[2].pos={13.55f,5.2f,3.3f};
    if(host.join("bad",port)||host.notice.empty()||!host.open(port,true)) return 51;
    for(int i=0;i<4;++i) {
        if(!clients[i].join(host.code,port)) return 52;
        for(int k=0;k<50;k++){
            host.poll(world);host.step(world,{},.02f);
            for(int j=0;j<=i;j++){
                clients[j].poll(replicas[j]);
                if(clients[j].mode==Session::Client) clients[j].step(replicas[j],{},.02f);
            }
            if(clients[i].seat>0 || clients[i].mode==Session::Offline) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
        if(i<3 && clients[i].seat!=i+1) return 53;
        if(i==1&&!planning_burst(host,world,clients[i],replicas[i],report)) return 78;
    }
    if(host.present!=15||clients[3].notice!="房间已满") return 54;
    if(world.target(2)!=Act::Bench||replicas[1].target(2)!=Act::Bench) return 77;
    report<<"P3 joined at occupied mezzanine workstation PASS"<<std::endl;
    for(int k=0;k<24;k++) {
        for(int j=0;j<3;j++) {
            clients[j].poll(replicas[j]);
            Controls cmd;
            if(k==0&&j==1) {cmd.duty=2;cmd.day=1;}
            if(k==5&&j==2) {cmd.duty=0;cmd.day=1;}
            clients[j].step(replicas[j],cmd,.02f);
        }
        host.poll(world);host.step(world,{},.02f);
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    if(world.book.jobs[2]!=Work::Repair||world.book.jobs[0]!=Work::Salvage||
       replicas[0].book.jobs!=world.book.jobs) return 56;
    for(int k=0;k<24;k++) {
        for(int j=0;j<3;j++) {
            clients[j].poll(replicas[j]);
            Controls plan{};
            if(k==0) {plan.ballot=j==2?2:1;plan.ready=1;plan.pause=1;}
            if(k==9&&j==2) {plan.ready=0;plan.ballot=1;plan.pause=0;}
            clients[j].step(replicas[j],plan,.02f);
        }
        Controls plan{};
        if(k==0) {plan.ballot=2;plan.ready=1;plan.pause=1;}
        host.poll(world);host.step(world,plan,.02f);
        if(k==7 && (!world.council.paused(15)||!world.council.approved(15)||
           world.book.assignedBuyer!=2||replicas[1].book.assignedBuyer!=2)) return 58;
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    if(world.council.paused(15)||world.council.approved(15)||world.book.assignedBuyer!=1||
       replicas[0].book.assignedBuyer!=1) return 59;
    report<<"4 seats tied 2-2 -> host, unanimous pause, P4 changes to 3-1, resumed PASS"<<std::endl;
    auto pump=[&](int frames){
        for(int n=0;n<frames;n++){
            host.poll(world); host.step(world,{},.02f);
            for(int j=0;j<3;j++) if(clients[j].mode==Session::Client){
                clients[j].poll(replicas[j]);
                if(clients[j].mode==Session::Client) clients[j].step(replicas[j],{},.02f);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    auto& p3=world.crew[2];
    world.parcel=p3.pos;
    clients[1].step(replicas[1],{.use=true,.ready=0},.04f);
    pump(8);
    if(world.owner!=2 || !p3.carrying) return 81;
    if(!world.book.reserve(Work::Press)) return 82;
    world.grid.switch_to(1);
    float z=p3.pos.z,x=p3.pos.x;
    clients[1].leave();
    for(int k=0;k<40&&host.present==15;k++) {
        host.poll(world);host.step(world,{},.02f);
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    if(host.present!=11||controller(2,host.present)!=0||world.book.jobs[2]!=Work::Repair) return 57;
    report<<"P3 repair replicated, P4 cross-edit refused; P3 exit -> P1 retains repair PASS"<<std::endl;
    float before=world.grid.press;
    if(!clients[1].join(host.code,port)) return 83;
    pump(18);
    auto& restored=replicas[1];
    if(clients[1].seat!=2||!restored.crew[2].carrying||restored.owner!=2||
       restored.crew[2].pos.x!=x||restored.crew[2].pos.z!=z||restored.grid.press<=before||
       restored.council.votes[2]!=1||restored.book.parts!=0||!restored.book.running) return 84;
    report<<"P3 same seat, position, vote, cargo and queue restored PASS"<<std::endl;
    world.advance(50);
    // Supply a valid overnight fixture, then transmit a still-buffered day-one request.
    world.book.assign(3,Work::Shop);
    if(!world.book.work()||!world.book.ship(0)||!world.book.settle()) return 85;
    clients[1].leave();
    if(!world.tomorrow()) return 86;
    auto beforeJobs=world.book.jobs;
    clients[0].step(replicas[0],{.duty=1,.ballot=2},.04f);
    pump(12);
    if(world.book.jobs!=beforeJobs||world.council.votes[1]!=0||world.book.day!=2) return 87;
    if(!clients[1].join(host.code,port)) return 88;
    pump(18);
    if(restored.book.day!=2||restored.book.cash!=world.book.cash||
       restored.book.receipts[0].buyer!=0||restored.owner!=2||world.council.ready) return 89;
    report<<"day transition reconnect, late D1 ignored, one payment PASS"<<std::endl;
    if(!world.book.work()||!world.book.ship(0)||!world.book.settle()) return 90;
    // P2 has not received the host's closing snapshot yet. Its last active-shift
    // mark must not execute after closing, even though both packets say day two.
    if(replicas[0].book.settled||world.crew[1].markTime>0)return 91;
    clients[0].step(replicas[0],{.ping=true},.04f);
    pump(12);
    if(world.crew[1].markTime>0||!replicas[0].book.settled)return 92;
    clients[0].step(replicas[0],{.ping=true},.04f);
    pump(12);
    if(world.crew[1].markTime<=0||replicas[2].crew[1].markTime<=0)return 93;
    report<<"same-day late input ignored, current-phase ping replicated PASS"<<std::endl;
    world=Voyage{};
    world.online=host.present;
    for(int buyer:{1,0,0}){
        world.book.assign(2,Work::Salvage);
        if(!world.book.work()||!world.book.ship(buyer)||!world.book.settle()||!world.tomorrow())return 124;
    }
    for(int seat:{1,2}){
        world.crew[seat].zone=Zone::Wreck;
        world.crew[seat].pos={2.75f,1.2f,-44.5f};
    }
    pump(12);
    if(replicas[0].target(1)!=Act::Rescue||replicas[1].target(2)!=Act::Rescue)return 125;
    // Both clients act on the old marker before seeing the host's accusation.
    for(int i:{0,1})clients[i].step(replicas[i],{.use=true},.04f);
    auto& book=world.book;
    const int coins=book.cash,barrier=book.wall;
    if(!book.inquire(Inquiry::Accuse))return 126;
    pump(12);
    if(world.rescue_open()||book.rescued||book.cash!=coins||book.wall!=barrier)return 127;
    for(int i=0;i<3;++i){
        const auto& copy=replicas[i];
        if(clients[i].seat!=i+1||copy.rescue_open()||copy.book.rescued||
           copy.book.passage()!=-1||copy.book.cash!=coins||copy.book.wall!=barrier)return 128;
    }
    report<<"D4 closed rescue lane, two stale interactions refused, four seats agree PASS"<<std::endl;
    // Place two rescuers within reach in a fresh D8 fixture. Both clients
    // press use twice before a host tick; the bonus belongs to the active job.
    world=Voyage{};
    world.online=host.present;
    for(int buyer:{2,0,2,0,0,2,0}){
        if(!world.book.work()||!world.book.ship(buyer)||!world.book.settle()||!world.tomorrow())return 99;
    }
    if(world.book.cash!=81||world.book.wall!=6||!world.job.live)return 100;
    for(int seat:{1,2}){
        world.crew[seat].zone=Zone::Wreck;
        world.crew[seat].pos={2.75f,1.2f,-44.5f};
    }
    pump(12);
    for(int k=0;k<2;k++)for(int i:{0,1})clients[i].step(replicas[i],{.use=true},.04f);
    pump(12);
    report<<"D8 shared rescue: task cash="<<world.job.cash<<" wall="<<world.job.wall
          <<" daily cash="<<world.book.cash<<" wall="<<world.book.wall<<std::endl;
    if(!world.book.rescued||world.job.cash!=84||world.job.wall!=7)return 101;
    for(int i=0;i<3;++i)if(!replicas[i].book.rescued||replicas[i].job.cash!=84||replicas[i].job.wall!=7)return 102;
    world.grid.switch_to(1);
    world.advance(90);
    world.file_result();world.file_result();
    pump(10);
    if(world.book.cash!=93||world.book.wall!=9||world.target(1)==Act::Rescue)return 103;
    for(int i=0;i<3;i++)if(replicas[i].book.cash!=93||replicas[i].book.wall!=9||!replicas[i].book.rescued)return 104;
    report<<"D8 four seats: two rescuers, four requests, cash=93 wall=9 after filing, single reward PASS"<<std::endl;
    world=Voyage{};
    world.online=host.present;
    host.step(world,{.start=true},.02f);
    world.crew[0].pos={2.6f,1.2f,-2.6f};
    world.crew[1].pos={-2,1.2f,3.5f};
    world.crew[2].zone=Zone::Wreck;
    world.crew[2].pos={-1.f,1.2f,-42.7f};
    world.crew[3].pos={2,1.2f,3.5f};
    pump(10);
    clients[0].step(replicas[0],{.use=true},.04f);
    clients[1].step(replicas[1],{.use=true},.04f);
    pump(10);
    if(!world.grid.press_running()||!world.grid.crane_paused(false))return 105;
    host.step(world,{.use=true},.02f);
    pump(8);
    if(!world.grid.press_paused()||!world.grid.crane_running(false))return 106;
    clients[2].step(replicas[2],{.special=true},.04f);
    pump(10);
    if(!world.job.battery||world.grid.feed||world.job.wall!=3)return 107;
    clients[0].step(replicas[0],{.use=true},.04f);
    pump(8);
    host.step(world,{.use=true},.02f);
    pump(10);
    for(int i=0;i<3;i++){
        const auto& v=replicas[i];
        if(!v.job.battery||v.job.wall!=3||!v.grid.press_running()||!v.grid.crane_running(true)||
           v.grid.press<.3f||v.grid.crane<.3f||v.outage())return 108;
    }
    report<<"P4 battery, P2 resume; P1 crane cannot steal mains, all peers advancing, wall=3 PASS"<<std::endl;
    host.step(world,{.finish=1},.02f);
    if(world.job.finishVotes||world.can_finish())return 131;
    world.advance(52);
    pump(8);
    if(!world.can_finish()||!world.rescue_open())return 132;
    host.step(world,{.finish=1},.02f);
    for(int i:{0,1})clients[i].step(replicas[i],{.finish=1},.04f);
    pump(8);
    if(world.job.finishVotes!=7||world.job.ended||world.council.ready)return 133;
    clients[0].step(replicas[0],{.finish=0},.04f);
    clients[2].step(replicas[2],{.finish=1},.04f);
    pump(8);
    if(world.job.finishVotes!=13||world.job.ended)return 134;
    // P3 can still rescue while waiting for P2. Voting is not a ready lock.
    world.crew[2].pos={2.75f,1.2f,-44.5f};
    pump(8);
    clients[1].step(replicas[1],{.use=true},.04f);
    pump(8);
    if(!world.book.rescued||world.job.cash!=11||world.job.wall!=4)return 135;
    for(int k=0;k<2;++k)clients[0].step(replicas[0],{.finish=1},.04f);
    pump(10);
    if(!world.job.ended||!world.job.order||world.job.remaining<30||world.job.cash!=20||
       world.job.wall!=6||world.grid.goods||world.council.ready)return 136;
    for(int i=0;i<3;++i){
        const auto& j=replicas[i].job;
        if(!j.ended||j.finishVotes!=15||j.cash!=20||j.wall!=6||j.remaining!=world.job.remaining)return 137;
    }
    report<<"early delivery: withdrawal, rescue, unanimous 4/4, cash=20 wall=6 remaining="
          <<world.job.remaining<<" PASS"<<std::endl;
    world=Voyage{};
    world.online=host.present;
    // Recreate the loan using normal bench actions. A peer's stale production
    // request and the host's own input must both be rejected after repayment.
    world.crew[0].pos={13.5f,5.2f,3.f};
    for(int command:{2,3,11})world.tick(0,{.machine=command},.02f);
    book.jobs.fill(Work::Repair);
    if(!book.work()||!book.settle()||book.cash!=1||!world.tomorrow())return 155;
    world.crew[1].pos={-2,1.2f,3.5f};
    pump(10);
    clients[0].step(replicas[0],{.use=true,.ballot=2,.ready=1},.04f);
    host.step(world,{.duty=0,.ballot=1},.04f);
    pump(10);
    auto lost=[](const Voyage& v) {
        return v.book.failure==1&&v.book.cash==-3&&!v.book.worked&&!v.book.receipts[1].day&&
               !v.book.running&&v.book.jobs[0]==Work::Repair&&!v.council.ready&&!v.book.assignedBuyer;
    };
    if(!lost(world)||!lost(replicas[0])||!lost(replicas[1])||!lost(replicas[2]))return 156;
    if(!retry_week(world,init_storage(true)))return 157;
    pump(10);
    for(int i=0;i<3;i++)if(replicas[i].book.day!=1||replicas[i].book.cash!=8||
        replicas[i].book.failure||replicas[i].online!=15)return 158;
    report<<"D2 debt failure: four seats locked at -3, retry D1 cash=8 PASS"<<std::endl;
    host.leave();
    for(int i=0;i<40 && clients[0].mode==Session::Client;i++){
        clients[0].poll(replicas[0]);
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    if(clients[0].notice!="已断开连接") return 55;
    report<<"LAN code, invalid code, 4 joined, fifth refused, host disconnected PASS"<<std::endl;
    return 0;
}
static bool room_frame(const Voyage& g, const Session& net, bool host) {
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(1280,720,"Echo_Kill");
    if(!IsWindowReady()) return false;
    Painter paint;
    Font ui=load_ui();
    paint.init(ui);
    BeginDrawing();
    paint.draw(g,follow(g,net.seat,0,.4f),1.4f,net.present);
    team_status(ui,g,net.present,net.seat);
    power_status(ui,g);
    bool ok=capture(init_storage(true),host?"host.png":"peer.png");
    EndDrawing();
    if(ui.texture.id!=GetFontDefault().texture.id) UnloadFont(ui);
    paint.release();
    CloseWindow();
    return ok;
}

int room_test(const std::string& role,int port) {
    bool proxy=role=="relay-host"||role=="relay-peer";
    bool host=role=="host"||role=="relay-host";
    if (!host && role!="peer"&&!proxy) return 40;
    std::ofstream file(init_storage(true)/(role+".log"));
    Session net;
    Voyage g;
    g.parcel={-.5f,1.2f,4.15f};
    if(host) {
        g.book.common=4;
        g.book.worked=true;
        if(!g.book.ship(2)||!g.book.dawn()) return 48;
        if(!g.book.reserve(Work::Press)) return 48;
        g.grid.switch_to(1);
        g.book.beacon=true;
        g.shiftSeconds=205;
    }
    if(proxy) {
        auto path=init_storage(true)/"test-room.txt";
        std::string code;
        if(!host) {std::ifstream in(path); in>>code; if(code.empty()) return 41;}
        if(!net.relay("127.0.0.1",port,code)) return 41;
        if(host) {std::ofstream out(path);out<<net.code<<std::endl;}
    } else if (!(host?net.open(port,true):net.join(encode_room(0x7f000001),port))) return 41;
    if(!proxy||!host) file<<"listening or connecting "<<port<<std::endl;
    bool requested=false,claimed=false,boarding=false,observed=false;
    int grace=0;
    for(int i=0;i<1800;++i){
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
        net.poll(g);
        if(proxy&&host&&net.notice=="中继已就绪"&&file.tellp()==0)
            file<<"listening or connecting "<<port<<std::endl;
        if(net.mode==Session::Offline || (host && claimed && net.present!=3)) return 42;
        // The contested crate fixture starts with both players at the counter.
        // Don't let the AI walk away while the second process is starting.
        if(host&&!claimed&&net.present==1) continue;
        Controls input{};
        if(net.present==3) {
            if(!requested && (!host || net.queued_use(1))) {
                if(g.target(0)!=Act::Collect||g.target(1)!=Act::Collect) return 43;
                input.use=input.ping=requested=true;
                file<<"same crate in range of both players"<<std::endl;
            } else if(g.owner==0) {
                if(!(g.crew[0].carrying&&!g.crew[1].carrying&&g.crew[0].markTime>0&&g.crew[1].markTime>0)) return 44;
                if(!claimed) file<<"winner=0 owners=1 pings=2"<<std::endl;
                claimed=true;
                if(!host){
                    if(!boarding && g.target(1)==Act::Board) input.use=boarding=true;
                    else if(!boarding && g.crew[1].pos.x<-.26f) input.side=1;
                    else if(!boarding && g.crew[1].pos.x>.26f) input.side=-1;
                    else if(!boarding||g.helm==1) input.forward=1;
                }
                if(g.helm==1 && g.crew[1].driving && g.boat.z < -12 && g.crew[0].pos.z>4 &&
                   g.crew[1].pos.z==g.boat.z && g.speed>2 && net.seat==(host?0:1)) {
                    if(!observed) file<<"seat="<<net.seat<<" pilot=1 counter=0 cargo=0 boat_z="
                                     <<g.boat.z<<" speed="<<g.speed<<" PASS"<<std::endl;
                    observed=true;
                    if(++grace>10) {
                        if(!g.book.beacon||!g.grid.paid || g.grid.feed!=1 || g.grid.press<1 || g.grid.scrap!=2) return 47;
                        if(g.book.day!=2||g.book.salvageBonus!=1||g.book.common!=2||g.book.cash!=13||
                           g.book.parts!=2||!g.book.running) return 49;
                        file<<"day=2 common=2 cash=13 parts=2 press reserved"<<std::endl;
                        file<<"press="<<g.grid.press<<" scrap="<<g.grid.scrap<<std::endl;
                        if(g.shiftSeconds<=205||g.darkness()!=1||g.rainfall()<.4f||g.rainfall()>.72f) return 76;
                        file<<"night clock="<<g.shiftSeconds<<" rain="<<g.rainfall()<<std::endl;
                        if(!room_frame(g,net,host)) return 46;
                        file<<"frame rendered"<<std::endl;
                        return 0;
                    }
                }
            }
        }
        net.step(g,input,1.f/60);
    }
    file<<"timeout mask "<<net.present<<" owner "<<g.owner<<" crew z "<<g.crew[1].pos.z<<std::endl;
    return 45;
}
}
