#include "voyage.hpp"
#include <bit>

namespace ek {
int controller(int worker,unsigned present) {
    if(worker<0||worker>=4 || !(present&1)) return -1;
    if(present&(1u<<worker)) return worker;
    unsigned vacantBefore=std::popcount((~present)&((1u<<worker)-1));
    unsigned rank=vacantBefore%std::popcount(present&15u);
    for(int i=0;i<4;i++) if((present&(1u<<i))&&rank--==0) return i;
    return -1;
}
unsigned assigned_to(int seat,unsigned present) {
    unsigned allowed=0;
    for(int i=0;i<4;i++) if(controller(i,present)==seat) allowed|=1u<<i;
    return allowed;
}
bool assignment_check(std::string& report) {
    report="ownership on sparse seat masks";
    for(unsigned mask=1;mask<16;mask+=2) {
        unsigned covered=0;
        int n=std::popcount(mask);
        for(int seat=0;seat<4;seat++) {
            auto bits=assigned_to(seat,mask);
            if(covered&bits) return false;
            covered|=bits;
            int expected=n==1?4:n==2?2:n==3&&seat==0?2:1;
            if(std::popcount(bits)!=((mask&(1u<<seat))?expected:0)) return false;
        }
        if(covered!=15) return false;
        Voyage w;
        w.online=mask;
        const auto jobs=w.book.jobs;
        for(int i=0;i<4;i++) {
            int owner=controller(i,mask);
            w.tick((owner+1)%4,{.duty=i,.day=1},0);
            if(w.book.jobs[i]!=jobs[i]) return false;
            w.tick(owner,{.duty=i,.day=1},0);
            if(w.book.jobs[i]==jobs[i]) return false;
        }
        auto before=w.book.jobs;
        w.online=1;
        for(int i=0;i<4;i++) if(controller(i,w.online)!=0||before[i]!=w.book.jobs[i]) return false;
        Ledger rent; rent.worked=true; rent.settle();
        if(rent.cash!=1) return false;
    }
    report="all 8 seat combinations; no duplicate/abandoned shift or unauthorized switch";
    return true;
}
}
