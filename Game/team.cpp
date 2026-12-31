#include "voyage.hpp"
#include <bit>

namespace ek {
int Council::winner(unsigned present) const {
    std::array<int,3> counts{};
    int best=0;
    for(int i=0;i<4;i++) if((present&(1<<i))&&votes[i]>=0&&votes[i]<3)
        best=std::max(best,++counts[votes[i]]);
    for(int i=0;i<4;i++) if((present&(1<<i))&&votes[i]>=0&&votes[i]<3&&
        counts[votes[i]]==best) return votes[i];
    return 0;
}
void Council::apply(unsigned present,int seat,const Controls& c,Ledger& b) {
    const unsigned bit=1u<<seat;
    if(!(bit&present)||c.day!=b.day) return;
    if(c.pause>=0) pause=c.pause ? (pause|bit):(pause&~bit);
    if(b.failure||(b.worked&&!b.final_vote())) return;
    auto allowed=b.final_vote()?b.routes():b.port==1?6u:7u;
    if(!allowed) return;
    for(auto& vote:votes) if(vote<0||vote>=3||!(allowed&(1u<<vote))) vote=std::countr_zero(allowed);
    if(c.ready==0) ready&=~bit;
    if(!(ready&bit) && c.ballot>=0 && c.ballot<3 && (allowed&(1u<<c.ballot))) votes[seat]=c.ballot;
    if(c.ready==1) ready|=bit;
    b.assignedBuyer=winner(present);
}
bool vote_check(std::string& report) {
    Council c;
    Ledger b;
    report="tie";
    c.votes={2,1,1,2};
    if(c.winner(15)!=2) return false;
    c.votes={-1,2,1,-1};
    if(c.winner(15)!=2) return false;
    c.votes={0,1,1,1};
    if(c.winner(15)!=1) return false;
    for(int i=0;i<4;i++) c.apply(15,i,{.day=1,.ready=1,.pause=1},b);
    if(!c.approved(15)||!c.paused(15)) return false;
    c.apply(15,1,{.day=1,.ballot=2},b);
    if(c.votes[1]!=1) return false;
    c.apply(15,1,{.day=1,.ballot=2,.ready=0,.pause=0},b);
    if(c.votes[1]!=2||c.approved(15)||c.paused(15)) return false;
    report="majority, tied seats, absent ballot, ready lock and unanimous pause";
    return true;
}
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
