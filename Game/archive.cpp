#include "archive.hpp"
#include "portable.hpp"
#include "trace.hpp"
#include "voyage.hpp"
#include <fstream>
#include <chrono>

namespace ek {
bool Profile::load(const fs::path& dir) {
    int style=0,collection=0;
    std::ifstream in(dir/"collection.txt");
    if(!(in>>style>>collection)||style<1||style>3||collection<0||collection>63)return false;
    sign=style;codex=collection;return true;
}
bool Profile::unlock(const fs::path& dir,const Ledger& b) {
    if(b.stage!=3||!b.route) return false;
    int items=b.codex|(1<<(b.route-1));
    if(b.bench.explored) items|=8;
    if(b.mother==3) items|=16;
    if(b.witness) items|=32;
    if(sign==b.route && (codex&items)==items)return true;
    auto tmp=dir/"collection.tmp";
    std::ofstream out(tmp,std::ios::trunc);
    out<<b.route<<' '<<(items|codex)<<'\n';out.close();
    if(!out)return false;
    std::error_code err;
    fs::rename(tmp,dir/"collection.txt",err);
    if(err)return false;
    sign=b.route;codex|=items;
    return true;
}
bool Profile::start(Voyage& g,int port) const {
    if(port<0||port>2||(port&&!sign))return false;
    auto mask=g.online;
    g=Voyage{};g.online=mask;
    auto& b=g.book;
    b.sign=sign;b.codex=codex;b.port=port;
    if(port==1){b.assignedBuyer=1;g.council.votes.fill(1);}
    return true;
}
bool Ledger::matches_start(const Ledger& prior) const {
    const int boundary=retry_boundary();
    if(!boundary||prior.day!=boundary||prior.port!=port||prior.sign!=sign||prior.codex!=codex||
       !prior.settled||!prior.worked||prior.running||prior.failure)return false;
    for(int i=0;i<boundary;++i)
        if(prior.receipts[i].day!=i+1||prior.receipts[i]!=receipts[i])return false;
    for(int i=0;4+3*i<=boundary;++i)
        if(prior.inquiries[i]!=inquiries[i])return false;
    return true;
}
bool retry_week(Voyage& g,const fs::path& dir){
    auto& b=g.book;
    if(!b.failure&&!(b.day==14&&!b.expanded()&&!b.worked)) return false;
    int week=b.retry_boundary()/7+1;
    if(week==1) {
        Profile start{b.sign,b.codex};
        return start.start(g,b.port);
    }
    Voyage recovered;recovered.online=g.online;
    if(b.weekStart) recovered.book=*b.weekStart;
    else if(!restore_book(dir/("week-"+std::to_string(week)),recovered.book))return false;
    if(!b.matches_start(recovered.book))return false;
    if(!recovered.tomorrow()) return false;
    g=recovered;
    return true;
}
static bool opening_loss(const fs::path& dir,std::string& report) {
    auto credit=[](Voyage& w) {
        w.crew[0].pos={13.5f,5.2f,3.f};
        for(int n:{2,3,11})w.tick(0,{.machine=n},.02f);
        return w.book.bench.fitted(2,1);
    };
    Voyage w;
    auto& b=w.book;
    report="D1 credit";
    if(!credit(w))return false;
    b.jobs.fill(Work::Repair);
    if(!b.work()||b.ship(0)||!b.settle()||b.cash!=1||b.bench.debt!=4||
       !w.tomorrow()||b.failure!=1||b.cash!=-3)return false;
    auto bypass=b;
    for(int i=0;i<4;i++)bypass.assign(i,Work::Shop);
    bool opened=bypass.work();
    if(opened)bypass.settle();
    report="D2 cash=-3, work="+std::to_string(opened)+" final cash="+std::to_string(bypass.cash)+
           " failure="+std::to_string(bypass.failure);
    if(opened||!bypass.failure||bypass.cash!=-3||bypass.receipts[1].day||
       !retry_week(w,dir)||b.day!=1||b.cash!=8)return false;
    report="D2 after repayment with exactly zero coins";
    if(!credit(w))return false;
    b.jobs={Work::Repair,Work::Repair,Work::Repair,Work::Shop};
    if(!b.work()||!b.settle()||b.cash!=4||!w.tomorrow()||b.failure||b.cash||
       !b.assign(0,Work::Salvage)||!b.work())return false;
    w=Voyage{};
    fs::create_directories(dir/"Rush");
    for(int buyer:{2,0,2,0,0,2,0}) {
        report="thin wall day="+std::to_string(b.day)+" wall="+std::to_string(b.wall);
        if(!b.assign(3,Work::Salvage)||!b.work()||!b.ship(buyer)||!b.settle())return false;
        if(b.day==7&&!store_book(dir/"Rush",b))return false;
        if(!w.tomorrow())return false;
    }
    report="D8 wall="+std::to_string(b.wall);
    if(b.wall!=1)return false;
    w.decision(3);w.decision(1);w.decision(2);w.file_result();
    if(b.wall||b.failure!=2||b.work()||!retry_week(w,dir)||w.job.phase!=1||b.wall!=1)return false;
    report="D14 borrowing must not lock the player into a failed D15 start";
    w=Voyage{};
    for(int buyer:{2,0,2,0,0,2,0})
        if(!b.work()||!b.ship(buyer)||!b.settle()||!w.tomorrow())return false;
    w.decision(3);w.decision(3);w.decision(1);w.file_result();
    if(!b.expand(1)||!b.expand(3)||!b.expand(5)||!credit(w))return false;
    for(int repairs:{1,4,2,2,2,3,4}) {
        report="credit day="+std::to_string(b.day)+" parts="+std::to_string(b.parts)+
            " cash="+std::to_string(b.cash)+" wall="+std::to_string(b.wall);
        for(int i=0;i<4;i++)
            if(!b.assign(i,i<repairs?Work::Repair:b.day==8&&i==3?Work::Upgrade:Work::Salvage))return false;
        if(!b.work()||b.ship(0)||!b.settle()||b.failure)return false;
        if(b.day!=14&&!w.tomorrow())return false;
    }
    fs::create_directories(dir);
    report+=" cash="+std::to_string(b.cash)+" debt="+std::to_string(b.bench.debt);
    if(b.cash!=1||b.bench.debt!=4||!store_book(dir,b)||!restore_book(dir,b)||!w.tomorrow()||
       b.day!=15||b.cash!=-3||b.failure!=1||!retry_week(w,dir)||b.day!=8||
       b.cash!=81||b.failure||w.job.phase!=1)return false;
    report="D2 debt -3 locked, 0 continued; D8 wall 0 retry; D14 reload -> D15 debt -3 -> D8 cash=81 PASS";
    return true;
}
bool cycle_check(std::string& report) {
    auto root=init_storage(true);
    auto dir=root/"Cycle";
    fs::create_directories(dir);
    report="unlocks";
    Ledger win;
    Profile profile;
    Voyage w;
    if(profile.start(w,1)||!restore_book(root/"Votes"/"ending-3",win)||
       !profile.unlock(dir,win)) return false;
    Profile reload;
    if(!reload.load(dir)||!reload.start(w,1)||w.book.quote(0).amount||w.book.cash!=8||
       w.book.parts!=2||w.book.common||w.book.mother||w.book.sign!=3||!(w.book.codex&4))return false;
    if(!reload.start(w,2)||w.book.quote(1).tier!=3||!w.book.work()||!w.book.ship(1)) return false;
    report="week retry";
    reload.start(w,0);
    constexpr int bids[]={2,0,2,0,0,2,0};
    Ledger alternate;
    for(int d=1;d<=7;d++) {
        report="week retry fixture, day "+std::to_string(d);
        if(d==7){
            alternate=w.book;
            if(!alternate.assign(3,Work::Salvage)||!alternate.work()||!alternate.ship(bids[6])||
               !alternate.settle()||alternate.failure)return false;
        }
        if(!w.book.work()||!w.book.ship(bids[d-1])||!w.book.settle()||w.book.failure)return false;
        if(d<7&&!w.tomorrow())return false;
    }
    int funds=w.book.cash;
    report="checkpoint write";
    if(!store_book(dir,w.book)||!w.tomorrow())return false;
    w.decision(1);w.decision(1);w.decision(1);w.file_result();
    w.book.wall=1;w.book.jobs.fill(Work::Shop);
    report="D8 retry after flood";
    if(!w.book.work()||!w.book.settle()||!w.book.failure)return false;
    auto fork=dir/"Alternate";
    fs::create_directories(fork);
    Voyage replay;
    const auto& first=w.book.receipts[6];
    if(alternate.cash!=first.cash||alternate.parts==first.parts||
       !store_book(fork,alternate)||!store_book(fork,w.book)||!restore_book(fork,replay.book))return false;
    report="D8 retry with another voyage's D7 in the same folder";
    if(!retry_week(replay,fork))return false;
    report+=": parts="+std::to_string(replay.book.parts)+" wall="+std::to_string(replay.book.wall)+
        " expected="+std::to_string(first.parts)+"/"+std::to_string(first.wall);
    if(replay.book.parts!=first.parts||replay.book.wall!=first.wall)return false;
    // An old save may lack an embedded checkpoint. Refuse a mismatched slot
    // without changing the failed world.
    replay=w;
    replay.book.weekStart.reset();
    if(retry_week(replay,fork)||replay.book.day!=8||!replay.book.failure)return false;
    if(!retry_week(replay,dir)||replay.book.parts!=first.parts)return false;
    if(!retry_week(w,dir))return false;
    if(w.book.day!=8||w.book.cash!=funds||!w.job.live||w.book.receipts[7].day)return false;
    report="D14 retry without expansion";
    w.decision(1);w.decision(3);w.decision(1);w.file_result();
    for(int i=8;i<14;++i) {
        if(!w.book.work())return false;
        w.book.ship(bids[i-8]);
        if(!w.book.settle()||!w.tomorrow())return false;
    }
    if(w.book.day!=14||w.book.work()||!retry_week(w,dir)||w.book.day!=8||
       w.book.cash!=funds||w.book.receipts[7].day||!w.job.live)return false;
    report="D15 retry after no available route";
    auto failed=root/"Votes"/"0";
    if(!restore_book(failed,w.book)||w.book.failure!=4||!retry_week(w,failed))return false;
    if(w.book.day!=15||w.book.failure||!w.book.expanded()||w.book.receipts[14].day||
        w.book.receipts[13].day!=14||w.book.cash!=w.book.receipts[13].cash)return false;
    if(!opening_loss(dir/"Credit",report))return false;
    report+="; weekly retry, other voyage rejected (4 vs 10 parts), collection and new ports passed";
    return true;
}
int recovery_test() {
    auto base=init_storage(true);
    auto dir=base/("Recovery-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    auto file=dir/"campaign.ek";
    fs::copy_file(base/"legacy.ek",file);
    std::ofstream report(base/"recovery.log");
    if(!verify_locked_save(dir/"Lock")) return 98;
    report<<"locked target preserved D1, transient lock recovered D2"<<std::endl;
    auto legacy=dir/"RC4",portable=dir/"Moved";
    fs::create_directories(legacy/"week-3");
    fs::create_directories(portable);
    fs::copy_file(base/"rc4-day14.ek",legacy/"week-3"/"campaign.ek");
    fs::copy_file(base/"rc4-day21.ek",legacy/"campaign.ek");
    Voyage migrated;
    if(!restore_book(legacy,migrated.book)||migrated.book.failure!=4||
       !migrated.book.weekStart||!store_book(legacy,migrated.book))return 99;
    fs::copy_file(legacy/"campaign.ek",portable/"campaign.ek");
    Voyage moved;
    if(!restore_book(portable,moved.book)||moved.book.day!=21||!retry_week(moved,portable)||
       moved.book.day!=15||moved.book.failure||!moved.book.expanded()||
       moved.book.cash!=migrated.book.receipts[13].cash||moved.book.receipts[14].day)return 100;
    report<<"v11 D21 -> v12 moved without week-3 -> retry D15 cash="<<moved.book.cash
          <<" parts="<<moved.book.parts<<" wall="<<moved.book.wall<<std::endl;
    Ledger b;
    bool fallback=false;
    if(!restore_book(dir,b,&fallback)||fallback||b.day!=2||b.cash!=14||!b.pendingUpgrade||
       b.receipts[0].buyer!=2||b.receipts[1].buyer!=1||b.pressCount!=2) return 91;
    if(!store_book(dir,b)||!b.dawn()||!b.work()||!b.ship(0)||!b.settle()||!store_book(dir,b)) return 92;
    int expected=b.cash;
    std::ofstream(dir/"campaign.tmp",std::ios::binary)<<"torn file";
    if(!restore_book(dir,b,&fallback)||fallback||b.day!=3||b.cash!=expected) return 93;
    report<<"v1 D2 migrated, D3 survived truncated temp"<<std::endl;
    auto damage=[](const fs::path& target){
        std::fstream stream(target,std::ios::binary|std::ios::in|std::ios::out);
        stream.seekp(16); stream.put(char(0xfe));
    };
    damage(file);
    if(!restore_book(dir,b,&fallback)||!fallback||b.day!=3||b.cash!=expected||!b.improved) return 94;
    bool original=false;
    for(const auto& f:fs::directory_iterator(dir/"Backups")) {
        std::string name=f.path().filename().string();
        if(name.ends_with("-day-3.ek")) damage(f.path());
        if(name.starts_with("legacy-")) {
            std::ifstream left(f.path(),std::ios::binary),right(base/"legacy.ek",std::ios::binary);
            original=std::string(std::istreambuf_iterator<char>(left),{})==
                std::string(std::istreambuf_iterator<char>(right),{});
        }
    }
    if(!original||!restore_book(dir,b,&fallback)||!fallback||b.day!=2||b.cash!=14||!b.pendingUpgrade) return 95;
    if(!store_book(dir,b)) return 96;
    for(const auto& f:fs::directory_iterator(dir/"Backups")) if(f.path().extension()==".bin") {
        report<<"damaged D3 primary -> D3 backup -> D2 backup; original retained, corrupt bytes preserved"<<std::endl;
        return 0;
    }
    return 97;
}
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

void history_ui(Font ui,const Ledger& b,int selectedDay) {
    const Color ivory{235,232,213,255}, amber{255,175,78,255};
    const Color sea{126,215,201,255},muted{156,180,183,255};
    const int page=(selectedDay-1)/7;
    DrawRectangle(72,40,1136,639,{10,22,29,253});
    auto text=[&](const char* s,int x,int y,Color color) {
        DrawTextEx(ui,s,{float(x),float(y)},19,1,color);
    };
    text(TextFormat("港务账本    /   第 %d 周     逐日收支",page+1),111,77,amber);
    text("日期",111,127,muted);text("买家",198,127,muted);
    text("实收",314,127,muted);text("余款",407,127,muted);
    text("堤防",504,127,muted);text("浪潮",585,127,muted);
    text("分工",678,127,muted);text("出货批号",849,127,muted);
    text("旧箱回流 / 处置",980,127,muted);
    const char* work[]={"捞","机","店","堤","精","改"};
    for(int i=0;i<7;i++){
        auto r=b.receipts[page*7+i];
        int y=179+i*51;
        if(page*7+i+1==selectedDay){
            DrawRectangle(97,y-10,1083,43,{31,62,66,255});
            DrawRectangle(97,y-10,4,43,amber);
        }
        if(!r.day) { text("尚未收工",111,y,{106,131,135,255}); continue; }
        text(TextFormat("%02d",r.day),111,y,ivory);
        if(r.inspection) text("检",152,y,amber);
        text(buyer_name(r.buyer),198,y,amber);
        text(TextFormat("%d",r.paid),314,y,ivory);
        text(TextFormat("%d",r.cash),407,y,ivory);
        text(TextFormat("%d",r.wall),504,y,ivory);
        text(TextFormat("%d",r.tide),585,y,ivory);
        for(int j=0;j<4;++j) text(work[int(r.crew[j])],678+35*j,y,ivory);
        auto batch=trace(b,r.day);
        if(batch.code) text(TextFormat("%05i",batch.code),849,y,amber);
        if(batch.recovery) text(TextFormat("%02d 日   %s",batch.recoveryDay,inquiry_name(batch.action)),980,y,sea);
    }
    auto s=trace(b,selectedDay);
    DrawLine(111,534,1166,534,{61,91,96,255});
    text(s.recovery?TextFormat("%05d   /   %s   /   %s   /   %s",s.code,site_name(s.recovery),
        handoff_name(s.handoff),consequence(s.action,s.buyer)):s.code?"这批货尚未回流。":"当日没有出货联。",111,554,sea);
    text("上下选日期     左右换周     ENTER 查看出货联与港图     TAB 返回",111,613,amber);
}
}
