#include "archive.hpp"
#include "portable.hpp"
#include "trace.hpp"
#include <fstream>

namespace ek {
int save_test(bool read) {
    auto dir=init_storage(true);
    Ledger b;
    std::ofstream out(dir/"resume.log",read?std::ios::app:std::ios::trunc);
    if(!read) {
        b.assignedBuyer=2;
        if(!b.work()||!b.ship(2)||!b.settle()||!store_book(dir,b)||!b.dawn()) return 71;
        b.assign(0,Work::Press); b.assign(1,Work::Salvage); b.assign(2,Work::Upgrade);
        b.assignedBuyer=1;
        if(!b.work()||!b.ship(1)||!b.settle()||!store_book(dir,b)) return 72;
        out<<"saved D2 "<<b.cash<<" coins "<<b.parts<<" parts heat="<<b.heat<<std::endl;
    } else {
        if(!restore_book(dir,b)||b.day!=2||b.ordered!=1||b.cash!=14||b.parts!=3||
           b.wall!=4||b.heat!=2||b.receipts[0].buyer!=2||b.receipts[0].cash!=16||
           b.receipts[1].paid!=17||b.receipts[1].crew[2]!=Work::Upgrade||
           b.ship(0)||b.work()||b.settle()) return 73;
        if(!b.dawn()||!b.improved||!b.canRefine||b.swell()!=2||b.assignedBuyer!=0||
           b.jobs[0]!=Work::Press||b.jobs[1]!=Work::Salvage||b.jobs[2]!=Work::Shop) return 74;
        out<<"restored receipts 2; D3 press/salvage/shop/repair; tide=2; upgraded; refine unlocked"<<std::endl;
    }
    return 0;
}

void history_ui(Font ui,const Ledger& b,int page) {
    const Color ivory{235,232,213,255}, amber{255,175,78,255};
    DrawRectangle(72,40,1136,639,{10,22,29,253});
    auto text=[&](const char* s,int x,int y,Color color) {
        DrawTextEx(ui,s,{float(x),float(y)},19,1,color);
    };
    text(TextFormat("港务账本    /   第 %d 周     逐日收支",page+1),111,77,amber);
    text("日期     买家      实收     余款     堤防     浪潮     分工                 批号",111,127,ivory);
    const char* buyers[]={"未成交","巡堤队","夜航商","拆船社"};
    const char* work[]={"捞","机","店","堤","精","改"};
    for(int i=0;i<7;i++){
        auto r=b.receipts[page*7+i];
        int y=186+i*56;
        if(!r.day) { text("尚未收工",111,y,{106,131,135,255}); continue; }
        text(TextFormat("%02d",r.day),111,y,ivory);
        text(buyers[r.buyer+1],224,y,amber);
        text(TextFormat("%d",r.paid),354,y,ivory);
        text(TextFormat("%d",r.cash),467,y,ivory);
        text(TextFormat("%d",r.wall),573,y,ivory);
        text(TextFormat("%d",r.tide),680,y,ivory);
        for(int j=0;j<4;++j) text(work[int(r.crew[j])],803+51*j,y,ivory);
        auto batch=trace(b,r.day);
        if(batch.code) text(TextFormat("%05i",batch.code),1010,y,amber);
        if(r.inspection) text("检",1112,y,amber);
    }
    text("左右键  切换周次       TAB  返回",111,613,amber);
}
}
