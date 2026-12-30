#include "economy.hpp"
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
    if(buyer<0||buyer>=3) return o;
    o.pay=bids[(day-1)%7][buyer]+(day-1)/7*3;
    if(buyer==0) o.defense=2;
    if(buyer==1) {o.heat=2; o.nextWave=1;}
    if(buyer==2) {o.parts=2; o.nextCatch=1;}
    if(day>=4 && (day+buyer)%3==0) {o.tier=2; o.pay+=9;}
    return o;
}
bool Ledger::ship(int buyer) {
    if(!worked||ordered!=-1||buyer<0||buyer>2) return false;
    auto o=quote(buyer);
    int& stock=o.tier==1?common:refined;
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
