#include "render.hpp"
#include "settings.hpp"
#include "trace.hpp"
#include <algorithm>

namespace ek {
void ledger_ui(Font ui,const Voyage& g,int selected,bool host) {
    const auto& b=g.book;
    Color ivory{234,231,213,255},gold{255,179,79,255}, muted{164,188,190,255};
    auto write=[&](const char* s,int x,int y,int size,Color c){
        DrawTextEx(ui,prefs.hint(s).c_str(),{float(x),float(y)},float(size),1,c);
    };
    DrawRectangle(0,0,1280,720,{3,10,14,176});
    DrawRectangle(78,45,1124,630,{13,27,32,252});
    DrawRectangle(78,45,1124,5,gold);
    write(TextFormat("%s  /  第 %02d 天",b.port==1?"孤岛":b.port==2?"病船":"七号泊位",b.day),116,76,29,ivory);
    write(TextFormat("今夜潮汐 %d    堤防 %d/9    风声 %d/4",b.swell(),b.wall,b.heat),695,82,22,gold);
    if(b.failure&&!b.settled) {
        const bool debt=b.failure==1;
        write("开工前停业",117,159,22,gold);
        write(debt?"船队收回赊款，作坊破产":"停电委托结束，海堤失守",117,213,32,ivory);
        if(debt&&b.day>1){
            int last=b.receipts[b.day-2].cash;
            write(TextFormat("昨夜余款 %d 币    今早还款 %d 币    现欠 %d 币",last,last-b.cash,-b.cash),
                  117,302,22,ivory);
            write("可在前一天增加门市收入，或少用废件，避免自动赊购。",117,375,20,muted);
        }else{
            write(TextFormat("堤防 %d / 9    余款 %d 币",b.wall,b.cash),117,302,22,ivory);
            write("重试时优先保住订单，或在多人任务中搜救沉船右舷。",117,375,20,muted);
        }
        write("今日还未开工，未扣租金。按 TAB 可查看此前的收支。",117,474,20,muted);
        write(host?TextFormat("R  从第 %d 天重试",b.retry_boundary()+1):"等待房主重试",117,609,21,gold);
        return;
    }
    if(b.final_vote()) {
        const char* endings[]={"守港人","独立船厂","影子商会"};
        const char* goal[]={"将母机并入公共电网","用吊机将作坊改成拖船","以账簿换取秘密航线"};
        write("浮城即将分离，选择最后一班潮水的去向",117,146,21,gold);
        for(int i=0;i<3;i++){
            bool open=b.routes()&(1u<<i);
            int y=210+i*100;
            DrawRectangle(117,y,1040,81,i==selected?Color{51,72,66,255}:Color{24,44,51,255});
            write(TextFormat("%d    %s",i+1,endings[i]),137,y+26,22,open?ivory:muted);
            write(goal[i],409,y+27,20,muted);
            std::string votes;
            for(int k=0;k<4;k++) if((g.online&(1u<<k))&&g.council.votes[k]==i)
                votes+="P"+std::to_string(k+1)+(g.council.ready&(1u<<k)?"+ ":" ");
            write(open?votes.c_str():"未解锁",888,y+26,19,open?gold:muted);
        }
        write(g.online==1?"1-3 选择    ENTER 开始终局任务":
            TextFormat("1-3 投票    %s 准备    全员准备后房主按 ENTER",prefs.ready_label()),116,555,21,ivory);
        return;
    }
    write(TextFormat("港币 %d    废件 %d    %s %d    二级货 %d    工人 %d    %s %d",
        b.cash,b.parts,b.port==2?"维修件":"一级货",b.common,b.refined,b.workers,b.improved?"改装机":"旧机器",b.machines),117,135,20,muted);
    if(b.warehouse==2) write(TextFormat("常客 %s    L 备用仓 %d/2",buyer_name(b.regular),b.locker),
        848,135,17,gold);
    static const char* buyers[]={"巡堤队","夜航商","拆船社"};
    auto old=trace(b,returned_on(b,b.day));
    const auto f=b.forecast();
    const auto outcome=b.preview(selected);
    for(int i=0;i<3;i++){
        auto o=b.quote(i);
        int x=116+354*i;
        bool on=i==selected;
        DrawRectangle(x,192,337,168,on?Color{54,64,60,255}:Color{25,45,52,255});
        DrawRectangle(x,192,337,3,on?gold:muted);
        if(!o.amount) {write("孤岛没有巡堤队",x+26,243,21,muted);continue;}
        write(TextFormat("%d   %s",i+1,buyers[i]),x+19,212,23,on?gold:ivory);
        if(g.online!=1) {
            std::string marks;
            for(int seat=0;seat<4;++seat) if((g.online&(1u<<seat))&&g.council.votes[seat]==i)
                marks+="P"+std::to_string(seat+1)+((g.council.ready&(1u<<seat))?"+ ":"  ");
            write(marks.c_str(),x+158,216,14,muted);
        }
        write(TextFormat("%d 箱%s",o.amount,o.tier==3?"维修件":o.tier==1?"一级货":"二级货"),x+19,263,19,ivory);
        write(TextFormat("%d 币",o.pay),x+225,256,26,gold);
        const auto night=i==selected?outcome:b.preview(i);
        const auto& receipt=night.receipt;
        const bool deliver=receipt.buyer==i;
        const int wall=deliver?night.defense:o.defense, heat=deliver?night.heat:o.heat;
        const char* effect=i==0?
            (o.heat?TextFormat("堤防 %+d   风声 %+d",wall,heat):wall?TextFormat("堤防 %+d",wall):"堤防已满"):
            i==1?(b.day==21?TextFormat("风声 %+d",heat):TextFormat("风声 %+d   次夜潮汐 +%d",heat,o.nextWave)):
            b.day==21?TextFormat("废件 +%d",o.parts):
            TextFormat("废件共 %d 份   明日打捞 +%d",o.parts,o.nextCatch);
        write(effect,x+19,295,18,muted);
        if(b.settled) write(b.ordered==i?"已交货":"未成交",x+19,327,17,b.ordered==i?gold:muted);
        else if(receipt.day&&!deliver)
            write(TextFormat("缺 %d 箱，无法成交",o.amount-(o.tier==2?f.refined:f.common)),x+19,327,17,gold);
        else if(old.code) {
            Offer bonus;
            apply_return(bonus,old.buyer,i);
            const char* detail=i==2?TextFormat("其中旧箱奖励 %d 份",bonus.parts):
                i==1?TextFormat("已含旧箱加价 %d 币",bonus.pay):
                bonus.heat?(heat==bonus.heat?"已计入降风声":"风声最低为 0"):
                wall==o.defense?"已计入旧灯加固":"堤防上限为 9";
            write(TextFormat("%s    %s",choice(old.buyer,i),detail),x+19,327,16,gold);
        }
        else if(receipt.day) write(TextFormat("夜末 %d 币   堤防 %d   %s",receipt.cash,receipt.wall,
            receipt.inspection?"临检":""),x+19,327,17,receipt.inspection||on?gold:ivory);
    }
    auto o=b.quote(selected);
    int gap=o.amount-(o.tier==2?f.refined:f.common);
    static const char* staff[]={"领班","铜铃","飞鱼","灯芯"};
    static const char* duties[]={"打捞","开机","门市","补堤","精制","改装"};
    for(int i=0;i<4;i++) {
        int x=117+i*265;
        bool fixed=(b.completed&(1<<i));
        DrawRectangle(x,384,247,63,{28,46,51,255});
        write(TextFormat("P%d %s %s",controller(i,g.online)+1,fixed?"已派":TextFormat("F%d",i+1),staff[i]),
              x+10,391,16,muted);
        write(g.status(i),x+12,417,15,g.stalled[i]>1?gold:muted);
        write(duties[int(b.jobs[i])],x+160,403,21,fixed?muted:ivory);
    }
    if(b.settled) {
        write(TextFormat("收工    租金 -7    浪潮 -%d    %s",b.swell(),
            b.inspected?"临检：扣 12 币、堤防 -1、风声归零":"未触发临检"),116,470,20,ivory);
        write(b.ordered>=0?TextFormat("已交付：%s   +%d 币    批号 %05d   M 查看本单%s",
              buyers[b.ordered],b.receipts[b.day-1].paid,trace(b,b.day).code,
              old.code?TextFormat("    港图内 TAB 对照旧箱 %05d",old.code):""):
              old.code?TextFormat("今日缺货，库存及门市收入已保留    M 查看旧箱 %05d",old.code):
              "今日缺货，库存及门市收入已保留",116,517,19,muted);
        write(TextFormat("夜末余款 %d 币    堤防 %d    风声 %d",b.cash,b.wall,b.heat),116,557,19,ivory);
        const char* loss[]={"","现金不足，作坊破产","堤防失守","余款不足 60 币，未能续租","未满足拔锚条件，按 K 查原因"};
        write(b.failure?TextFormat("%s    /    %s",loss[std::clamp(b.failure,0,4)],
            host?"R  本周重试":"等待房主重开"):host?
            (b.day==7?"续租成功    N  进入第二周":"N  进入次日    B  合上账本"):"等待房主换日",116,609,19,gold);
        return;
    }
    const char* problem=nullptr;
    switch(f.issue) {
        case Issue::Parts: problem=TextFormat("缺少 %d 份废件，请增加打捞",f.shortage); break;
        case Issue::Cash: problem=TextFormat("开工前还缺 %d 港币才能改装",f.shortage); break;
        case Issue::Common: problem=TextFormat("精制还缺 %d 箱一级货",f.shortage); break;
        case Issue::Busy: problem="生产机尚未完成，请检查供电"; break;
        case Issue::None: break;
        default: problem="工位不可用，请调整排班";
    }
    if(b.day==14&&!b.expanded())
        problem=host?"尚未扩建：按 Y 进入市场，完成设备、车间和吊机分配。资金不足可按 R 从第八天重试。":
            "尚未扩建：请房主按 Y 进入市场，完成设备、车间和吊机分配。";
    write(problem?problem:TextFormat("工后    港币 %d    废件 %d    %s %d    二级货 %d    堤防 %d    风声 %d",
        f.cash,f.parts,b.port==2?"维修件":"一级货",f.common,f.refined,f.wall,f.heat),116,473,19,problem?gold:ivory);
    if(f.borrowed&&b.day<21) write(outcome.receipt.day&&!outcome.failure&&outcome.receipt.cash<4?
        "明早还 4 币，将破产":"赊购六份，明日还 4 币",879,473,17,gold);
    else if(f.automated) write("机械臂代产一批",879,473,17,gold);
    if(!problem&&outcome.receipt.day) {
        const auto& r=outcome.receipt;
        const char* loss[]={"","破产","决堤","续租失败","无拔锚资格"};
        const char* trade=gap>0?"缺货不扣货":buyer_name(r.buyer);
        write(TextFormat("预计夜末    %s    余 %d 币    堤防 %d    风声 %d    租金 -7    %s    %s",
            trade,r.cash,r.wall,r.heat,r.inspection?"临检 -12 币、堤防 -1":"未触发临检",
            loss[std::clamp(outcome.failure,0,4)]),116,517,18,
            outcome.failure||r.inspection?Color{255,146,118,255}:Color{125,218,194,255});
    }
    if(old.code) {
        write(TextFormat("旧箱 %05d  /  %s    %s    报价已含回流奖励    M 看港图",old.code,buyer_name(old.buyer),
            clue(old.buyer)),116,562,17,gold);
    } else {
        write(b.canRefine?"精制可用：两箱一级换两箱二级":b.pressCount>=2?"明早解锁精制":
             TextFormat("开机 %d / 2，满两次后次日解锁精制",b.pressCount),116,562,17,muted);
        write(b.improved?"改装生效：每次开机产三箱":b.pendingUpgrade?"改装完成，次日起增产":
             "改装需要开工前持有 12 币",654,562,17,muted);
    }
    write(g.online==1?"1 / 2 / 3  买家    F1 - F4  换岗    ENTER  开工交货    B  合上账本":
        host && g.council.approved(g.online)?TextFormat("全员就绪    ENTER 收工    %s 取消准备",prefs.ready_label()):
        TextFormat("1-3 投票    F1-F4 换岗    %s 准备或取消    + 已准备",prefs.ready_label()),116,609,18,gold);
}
}
