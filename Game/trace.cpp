#include "trace.hpp"
#include "settings.hpp"
#include "archive.hpp"
#include "portable.hpp"
#include "voyage.hpp"
#include <algorithm>

namespace ek {
int TradeEffects::premium(int buyer) const {
    return buyer==0?std::clamp(trust,-2,3):buyer==1?passage*2:0;
}
// Reconstruct the prices as they stood when this case closed. A later
// negotiation may reopen the route; it must not rewrite an older record.
TradeEffects trade_effects(const Ledger& b,int through) {
    TradeEffects state;
    for(int i=0;i<int(b.inquiries.size())&&4+3*i<=through;++i) {
        int d=returned_on(b,4+3*i);
        if(!d) continue;
        switch(b.inquiries[i]){
        case Inquiry::Repay: state.trust+=2; break;
        case Inquiry::Negotiate: ++state.trust; state.passage=1; break;
        case Inquiry::Accuse:
            if(b.receipts[d-1].buyer==1) state.passage=-1;
            --state.trust; break;
        case Inquiry::Conceal: --state.trust; break;
        default: break;
        }
    }
    return state;
}
int Ledger::trust() const {return trade_effects(*this).trust;}
int Ledger::passage() const {return trade_effects(*this).passage;}
bool Ledger::inquire(Inquiry action) {
    if(failure||worked||settled||!returned_on(*this,day)||action<=Inquiry::None||action>Inquiry::Negotiate) return false;
    auto& current=inquiries[(day-4)/3];
    if(action==Inquiry::Negotiate) {
        if(current!=Inquiry::Investigate) return false;
    } else if(current!=Inquiry::None) return false;
    if(action==Inquiry::Repay) {
        if(cash<3) return false;
        cash-=3;
    } else if(action==Inquiry::Conceal) {
        heat++;
    }
    current=action;
    return true;
}

const char* inquiry_name(Inquiry action) {
    switch(action){
    case Inquiry::Investigate: return "追查";
    case Inquiry::Repay: return "赔付";
    case Inquiry::Conceal: return "隐瞒";
    case Inquiry::Accuse: return "指控";
    case Inquiry::Negotiate: return "凭证谈判";
    default: return "未处置";
    }
}
const char* consequence(Inquiry action,int buyer) {
    switch(action) {
    case Inquiry::Investigate: return "已查明承运人，证据留在出货联";
    case Inquiry::Repay: return "赔付 3 币，街坊信任 +2";
    case Inquiry::Conceal: return "扣下旧箱，风声 +1，街坊信任 -1";
    case Inquiry::Accuse: return buyer==1?"错怪救援船，航线关闭，街坊信任 -1":"未经查证的指控，街坊信任 -1";
    case Inquiry::Negotiate: return "证据换来救援航线，街坊信任 +1";
    default: return "没有处置记录";
    }
}
int returned_on(const Ledger& b,int date) {
    if(date<4||date>21||date>b.day||(date-1)%3) return 0;
    for(int from=date-3;from<date;from++) {
        const auto& r=b.receipts[from-1];
        if(r.day==from && r.buyer>=0) return from;
    }
    return 0;
}
const char* clue(int buyer) {
    if(buyer==0) return "封条还在，堤灯站却已停用三年。";
    if(buyer==1) return "受劫救生艇底，压着一张未署名的船票。";
    return "旧城拆船场的货箱，仍有新鲜的焊痕。";
}
const char* choice(int source,int buyer) {
    static const char* labels[3][3]={
        {"修复旧灯","追查假章","拆出灯芯"},
        {"协助调查","归还货箱","换取线索"},
        {"递交名单","秘密送修","重开船坞"}
    };
    return source>=0&&source<=2&&buyer>=0&&buyer<=2?labels[source][buyer]:"";
}
void apply_return(Offer& o,int source,int buyer) {
    if(source<0||source>2||buyer<0||buyer>2) return;
    constexpr int money[]={4,8,5}, scrap[]={2,3,4};
    if(buyer==0) {
        if(!source) ++o.defense;
        else o.heat-=source==1?2:1;
    } else if(buyer==1) o.pay+=money[source];
    else o.parts+=scrap[source];
}
Shipment trace(const Ledger& b,int day) {
    if(day<1||day>21||day>b.day) return {};
    auto& r=b.receipts[day-1];
    if(r.day!=day || r.buyer<0 || r.buyer>=3) return {};
    Shipment batch;
    batch.sourceDay=day;
    batch.code=70000+day*10+r.buyer+1;
    batch.buyer=r.buyer;
    batch.tier=b.port==2?3:day>=4 && !returned_on(b,day) && (day+r.buyer)%3==0 ? 2:1;
    int due=4+3*((day-1)/3);
    if(returned_on(b,due)==day) {
        batch.recovery=r.buyer+1;
        batch.recoveryDay=due;
        batch.before=trade_effects(b,due-1);
        batch.after=trade_effects(b,due);
        auto action=batch.action=b.inquiries[(due-4)/3];
        if(action==Inquiry::Investigate||action==Inquiry::Negotiate||
           (action==Inquiry::Accuse&&r.buyer==1)) batch.handoff=r.buyer+1;
    }
    return batch;
}
const char* buyer_name(int id) {
    static const char* names[]={"巡堤队","夜航商","拆船社"};
    return id>=0&&id<3 ? names[id]:"未成交";
}
const char* site_name(int id) {
    static const char* sites[]={"尚未回收","废弃堤灯站","受劫救生艇","旧城拆船场"};
    return id>=0&&id<=3 ? sites[id]:"地点不明";
}
const char* handoff_name(int id) {
    static const char* names[]={"未知转手","守夜人","救援船","旧城维修班"};
    return id>=1&&id<=3?names[id]:names[0];
}
int next_record(const Ledger& b,int day,int direction){
    for(int i=0;i<b.day;++i) {
        if(day==0) day=direction>0?1:b.day;
        else day=(day-1+b.day+direction)%b.day+1;
        if(trace(b,day).code) return day;
    }
    return 0;
}
int chart_record(const Ledger& b,bool fromLedger) {
    if(fromLedger&&b.settled&&trace(b,b.day).code)return b.day;
    if(int origin=returned_on(b,b.day))return origin;
    return next_record(b,0,-1);
}
int paired_record(const Ledger& b,int selected) {
    if(!b.settled||!trace(b,b.day).code)return 0;
    int old=returned_on(b,b.day);
    if(!old)return 0;
    return selected==old?b.day:selected==b.day?old:0;
}
void map_ui(Font ui,const Ledger& b,int selected,bool host,bool paused){
    const Color gold{249,175,81,255},paper{224,209,172,255},ink{39,45,43,255};
    const Color teal{115,220,201,255},red{255,147,125,255},muted{161,189,192,255};
    auto mark=[&](const char* text,int x,int y,int size,Color c){
        DrawTextEx(ui,text,{float(x),float(y)},float(size),1,c);
    };
    DrawRectangle(0,0,1280,720,{3,11,17,197});
    DrawRectangle(65,48,1150,625,{14,32,39,255});
    mark("七号泊位    /    货流港图",103,78,28,gold);
    mark(prefs.hint("左右键  翻看批次       M  合上港图").c_str(),786,84,17,RAYWHITE);
    auto s=trace(b,selected);
    if(int other=paired_record(b,selected)) {
        auto link=trace(b,other);
        mark(TextFormat("TAB    %s %05d    /    %s",other==b.day?"本日交货":"回流旧箱",
            link.code,buyer_name(link.buyer)),104,624,18,gold);
    }
    auto now=trade_effects(b);
    for(int x=102;x<=790;x+=38) DrawLine(x,143,x,449,{37,64,71,255});
    for(int y=143;y<=449;y+=38) DrawLine(102,y,790,y,{37,64,71,255});
    Vector2 berth{194,291};
    Vector2 buyers[]={{382,202},{397,291},{382,380}};
    float r=std::min(GetScreenWidth()/1280.f,GetScreenHeight()/720.f);
    BeginScissorMode(GetScreenWidth()/2-int(538*r),GetScreenHeight()/2-int(217*r),int(689*r),int(306*r));
    for(int i=1;i<6;++i) DrawCircleLines(194,291,51.f*i,{47,76,84,255});
    EndScissorMode();
    if(s.recovery){
        const auto from=buyers[s.buyer];
        Vector2 via{558,from.y}, site{699,from.y};
        if(s.handoff){
            DrawLineEx(from,site,2.5f,teal);
            DrawRectangle(551,int(via.y)-7,14,14,teal);
        } else {
            for(int x=int(from.x)+18;x<692;x+=16) DrawLine(x,int(from.y),x+8,int(from.y),muted);
            DrawCircleLines(558,int(via.y),8,muted);
        }
        mark(handoff_name(s.handoff),513,int(via.y)+16,17,s.handoff?teal:muted);
        DrawCircleV(site,8,teal);
        DrawCircleLines(699,int(site.y),15,teal);
        mark(site_name(s.recovery),650,int(site.y)-43,18,teal);
        mark(TextFormat("第 %02d 天寻回",s.recoveryDay),648,int(site.y)+17,17,teal);
    }
    for(int i=0;i<3;++i){
        auto q=buyers[i];
        Color c=i==s.buyer?gold:Color{136,161,163,255};
        if(i==s.buyer) {
            DrawLineEx(berth,q,3,c);
            DrawCircleLines(int(q.x),int(q.y),20,c);
        }
        DrawCircleV(q,9,c);
        mark(buyer_name(i),int(q.x)-31,int(q.y)-48,17,c);
    }
    DrawCircleV(berth,13,gold);
    mark("七号泊位",147,319,20,RAYWHITE);
    if(now.passage){
        auto tone=now.passage<0?red:teal;
        DrawRectangle(114,401,262,37,{13,32,39,245});
        DrawRectangle(114,401,3,37,tone);
        mark(TextFormat("今日  %s",now.passage<0?"救援停航，可凭证重开":"救援通行，独玩可搜救"),126,411,16,tone);
    }
    DrawRectangle(102,461,688,136,{21,47,54,255});
    if(s.recovery){
        const bool open=!b.failure&&!b.worked&&s.recoveryDay==b.day;
        mark(TextFormat("第 %02d 天  /  %s",s.recoveryDay,clue(s.buyer)),119,475,18,RAYWHITE);
        mark(TextFormat("%s    %s",inquiry_name(s.action),consequence(s.action,s.buyer)),119,512,18,
             s.action==Inquiry::Accuse?red:gold);
        const int patrol=s.after.premium(0)-s.before.premium(0);
        const int trader=s.after.premium(1)-s.before.premium(1);
        auto effects=b.port==1?TextFormat("本次调价    夜航商 %+d 币",trader):
            TextFormat("本次调价    巡堤队 %+d 币    夜航商 %+d 币",patrol,trader);
        mark(effects,119,554,17,teal);
        if(open&&(s.action==Inquiry::None||s.action==Inquiry::Investigate))
            mark(paused?"表决暂停中，恢复后可处置":!host?"等待房主处置旧箱":
                s.action==Inquiry::Investigate?"T  拿出转手证据，与承运人谈判":
                b.cash<3?"I 追查    V 赔付（缺钱）    Z 隐瞒    X 指控":
                "I 追查    V 赔付 3 币    Z 隐瞒    X 指控",104,624,18,gold);
    } else {
        mark(s.code?"这批货尚未回流，转手人未知。":"交出第一单后，在这里查看出货联。",119,490,19,RAYWHITE);
        mark("每三天最多寻回一批旧箱。虚线表示还有待查的转手。",119,539,17,muted);
    }
    mark(TextFormat("第 %02d 天现况    信任 %+d    救援航线%s",b.day,now.trust,now.passage==1?"通行":now.passage<0?"关闭":"未核实"),
        820,607,16,now.passage<0?red:gold);
    mark(b.port==1?TextFormat("现价影响    夜航商 %+d",now.premium(1)):
        TextFormat("现价影响    巡堤队 %+d    夜航商 %+d",now.premium(0),now.premium(1)),820,635,16,teal);
    DrawRectangle(820,150,354,447,paper);
    DrawCircle(997,169,8,ink);
    mark("港务处    /    出货联",856,193,21,ink);
    DrawLine(856,231,1135,231,ink);
    if (!s.code) {
        mark("尚无成交记录",856,300,22,ink);
        return;
    }
    mark(TextFormat("NO. %05d",s.code),854,242,34,ink);
    mark(TextFormat("出货日   第 %02d 天",s.sourceDay),856,298,19,ink);
    mark(TextFormat("原买家   %s",buyer_name(s.buyer)),856,336,19,ink);
    mark(TextFormat("货物     2 箱%s",s.tier==3?"维修件":s.tier==1?"一级货":"二级货"),856,374,19,ink);
    mark(TextFormat("实收     %d 港币",b.receipts[s.sourceDay-1].paid),856,412,19,ink);
    mark(TextFormat("转手     %s",handoff_name(s.handoff)),856,450,19,ink);
    mark(TextFormat("回收     %s",site_name(s.recovery)),856,488,19,ink);
    for(int x=860;x<1132;x+=6) DrawRectangle(x,547,1+(s.code+x)%4,24,ink);
}
bool trace_check(std::string& report){
    Ledger b;
    if(trace(b,1).code||next_record(b,1,1)) return false;
    for(int i=0;i<3;++i) {
        if(!b.work() || !b.ship(i==0?2:i-1)||!b.settle()||!b.dawn()) return false;
    }
    const auto first=trace(b,1), second=trace(b,2);
    if(first.code!=70013||first.buyer!=2||second.code!=70021||second.buyer!=0||
        second.recovery||second.handoff||next_record(b,0,-1)!=3||next_record(b,3,1)!=1) return false;
    report="3 distinct consignments, no invented handoffs, page wrap passed";
    return true;
}

bool return_check(std::string& report) {
    report="first successful batch in three days";
    for(int first:{0,1,2,3}) for(int source=0;source<3;++source) {
        Ledger b;
        for(int d=1;d<=3;++d) {
            b.assign(1,first && d>=first ? Work::Press:Work::Shop);
            if(b.parts<1) b.assign(3,Work::Salvage);
            if(!b.work()) return false;
            if(first && d>=first && !b.ship(d==first?source:0)) return false;
            if(!b.settle() || returned_on(b,d) || trace(b,first).recovery) return false;
            if(!b.dawn()) return false;
        }
        if(returned_on(b,4)!=first||trace(b,first).recovery!=(first?source+1:0)) return false;
        for(int d=first+1;d<=3;d++) if(trace(b,d).recovery) return false;
        // A missed order must not replace a real return with an empty slip.
        if(!b.assign(1,Work::Shop)||!b.work()||b.ship(0)||!b.settle()||
           chart_record(b,true)!=first||paired_record(b,first))return false;
    }
    report="D4: 3 origins x 3 dates and no-sale routes passed; no phantom slip on shortage";
    return true;
}
bool bonus_check(std::string& report) {
    auto dir=init_storage(true)/"Branches";
    for(int src=0;src<3;++src) {
        Ledger seed;
        auto original=dir/("source-"+std::to_string(src));
        fs::create_directories(original);
        report="prepare branch";
        for(int i=0;i<3;i++) {
            if(i) seed.assign(2,Work::Salvage);
            if(!seed.work()||!seed.ship(i?0:src)||!seed.settle()||seed.failure) return false;
            if(i<2&&!seed.dawn()) return false;
        }
        if(!store_book(original,seed)) return false;
        for(int dest=0;dest<3;dest++) {
            Ledger b;
            if(!restore_book(original,b)||!b.dawn()||!b.work()) return false;
            auto offer=b.quote(dest);
            int cash=b.cash, stock=b.parts;
            if(!b.ship(dest)||b.ship(dest)||b.common!=0) return false;
            if(src==1) {
                int expected[]={15,26,19};
                int heat[]={0,4,2};
                report="night trader -> "+std::to_string(dest);
                if(b.heat!=heat[dest]||offer.pay!=expected[dest]||b.cash!=cash+expected[dest]||
                    b.parts-stock!=(dest==2?5:0)) return false;
            }
            if(!b.settle()||b.receipts[3].paid!=offer.pay) return false;
            auto branch=original/("choice-"+std::to_string(dest));
            fs::create_directories(branch);
            if(!store_book(branch,b)||!restore_book(branch,b)||b.ship(dest)||b.settle()) return false;
        }
    }
    report="9 replayed routes, trader -2 heat / +8 cash / +3 parts, one award only";
    return true;
}
bool inquiry_check(std::string& report) {
    report="follow-up consequences";
    Ledger seed;
    for(int i=0;i<3;++i) {
        seed.assign(2,Work::Salvage);
        if(!seed.work()||!seed.ship(i==0?1:0)||!seed.settle()||!seed.dawn()) return false;
    }
    if(seed.inquire(Inquiry::Negotiate)||seed.passage()!=0) return false;
    const int bid=seed.quote(1).pay;
    auto output=init_storage(true)/"Inquiries";
    for(auto action:{Inquiry::Investigate,Inquiry::Accuse,Inquiry::Conceal,Inquiry::Repay}) {
        Ledger b=seed;
        if(!b.inquire(action)||b.inquire(action)) return false;
        if(action==Inquiry::Investigate) {
            if(!trace(b,1).handoff||!b.inquire(Inquiry::Negotiate)||b.quote(1).pay!=bid+2) return false;
        }
        if(action==Inquiry::Accuse && (b.passage()!=-1 || b.quote(1).pay!=bid-2)) return false;
        if(action==Inquiry::Conceal && (b.heat!=seed.heat+1 || trace(b,1).handoff)) return false;
        if(action==Inquiry::Repay && (b.trust()!=2 || b.cash!=seed.cash-3)) return false;
        if(!b.work()||!b.ship(0)||!b.settle()) return false;
        auto target=output/std::to_string(int(action));
        fs::create_directories(target);
        Ledger after;
        if(!store_book(target,b)||!restore_book(target,after)||!after.dawn()||
           after.passage()!=b.passage()||after.trust()!=b.trust()||after.inquire(action)||
           returned_on(after,5)||returned_on(after,6)) return false;
    }
    report="D4 accusation and D7 negotiation must leave distinct histories";
    Ledger sequence=seed;
    if(!sequence.inquire(Inquiry::Accuse))return false;
    for(int buyer:{0,0,2}){
        if(!sequence.work()||!sequence.ship(buyer)||!sequence.settle()||!sequence.dawn())return false;
    }
    if(!sequence.inquire(Inquiry::Investigate)||!sequence.inquire(Inquiry::Negotiate)||
       !sequence.work()||!sequence.ship(0)||!sequence.settle())return false;
    const auto path=output/"Reopened";
    fs::create_directories(path);
    Ledger review;
    if(!store_book(path,sequence)||!restore_book(path,review))return false;
    auto first=trace(review,1),second=trace(review,4);
    if(first.recoveryDay!=4||first.handoff!=2||first.action!=Inquiry::Accuse||
       first.before.premium(1)!=0||first.after.premium(1)!=-2||first.after.premium(0)!=-1||
       second.recoveryDay!=7||second.handoff!=1||second.action!=Inquiry::Negotiate||
       second.before.premium(1)!=-2||second.after.premium(1)!=2||second.after.premium(0)!=0||
       review.passage()!=1||review.trust()!=0||review.quote(1).pay!=32)return false;
    Voyage solo;
    if(!restore_book(output/"4",solo.book)||!solo.tomorrow()||solo.rescue_open())return false;
    if(!restore_book(output/"1",solo.book)||!solo.tomorrow()||!solo.rescue_open())return false;
    solo.crew[0].zone=Zone::Wreck;
    solo.crew[0].pos={2.75f,1.2f,-44.5f};
    int money=solo.book.cash,wall=solo.book.wall;
    for(int i=0;i<2;i++)solo.tick(0,{.use=true},.016f);
    if(!solo.book.rescued||solo.rescue_open()||solo.book.cash!=money+3||
       solo.book.wall!=std::min(9,wall+1))return false;
    solo.book=review;
    if(!solo.tomorrow()||!solo.job.phase)return false;
    solo.decision(1);solo.decision(1);solo.decision(1);solo.file_result();
    if(!solo.rescue_open())return false;
    report="D4 accusation -2 and D7 negotiation +2 restored; solo rescue paid once, reopened on D8";
    return true;
}
}
