#include "render.hpp"
#include <algorithm>
#include <cmath>

namespace ek {
bool Workshop::fitted(int station,int upgrade) const {
    if(station<0||station>=3||upgrade<=0) return false;
    const auto& pair=mounts[station];
    return pair[0]==upgrade||pair[1]==upgrade;
}
bool Workshop::fit(int station,int upgrade) {
    if(station<0||station>=3||upgrade<=0||upgrade>3||fitted(station,upgrade)) return false;
    if(upgrade!=3 && fitted(station,3-upgrade)) return false;
    for(int i=0;i<slots;++i) if(!mounts[station][i]) {
        mounts[station][i]=upgrade;
        return true;
    }
    return false;
}
bool Workshop::remove(int station,int socket,bool afterWork) {
    if(!afterWork||station<0||station>=3||socket<0||socket>=slots||!mounts[station][socket])
        return false;
    mounts[station][socket]=0;
    return true;
}

void Voyage::run_queue() {
    auto& b=book.bench;
    if(!b.queued||book.running||book.worked||job.live) return;
    auto seat=b.queueOwners[0];
    if(!(online&(1u<<seat))) seat=0;
    if(!book.reserve(Work::Press,assigned_to(seat,online))) return;
    for(int i=1;i<b.queued;i++) b.queueOwners[i-1]=b.queueOwners[i];
    --b.queued;
    grid.paid=true;grid.press=0;grid.feed=1;grid.scrap=book.parts;
}

void Voyage::operate(int seat,int command) {
    auto& b=book.bench;
    if(book.settled) {
        if(command==5||command==6) b.remove(0,command-5,true);
        return;
    }
    switch(command){
    case 1:
        if(b.queued<4) b.queueOwners[b.queued++]=seat;
        run_queue();
        break;
    case 2: b.symbol=(b.symbol+1)%3;break;
    case 3: case 4:
        if(!b.salvage || (command==3&&b.symbol!=b.pattern())) return;
        --b.salvage; ++b.dismantled;
        if(command==3) ++b.blueprints;
        else if(b.dismantled==2) b.slots=2;
        else book.parts+=6;
        if(b.dismantled>=2) b.slots=2;
        break;
    case 5: if(b.blueprints) b.fit(0,1);break;
    case 6: if(b.blueprints&&b.slots==2) b.fit(0,3);break;
    case 7: b.queued=0;break;
    }
}
void bench_ui(Font ui,const Voyage& g) {
    auto& m=g.book.bench;
    auto row=[&](int y,const char* str,Color c=RAYWHITE){DrawTextEx(ui,str,{45.f,float(y)},18,1,c);};
    DrawRectangle(26,168,574,280,{8,17,26,236});
    row(189,TextFormat("复刻台    废机 %d    图纸 %d    槽位 %d / 2",m.salvage,m.blueprints,m.slots),ORANGE);
    const char* runes[]={"潮","锚","轮"};
    row(233,TextFormat("刻印：%s    目标：%s    F 切换    T 复刻",runes[m.symbol],runes[m.pattern()]));
    row(272,m.dismantled==1?"X 拆下改装位":"X 拆为 6 废件");
    row(311,TextFormat("等待 %d 批    %s    Z 撤销等候",m.queued,
        g.book.running?g.grid.feed==1?"正在生产":"等待通电":m.queued?
        (g.book.parts<2?"缺少废件":"工时不足"):"空闲"));
    row(352,g.book.settled?"收工拆回  1 号槽 / 2 号槽":"1 飞轮    2 机械臂    E 增加一批",ORANGE);
    row(394,TextFormat("已安装：%s   %s",m.fitted(0,1)?"飞轮":"-",m.fitted(0,3)?"机械臂":"-"));
}
bool bench_check(std::string& report) {
    Voyage g;
    auto& m=g.book.bench;
    g.crew[0].pos={13.5f,5.2f,3.0f};
    auto press=[&](int n){g.tick(0,{.machine=n},.02f);};
    report="pattern and one-time choice";
    press(3);if(!m.salvage||m.blueprints) return false;
    press(4);press(4);
    if(g.book.parts!=8||m.salvage||m.blueprints) return false;
    g=Voyage{};g.crew[0].pos={13.5f,5.2f,3.0f};
    press(2);press(3);press(4);
    if(m.blueprints!=1||g.book.parts!=2||m.salvage) return false;
    ++m.salvage;press(4);
    if(m.slots!=2||m.salvage) return false;
    report="two queued runs";
    g.book.parts=4;press(1);press(1);
    if(!g.book.running||m.queued!=1||g.book.parts!=2) return false;
    g.advance(48);g.advance(48);
    if(g.book.common!=4||g.book.parts||g.book.running||m.queued) return false;
    report="two slots and free removal";
    press(5);press(6);
    if(!m.fitted(0,3)||m.fit(0,2)||m.remove(0,1,false)) return false;
    g.book.worked=g.book.settled=true;
    press(5);press(6);
    if(m.fitted(0,1)||m.fitted(0,3)||g.book.cash!=8) return false;
    report="pattern, scrap or learn, second slot, queue x2, free removal";
    return true;
}
}
