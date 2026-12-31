#include "render.hpp"
namespace ek {
bool Ledger::expand(int option) {
    if(failure||day<8||day>14||worked||mother<1) return false;
    int cost=0;
    if(option==1||option==2){
        if(mother>=3) return false;
        cost=option==2 ? 8 : (mother==1?18:10);
        if(cash<cost)return false;
        mother=option==1?3:4;
        if(option==1) ++bench.blueprints;
    } else if(option==3||option==4) {
        if(extension||mother<3||cash<10) return false;
        cost=10;extension=option-2;
    } else if(option==5||option==6) {
        if(!extension||craneRights) return false;
        craneRights=option-4;
    } else return false;
    cash-=cost;
    return true;
}
void market_ui(Font ui,const Ledger& b,bool remote) {
    DrawRectangle(0,0,1280,720,{3,10,14,202});
    DrawRectangle(150,79,980,561,{13,29,37,252});
    Color amber{255,175,72,255};
    auto line=[&](int y,const char* s,bool highlight=false){
        DrawTextEx(ui,s,{196.f,float(y)},21,1,highlight?amber:RAYWHITE);
    };
    line(125,remote?"拆船市场   /   船台电报":"拆船市场   /   公共吊机办事处",true);
    line(184,TextFormat("余款 %d 币     第 %d 日    第十四夜前完成以下三项",b.cash,b.day));
    line(254,b.mother==3?"母机已恢复":b.mother==4?"替代设备已接入":
         TextFormat("1  用%s重建母机  %d 币         2  替代机组  8 币",
         b.mother==1?"铭牌":"控制芯",b.mother==1?18:10),b.mother<3);
    line(335,b.extension==1?"已增设装配车间":b.extension==2?"已增设堤防车间":
         "3  装配车间：开机班次多一箱      4  堤防车间：补堤多一点   各 10 币",
         b.mother>=3&&!b.extension);
    line(416,b.craneRights==1?"巡堤队可使用公用吊机":b.craneRights==2?"拆船社获得吊机优先权":
         "5  开放给巡堤队：每单 +3 币      6  拆船社优先：每单 +4 币",
         b.extension&&!b.craneRights);
    line(520,b.expanded()?"扩建完成，保留至拔锚日":"房主按数字键依次确认，余款不足时可先回铺经营");
    line(572,"Y  离开市场",true);
}

void market_model(const Ledger& b) {
    Color steel{45,71,77,255}, paint{183,82,35,255};
    DrawCube({19,.55f,-33},9,1.3f,7,steel);
    for(float x:{15.5f,22.5f}) DrawCylinder({x,1.2f,-35},.09f,.12f,3.5f,12,paint);
    for(int i=0;i<14;++i) DrawCube({15.75f+.5f*i,4.7f,-34},.51f,.21f,4,
        i%2?paint:Color{220,210,165,255});
    DrawCube({19,2,-35},6,1.6f,.75f,paint);
    worker({19,1.2f,-34.35f},PI,0,3,false);
    for(float x:{15.6f,22.4f}) DrawCube({x,3.5f,-34},.19f,1,.19f,{255,190,90,255});
    if(b.extension){
        DrawCube({8.25f,6.1f,6.5f},1.7f,1.8f,2.54f,b.extension==1?paint:steel);
        for(int i=0;i<4;i++) DrawCylinder({8.2f,6.9f,5.65f+.55f*i},.18f,.18f,.56f,12,steel);
    }
}
bool expansion_check(std::string& report) {
    report="D7 to market";
    Voyage w;
    auto& b=w.book;
    for(int buyer:{2,0,2,0,0,2,0}) {
        if(!b.work()||!b.ship(buyer)||!b.settle()||!w.tomorrow()) return false;
    }
    w.decision(3);w.decision(3);w.decision(1);w.file_result();
    if(b.mother!=1||b.expanded()) return false;
    w.boat={19,.62f,-27};w.helm=0;w.crew[0].pos=w.boat;w.crew[0].driving=true;
    if(w.target(0)!=Act::Market) return false;
    w.tick(0,{.use=true},.02f);
    if(w.crew[0].zone!=Zone::Market) return false;
    for(int path=1;path<=2;path++){
        Ledger market=b;
        report="market path "+std::to_string(path);
        if(!market.expand(path)||market.expand(path)||!market.expand(path+2)||
            !market.expand(path+4)||market.expand(5)||!market.expanded()) return false;
        if(market.cash!=b.cash-(path==1?28:18)||
           market.quote(path==1?0:2).pay!=b.quote(path==1?0:2).pay+(path==1?3:4)) return false;
        auto preview=market.forecast();
        if(path==1 && preview.common!=b.common+3) return false;
        for(int target:{2,0,2,0,0,2,0}) {
            if(!market.work()) return false;
            market.ship(target);
            if(!market.settle()||!market.dawn()) return false;
        }
        if(market.day!=15||market.mother!=2+path) return false;
    }
    report="D8 pier, nameplate rebuild and substitute both reached D15 with distinct rates";
    return true;
}
}
