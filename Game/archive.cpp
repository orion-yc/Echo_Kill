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
bool retry_week(Voyage& g,const fs::path& dir){
    auto& b=g.book;
    if(!b.failure&&!(b.day==14&&!b.expanded()&&!b.worked)) return false;
    int week=(b.day-1)/7+1;
    if(week==1) {
        Profile start{b.sign,b.codex};
        return start.start(g,b.port);
    }
    Voyage recovered;recovered.online=g.online;
    if(!restore_book(dir/("week-"+std::to_string(week)),recovered.book) ||
        recovered.book.day!=(week-1)*7 || recovered.book.port!=b.port) return false;
    for(int i=0;i<recovered.book.day;i++) {
        auto& old=recovered.book.receipts[i];
        if(old.cash!=b.receipts[i].cash||old.buyer!=b.receipts[i].buyer)return false;
    }
    if(!recovered.tomorrow()) return false;
    g=recovered;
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
    for(int d=1;d<=7;d++) {
        report="week retry fixture, day "+std::to_string(d);
        if(!w.book.work()||!w.book.ship(bids[d-1])||!w.book.settle()||w.book.failure)return false;
        if(d<7&&!w.tomorrow())return false;
    }
    int funds=w.book.cash;
    report="checkpoint write";
    if(!store_book(dir,w.book)||!w.tomorrow())return false;
    w.decision(1);w.decision(1);w.decision(1);w.file_result();
    w.book.wall=1;w.book.jobs.fill(Work::Shop);
    report="D8 retry after flood";
    if(!w.book.work()||!w.book.settle()||!w.book.failure||!retry_week(w,dir))return false;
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
    report="D8/D14/D15 retry, collection retained, island and hospital ship reset inventory";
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

void history_ui(Font ui,const Ledger& b,int page) {
    const Color ivory{235,232,213,255}, amber{255,175,78,255};
    DrawRectangle(72,40,1136,639,{10,22,29,253});
    auto text=[&](const char* s,int x,int y,Color color) {
        DrawTextEx(ui,s,{float(x),float(y)},19,1,color);
    };
    text(TextFormat("港务账本    /   第 %d 周     逐日收支",page+1),111,77,amber);
    text("日期     买家      实收     余款     堤防     浪潮     分工                 批号",111,127,ivory);
    const char* buyers[]={"未成交","巡堤队","夜航商","拆船社"};
    const char* work[]={"捞","机","店","堤","精","改"};
    for(int i=0;i<7;i++){
        auto r=b.receipts[page*7+i];
        int y=186+i*56;
        if(!r.day) { text("尚未收工",111,y,{106,131,135,255}); continue; }
        text(TextFormat("%02d",r.day),111,y,ivory);
        text(buyers[r.buyer+1],224,y,amber);
        text(TextFormat("%d",r.paid),354,y,ivory);
        text(TextFormat("%d",r.cash),467,y,ivory);
        text(TextFormat("%d",r.wall),573,y,ivory);
        text(TextFormat("%d",r.tide),680,y,ivory);
        for(int j=0;j<4;++j) text(work[int(r.crew[j])],803+51*j,y,ivory);
        auto batch=trace(b,r.day);
        if(batch.code) text(TextFormat("%05i",batch.code),1010,y,amber);
        if(r.inspection) text("检",1112,y,amber);
    }
    text("左右键  切换周次       TAB  返回",111,613,amber);
}
}
