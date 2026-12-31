#include "render.hpp"
#include "settings.hpp"
#include "archive.hpp"
#include "portable.hpp"
#include <cmath>

namespace ek {
static constexpr Vector3 destinations[3][3]={
    {{13.5f,5.2f,3.25f},{14.45f,9.2f,-2.8f},{10.3f,9.2f,2.8f}},
    {{3.05f,1.2f,-2.8f},{0,1.2f,5.25f},{0,1.2f,-3.7f}},
    {{0,1.2f,5.25f},{2.7f,1.2f,5.3f},{0,1.2f,-3.7f}}
};
bool Voyage::elect() {
    if(!book.final_vote()||!council.approved(online)) return false;
    int winner=council.winner(online);
    if(!(book.routes()&(1u<<winner))) return false;
    book.route=winner+1;book.stage=0;council={};
    return true;
}
bool Voyage::at_goal(int seat) const {
    if(!book.route||book.stage==3||crew[seat].zone!=Zone::Yard) return false;
    const auto& goal=destinations[book.route-1][book.stage];
    auto p=crew[seat].pos;
    return fabsf(goal.y-p.y)<.5f&&hypotf(p.x-goal.x,p.z-goal.z)<1.23f;
}
bool Voyage::final_action(int seat,bool alternative) {
    if(!at_goal(seat)) return false;
    if(book.route==3&&book.stage==1) book.witness=!alternative;
    else if(alternative) return false;
    if(book.route==1 && book.stage==1) book.beacon=true;
    ++book.stage;
    return true;
}
void finale_ui(Font ui,const Voyage& g,int seat) {
    const auto& b=g.book;
    const Color gold{253,185,85,255}, navy{7,17,23,246};
    const char* titles[]={"守港人","独立船厂","影子商会"};
    const char* tasks[][3]={
        {"夹层复刻台：接通母机","上层航标：改接公共电网","上层水泵：恢复下层区浮力"},
        {"码头吊机：吊装船体","柜台：召回四名工人","双灯码头：启动拖船离港"},
        {"柜台：取走原始账簿","柜台右侧：E 带证人  F 留下","双灯码头：沿秘密航线撤离"}
    };
    auto label=[&](const char* msg,int x,int y,int size,Color col){
        DrawTextEx(ui,prefs.hint(msg).c_str(),{float(x),float(y)},float(size),1,col);
    };
    if(b.stage<3){
        auto goal=destinations[b.route-1][b.stage];
        auto p=g.crew[seat].pos;
        DrawRectangle(20,16,556,132,navy);
        label(TextFormat("第 21 夜   /   %s   %d / 3",titles[b.route-1],b.stage+1),42,31,20,gold);
        label(tasks[b.route-1][b.stage],42,73,23,RAYWHITE);
        label(g.at_goal(seat)?"按 E 操作":TextFormat("距离 %.1f 米    %s",hypotf(goal.x-p.x,goal.z-p.z),
            fabsf(goal.y-p.y)<.5f?"同层":goal.y>p.y?"上楼":"下楼"),42,112,16,gold);
        return;
    }
    DrawRectangleGradientH(0,0,721,720,navy,{7,17,23,0});
    DrawRectangleGradientH(0,284,690,135,{7,17,23,173},{7,17,23,0});
    DrawRectangle(90,142,52,4,gold);
    label("ECHO_KILL    /    第 21 夜",89,167,21,gold);
    label(titles[b.route-1],85,218,57,RAYWHITE);
    const char* line=b.route==1?"一盏灯接着一盏。电流越过断桥，抵达被放弃的下层区。":
        b.route==2?"吊索收紧，旧铺在潮水里转身。它有了自己的船名。":
        b.witness?"账簿换来一条没有灯塔的航线。最后一个上船的人，是证人。":
                  "秘密航线已经打开。你把证人留在了逐渐远去的码头。";
    label(line,91,337,22,RAYWHITE);
    label(TextFormat("余款 %d    堤防 %d    信用 %d    图纸 %d",b.cash,b.wall,b.credit(),b.bench.blueprints),
        91,428,21,gold);
    label("ESC    返回菜单",91,613,18,RAYWHITE);
}
bool ending_check(std::string& report) {
    auto dir=init_storage(true)/"Votes";
    for(int scenario:{1,2,3,4}) {
        int path=std::min(scenario,3);
        Voyage w;
        if(!restore_book(dir/(path==1?"1":"2"),w.book)) return false;
        w.council.apply(1,0,{.day=21,.ballot=path-1},w.book);
        if(!w.elect()||w.book.route!=path) return false;
        auto& p=w.crew[0];
        auto go=[&](float x,float z){
            for(int i=0;i<720;i++){
                if(hypotf(x-p.pos.x,z-p.pos.z)<.07f) return true;
                w.tick(0,{.forward=1,.yaw=atan2f(x-p.pos.x,p.pos.z-z)},1.f/60);
            }
            report="blocked "+std::to_string(path)+" at "+std::to_string(p.pos.x)+","+std::to_string(p.pos.z);
            return false;
        };
        auto action=[&](int n){
            auto dest=destinations[path-1][n];
            if(!go(dest.x,dest.z)||!w.at_goal(0))return false;
            bool stay=scenario==4&&n==1;
            w.tick(0,{.use=!stay,.special=stay},.01f);
            return w.book.stage==n+1;
        };
        auto up=[&](){
            if(!go(9.64f,-1.17f)||!go(9.64f,-3))return false;
            w.tick(0,{.use=true},.01f);
            w.advance(2);
            return go(9.64f,-1.17f);
        };
        report="last night "+std::to_string(path);
        if(path==1){
            if(!go(0,-1.18f)||!up()||!go(13.5f,-1.17f)||!action(0)||
               !go(13.5f,-1.17f)||!up()||!go(14.45f,-1.17f)||!action(1)||!action(2))return false;
        } else if(path==2) {
            if(!go(0,-1.17f)||!go(3.05f,-1.17f)||!action(0)||!go(0,-1.17f)||
                !action(1)||!action(2))return false;
        } else if(!action(0)||!action(1)||!go(0,5.3f)||!action(2)||w.book.witness!=(scenario==3)) return false;
        auto final=dir/("ending-"+std::to_string(scenario));
        fs::create_directories(final);
        Ledger check;
        if(!store_book(final,w.book)||!restore_book(final,check)||check.stage!=3||
            check.route!=path||check.witness!=w.book.witness) return false;
    }
    report="three walkable endings and two witness outcomes; restored final records";
    return true;
}
}
