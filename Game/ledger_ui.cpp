#include "render.hpp"

namespace ek {
void ledger_ui(Font ui,const Voyage& g,int selected,bool host) {
    const auto& b=g.book;
    Color ivory{234,231,213,255},gold{255,179,79,255}, muted{164,188,190,255};
    auto write=[&](const char* s,int x,int y,int size,Color c){
        DrawTextEx(ui,s,{float(x),float(y)},float(size),1,c);
    };
    DrawRectangle(0,0,1280,720,{3,10,14,176});
    DrawRectangle(78,45,1124,630,{13,27,32,252});
    DrawRectangle(78,45,1124,5,gold);
    write(TextFormat("七号泊位  /  第 %02d 天",b.day),116,76,29,ivory);
    write(TextFormat("今夜潮汐 %d    堤防 %d/9    风声 %d/4",b.swell(),b.wall,b.heat),695,82,22,gold);
    write(TextFormat("港币 %d    废件 %d    一级货 %d    二级货 %d    工人 %d    旧机器 %d",
        b.cash,b.parts,b.common,b.refined,b.workers,b.machines),117,135,20,muted);
    static const char* buyers[]={"巡堤队","夜航商","拆船社"};
    static const char* effect[]={"堤防 +2","风声 +2   次夜潮汐 +1","废件 +2   明日打捞 +1"};
    for(int i=0;i<3;i++){
        auto o=b.quote(i);
        int x=116+354*i;
        bool on=i==selected;
        DrawRectangle(x,192,337,168,on?Color{54,64,60,255}:Color{25,45,52,255});
        DrawRectangle(x,192,337,3,on?gold:muted);
        write(TextFormat("%d   %s",i+1,buyers[i]),x+19,212,23,on?gold:ivory);
        write(TextFormat("%d 箱%s",o.amount,o.tier==1?"一级货":"二级货"),x+19,263,19,ivory);
        write(TextFormat("%d 币",o.pay),x+225,256,26,gold);
        write(effect[i],x+19,317,18,muted);
    }
    auto o=b.quote(selected);
    int gap=o.amount-(o.tier==1?b.common:b.refined);
    write(b.ordered>=0?TextFormat("今日已交付：%s",buyers[b.ordered]):gap>0?
          TextFormat("还缺 %d 箱%s，缺货时保留库存",gap,o.tier==1?"一级货":"二级货"):"库存充足，可以交货",
          116,401,21,ivory);
    write(host?"1 / 2 / 3  选择买家       ENTER  交货       B  合上账本":"等候房主交货     B  合上账本",
        116,609,19,gold);
}
}
