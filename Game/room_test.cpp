#include "session.hpp"
#include "portable.hpp"
#include "render.hpp"
#include <chrono>
#include <fstream>
#include <thread>

namespace ek {
static bool room_frame(const Voyage& g, const Session& net, bool host) {
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(1280,720,"Echo_Kill");
    if(!IsWindowReady()) return false;
    Painter paint;
    paint.init();
    Font ui=load_ui();
    BeginDrawing();
    paint.draw(g,follow(g,net.seat,0,.4f),1.4f,net.present);
    team_status(ui,g,net.present,net.seat);
    power_status(ui,g.grid);
    bool ok=capture(init_storage(true),host?"host.png":"peer.png");
    EndDrawing();
    if(ui.texture.id!=GetFontDefault().texture.id) UnloadFont(ui);
    paint.release();
    CloseWindow();
    return ok;
}

int room_test(const std::string& role,int port) {
    bool host=role=="host";
    if (!host && role!="peer") return 40;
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
    }
    if (!(host?net.open(port,true):net.join("127.0.0.1",port))) return 41;
    file<<"listening or connecting "<<port<<std::endl;
    bool requested=false,claimed=false,boarding=false,observed=false;
    int grace=0;
    for(int i=0;i<1800;++i){
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
        net.poll(g);
        if(net.mode==Session::Offline || (host && claimed && net.present!=3)) return 42;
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
                    else if(!boarding||g.helm==1) input.forward=1;
                }
                if(g.helm==1 && g.crew[1].driving && g.boat.z < -12 && g.crew[0].pos.z>4 &&
                   g.crew[1].pos.z==g.boat.z && g.speed>2 && net.seat==(host?0:1)) {
                    if(!observed) file<<"seat="<<net.seat<<" pilot=1 counter=0 cargo=0 boat_z="
                                     <<g.boat.z<<" speed="<<g.speed<<" PASS"<<std::endl;
                    observed=true;
                    if(++grace>10) {
                        if(!g.grid.paid || g.grid.feed!=1 || g.grid.press<1 || g.grid.scrap!=2) return 47;
                        if(g.book.day!=2||g.book.salvageBonus!=1||g.book.common!=2||g.book.cash!=20||
                           g.book.parts!=2||!g.book.running) return 49;
                        file<<"day=2 common=2 cash=20 parts=2 press reserved"<<std::endl;
                        file<<"press="<<g.grid.press<<" scrap="<<g.grid.scrap<<std::endl;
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
