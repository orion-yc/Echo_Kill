#include "economy.hpp"
#include "trace.hpp"
#include <algorithm>

namespace ek {
int Ledger::swell() const {
    constexpr int tides[21]={1,2,1,2,2,2,3, 1,2,2,2,3,2,3, 2,2,3,2,3,3,4};
    return tides[std::clamp(day-1,0,20)]+waveBonus;
}
Offer Ledger::quote(int buyer) const {
    // Each column is an actual bid. No random draws on reopening the book.
    constexpr int bids[7][3]={{9,19,12},{14,17,16},{13,22,14},{15,18,19},
                              {12,24,17},{15,21,16},{18,26,21}};
    Offer o;
    if(buyer<0||buyer>=3||(port==1&&buyer==0)) {o.amount=0;return o;}
    o.pay=bids[(day-1)%7][buyer]+(day-1)/7*3;
    if(buyer==0) o.defense=2;
    if(buyer==1) {o.heat=2; o.nextWave=1;}
    if(buyer==2) {o.parts=2; o.nextCatch=1;}
    int returning=returned_on(*this,day);
    if(returning) apply_return(o,receipts[returning-1].buyer,buyer);
    else if(port!=2 && day>=4 && (day+buyer)%3==0) {o.tier=2; o.pay+=9;}
    if(port==2) o.tier=3;
    o.pay+=trade_effects(*this).premium(buyer);
    if(verified && forgery()==buyer) o.pay+=3;
    if(negotiated) o.pay+=2;
    if(day>=8&&buyer==regular) o.pay+=2;
    if(buyer==0&&craneRights==1) o.pay+=3;
    if(buyer==2&&craneRights==2) o.pay+=4;
    return o;
}
bool Ledger::ship(int buyer) {
    if(!worked||settled||ordered!=-1||buyer<0||buyer>2) return false;
    auto o=quote(buyer);
    if(!o.amount)return false;
    int& stock=o.tier==2?refined:common;
    if(stock<o.amount) return false;
    stock-=o.amount;
    cash+=o.pay;
    parts+=o.parts;
    heat=std::max(0,heat+o.heat);
    wall=std::min(9,wall+o.defense);
    nextWave=o.nextWave;
    nextCatch=o.nextCatch;
    ordered=buyer;
    return true;
}

NightPreview Ledger::preview(int buyer) const {
    // Use the actual shift, delivery and night rules on a private copy. Do not
    // award stock, advance the day, or trigger a real inspection on hover.
    if(settled||failure||!quote(buyer).amount)return {};
    Ledger trial=*this;
    if(!trial.worked&&!trial.work())return {};
    int beforeWall=trial.wall,beforeHeat=trial.heat;
    trial.ship(buyer);
    NightPreview result;
    result.defense=trial.wall-beforeWall;
    result.heat=trial.heat-beforeHeat;
    if(!trial.settle())return {};
    result.receipt=trial.receipts[day-1];
    result.failure=trial.failure;
    return result;
}

bool Ledger::settle() {
    if(!worked||settled) return false;
    inspected=heat>=4;
    cash-=7+(inspected?12:0);
    wall=std::max(0,std::min(wall,9)-swell()-(inspected?1:0));
    if(inspected) heat=0;
    settled=true;
    failure=cash<0?1:wall<=0?2:0;
    if(!failure && day==7 && cash<60) failure=3;
    receipts.at(day-1)={day,ordered,ordered<0?0:quote(ordered).pay,cash,parts,common,
                        refined,wall,heat,swell(),inspected,jobs};
    if(day==7 && !failure) renew();
    if(day==21 && !failure && !routes()) failure=4;
    return true;
}
void Ledger::renew(){
    warehouse=2;
    int counts[3]{};
    for(int i=0;i<7;i++) if(receipts[i].buyer>=0) counts[receipts[i].buyer]++;
    regular=-1;
    for(int i=0;i<7;i++){
        int who=receipts[i].buyer;
        if(who>=0 && (regular<0||counts[who]>counts[regular])) regular=who;
    }
}
bool Ledger::transfer(){
    if(failure||warehouse!=2||worked) return false;
    if(locker) {common+=locker;locker=0;return true;}
    if(common<2) return false;
    locker=2;common-=2;return true;
}

bool night_check(std::string& report) {
    report="three first nights";
    int money[]={13,23,16},walls[]={7,5,5};
    for(int i=0;i<3;++i) {
        Ledger b;
        auto f=b.preview(i).receipt;
        if(f.buyer!=i||f.cash!=money[i]||f.wall!=walls[i]||b.cash!=8||b.worked||b.receipts[0].day)return false;
        if(!b.work()||!b.ship(i)||!b.settle()||b.settle()||b.cash!=money[i]||b.wall!=walls[i])
            return false;
        if(!b.dawn()||b.swell()!=(i==1?3:2)||b.salvageBonus!=(i==2?1:0)) return false;
    }
    report="inspection and zero boundaries";
    for(int h:{3,4,5}) for(int balance:{-1,0,1}) {
        Ledger b;
        b.worked=true; b.wall=9; b.heat=h;
        b.cash=balance+7+(h>=4?12:0);
        if(!b.settle()||b.inspected!=(h>=4)||b.heat!=(h>=4?0:h)||
            b.wall!=(h>=4?7:8)||b.cash!=balance||b.failure!=(balance<0?1:0)) return false;
    }
    report="preview inspection, cap and shortage";
    Ledger danger;
    danger.wall=8;danger.heat=3;
    const auto patrol=danger.preview(0),trader=danger.preview(1);
    if(patrol.defense||patrol.receipt.wall!=8||!trader.receipt.inspection||trader.receipt.cash!=11||
       trader.receipt.heat||trader.receipt.wall!=7||danger.heat!=3||danger.wall!=8)return false;
    danger.assign(1,Work::Shop);
    const auto shortage=danger.preview(1).receipt;
    if(shortage.buyer!=-1||shortage.paid||shortage.inspection||shortage.cash!=7)return false;
    report="night 1: 13/7, 23/5, 16/5; preview cap, shortage, inspection; heat=3,4,5 cash=-1,0,1 passed";
    return true;
}

bool week_check(std::string& report) {
    constexpr int bids[]={2,0,2,0,0,2,0};
    constexpr int tides[]={1,2,1,2,2,2,3};
    constexpr int ends[]={0,3,1,2};
    std::string record;
    for(int route=0;route<4;route++) {
        Ledger b;
        for(int d=0;d<7;d++) {
            report="week "+std::to_string(route)+" day "+std::to_string(d+1);
            if(b.day!=d+1||b.swell()!=tides[d]) return false;
            if(route==1 && d>=2) b.assign(1,Work::Shop);
            if(route>=2) for(int i=0;i<4;++i) b.assign(i,route==2?Work::Salvage:Work::Shop);
            if(!b.work()) return false;
            b.ship(route==0?bids[d]:0);
            if(!b.settle()) return false;
            if(b.failure || d==6) break;
            if(!b.dawn()) return false;
        }
        if(b.failure!=ends[route]||(!route && b.cash!=81)) return false;
        record+=" D"+std::to_string(b.day)+":"+std::to_string(b.cash)+"/"+std::to_string(b.wall);
        auto saved=b;
        if(b.dawn()!=(route==0)) return false;
        if(!route) {
            if(b.day!=8||b.regular!=0||b.warehouse!=2||b.wall!=saved.wall||b.cash!=saved.cash||
               b.parts!=saved.parts||b.receipts[0].buyer!=2||trace(b,1).recovery!=3) return false;
            b.common=3;
            if(!b.transfer()||b.locker!=2||b.common!=1||!b.transfer()||b.common!=3) return false;
        } else if (b.warehouse!=1 || b.regular!=-1) return false;
    }
    for(int end:{59,60}) {
        Ledger b;
        b.day=7;b.cash=end+7;b.worked=true;
        if(!b.settle()||b.dawn()!=(end==60)) return false;
    }
    report="renew/short/broke/flood"+record+"; 59/60, D8 stock, regular and split locker checked";
    return true;
}

bool market_check(std::string& report) {
    Ledger base;
    report="new day inventory";
    if(base.cash!=8||base.parts!=2||base.wall!=5||base.swell()!=1||
       base.workers!=4||base.machines!=1||base.ship(0)) return false;
    for(int i=0;i<3;i++) {
        report="contract "+std::to_string(i);
        int prices[]={9,19,12};
        Ledger book;
        book.worked=true;
        book.common=1;
        if(book.ship(i)||book.common!=1||book.cash!=8||book.quote(i).pay!=prices[i]) return false;
        book.common=4;
        if(!book.ship(i)||book.ship((i+1)%3)||book.common!=2||book.cash!=8+prices[i]) return false;
        for(int d=2;d<=7;++d) {
            int prev=book.quote(i).pay;
            book.day=d;
            if(book.quote(i).pay==prev) return false;
        }
    }
    report="3 daily bids x 7 days; short inventory and duplicate sales rejected";
    return true;
}
}
