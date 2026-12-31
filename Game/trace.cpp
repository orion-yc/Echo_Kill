#include "trace.hpp"
#include "settings.hpp"
#include "archive.hpp"
#include "portable.hpp"

namespace ek {
int Ledger::trust() const {
    int goodwill=0;
    for(auto item:inquiries) {
        if(item==Inquiry::Repay) goodwill+=2;
        if(item==Inquiry::Negotiate) ++goodwill;
        if(item==Inquiry::Conceal||item==Inquiry::Accuse) --goodwill;
    }
    return goodwill;
}
int Ledger::passage() const {
    int access=0;
    for(int i=0;i<6;++i) {
        int d=returned_on(*this,4+3*i);
        if(!d) continue;
        if(inquiries[i]==Inquiry::Negotiate) access=1;
        if(inquiries[i]==Inquiry::Accuse && receipts[d-1].buyer==1) access=-1;
    }
    return access;
}
bool Ledger::inquire(Inquiry action) {
    if(worked||settled||!returned_on(*this,day)||action<=Inquiry::None||action>Inquiry::Negotiate) return false;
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

const char* consequence(Inquiry action,int buyer) {
    switch(action) {
    case Inquiry::Investigate: return "证据已入账，能与承运人谈判";
    case Inquiry::Repay: return "赔付 3 币，街坊信任 +2";
    case Inquiry::Conceal: return "扣下旧箱，风声 +1，街坊信任 -1";
    case Inquiry::Accuse: return buyer==1?"错怪救援船，航线关闭":"未经查证的指控，街坊信任 -1";
    case Inquiry::Negotiate: return "证据换来救援航线，街坊信任 +1";
    default: return "尚未决定如何处理";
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
        {"修复旧灯  堤防 +1","追查假章  加价 4 币","拆出灯芯  废件 +2"},
        {"协助调查  风声 -2","归还货箱  加价 8 币","换取线索  废件 +3"},
        {"递交名单  风声 -1","秘密送修  加价 5 币","重开船坞  废件 +4"}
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
        auto action=b.inquiries[(due-4)/3];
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
void map_ui(Font ui,const Ledger& b,int selected){
    const Color gold{249,175,81,255},paper{224,209,172,255},ink{39,45,43,255};
    auto mark=[&](const char* text,int x,int y,int size,Color c){
        DrawTextEx(ui,text,{float(x),float(y)},float(size),1,c);
    };
    DrawRectangle(0,0,1280,720,{3,11,17,197});
    DrawRectangle(65,48,1150,625,{14,32,39,255});
    mark("七号泊位    /    货流港图",103,78,28,gold);
    mark(prefs.hint("左右键  翻看批次       M  合上港图").c_str(),824,84,17,RAYWHITE);
    auto s=trace(b,selected);
    for(int x=102;x<=790;x+=38) DrawLine(x,143,x,614,{37,64,71,255});
    for(int y=143;y<=614;y+=38) DrawLine(102,y,790,y,{37,64,71,255});
    Vector2 berth{210,383};
    Vector2 buyers[]={{482,226},{561,355},{443,508}};
    float r=std::min(GetScreenWidth()/1280.f,GetScreenHeight()/720.f);
    BeginScissorMode(GetScreenWidth()/2-int(538*r),GetScreenHeight()/2-int(217*r),int(689*r),int(472*r));
    for(int i=1;i<6;++i) DrawCircleLines(210,383,54.f*i,{47,76,84,255});
    EndScissorMode();
    for(int i=0;i<3;++i){
        auto q=buyers[i];
        Color c=i==s.buyer?gold:Color{136,161,163,255};
        if(i==s.buyer) {
            DrawLineEx(berth,q,3,c);
            DrawCircleLines(int(q.x),int(q.y),20,c);
        }
        DrawCircleV(q,9,c);
        mark(buyer_name(i),int(q.x)+26,int(q.y)-11,19,c);
    }
    DrawCircleV(berth,13,gold);
    mark("七号泊位",161,412,20,RAYWHITE);
    if(s.recovery){
        auto q=buyers[s.buyer];
        DrawLineEx(q,{716,457},2.5f,{102,192,185,255});
        DrawCircle(716,457,9,RAYWHITE);
        mark(site_name(s.recovery),654,481,17,RAYWHITE);
        auto item=b.inquiries[(s.sourceDay-1)/3];
        mark(consequence(item,s.buyer),104,568,17,gold);
        const bool can=!b.worked && selected==returned_on(b,b.day);
        if(can&&item==Inquiry::None)
            mark("房主选择    I 追查    V 赔付 3 币    Z 隐瞒    X 指控",104,629,18,gold);
        else if(can&&item==Inquiry::Investigate) mark("T  用证据谈判",104,629,19,gold);
        else mark(clue(s.buyer),104,629,17,gold);
    }
    mark(TextFormat("街坊信任 %d    /    救援航线：%s",b.trust(),b.passage()==1?"通行":b.passage()<0?"关闭":"未核实"),
        809,628,16,gold);
    DrawRectangle(820,150,354,447,paper);
    DrawCircle(997,169,8,ink);
    mark("港务处    /    出货联",856,204,21,ink);
    DrawLine(856,248,1135,248,ink);
    if (!s.code) {
        mark("尚无成交记录",856,300,22,ink);
        return;
    }
    mark(TextFormat("NO. %05d",s.code),854,265,36,ink);
    mark(TextFormat("出货日   第 %02d 天",s.sourceDay),856,325,19,ink);
    mark(TextFormat("原买家   %s",buyer_name(s.buyer)),856,367,19,ink);
    mark(TextFormat("货物     2 箱%s",s.tier==3?"维修件":s.tier==1?"一级货":"二级货"),856,410,19,ink);
    mark(TextFormat("转手     %s",handoff_name(s.handoff)),856,453,19,ink);
    mark(TextFormat("回收     %s",site_name(s.recovery)),856,496,19,ink);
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
    }
    report="D4: 3 origins x 3 dates and no-sale routes passed";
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
    report="4 dispositions persist; unverified accusation closes convoy; traced route +2";
    return true;
}
}
