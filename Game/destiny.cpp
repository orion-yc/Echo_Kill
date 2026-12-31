#include "render.hpp"
#include "archive.hpp"
#include "portable.hpp"
#include <algorithm>

namespace ek {
int Ledger::credit() const {
    int rating=reputation;
    for(const auto& line:receipts) if(line.buyer==0) ++rating;
    return rating;
}
int Ledger::secret() const {
    int rating=shadow;
    for(const auto& line:receipts) if(line.buyer==1) ++rating;
    for(auto a:inquiries) if(a==Inquiry::Conceal) ++rating;
    return rating;
}
unsigned Ledger::routes() const {
    if(day<15 || !expanded()) return 0;
    unsigned mask=0;
    if(credit()>=5 && wall>=4 && mother==3) mask|=1;
    if(bench.blueprints>=2 && cash>=70) mask|=2;
    if(secret()>=3) mask|=4;
    return mask;
}

static bool play_route(Voyage& w,int variation,std::string& report) {
    constexpr int orders[]={2,0,2,0,0,2,0};
    auto& b=w.book;
    for(int d=1;d<=21;d++) {
        report="plan "+std::to_string(variation)+" day "+std::to_string(d);
        if(d!=b.day||b.swell()<1||b.quote(0).pay<1||b.quote(1).pay<1||b.quote(2).pay<1) return false;
        if(d==8) {
            w.decision(1);w.decision(variation?1:3);w.decision(1);w.file_result();
            if(!variation&&!b.expand(2))return false;
            if(!b.expand(4)||!b.expand(5))return false;
        }
        if(variation==2 && (d==15||d==16||d==18||d==19)) {
            if(!b.rescue_plan(d==18?2:3)||b.rescue_plan(1)) return false;
        }
        int buyer=orders[(d-1)%7];
        if(d==21 && b.quote(buyer).tier==2 && !b.assign(2,Work::Refine)) return false;
        if(!b.work()) return false;
        b.ship(buyer);
        if(!b.settle()||b.settle()) return false;
        if(d==14&&variation==0){
            auto path=init_storage(true)/"Votes"/"0";
            fs::create_directories(path);
            if(!store_book(path,b))return false;
        }
        if(d!=21&&!w.tomorrow())return false;
    }
    return true;
}

bool destiny_check(std::string& report) {
    auto dir=init_storage(true)/"Votes";
    for(int v=0;v<3;v++) {
        Voyage w;
        if(!play_route(w,v,report)) return false;
        auto& b=w.book;
        auto allowed=b.routes();
        report="routes "+std::to_string(allowed)+" case "+std::to_string(v)+
               " wall "+std::to_string(b.wall)+" credit "+std::to_string(b.credit());
        if(!v){
            if(allowed||b.failure!=4||b.final_vote()||b.dawn())return false;
        } else {
            if(!b.final_vote()||allowed!=(v==1?1u:7u)) return false;
            w.council.apply(1,0,{.day=21,.ballot=2},b);
            if(b.assignedBuyer!=(v==1?0:2))return false;
        }
        auto path=dir/std::to_string(v);
        fs::create_directories(path);
        if(!store_book(path,b)) return false;
        Ledger read;
        if(!restore_book(path,read)||read.routes()!=allowed) return false;
    }
    report="3 x 21 days: zero, one, three routes; locked vote rejected";
    return true;
}
bool Ledger::rescue_plan(int option){
    if(failure||day<15||worked||assisted==day) return false;
    switch(option){
    case 1:
        if(parts<2) return false;
        parts-=2;wall=std::min(9,wall+1);++reputation;break;
    case 2:
        if(cash<8) return false;
        cash-=8;++bench.blueprints;break;
    case 3:
        if(common<2) return false;
        common-=2;++shadow;heat+=1;break;
    default:return false;
    }
    assisted=day;
    return true;
}

void routes_ui(Font font,const Ledger& b){
    const Color gold{255,180,82,255},sage{131,225,185,255};
    DrawRectangle(0,0,1280,720,{0,6,12,183});
    DrawRectangle(109,64,1062,593,{15,29,36,250});
    auto text=[&](const char* s,int x,int y,int size,Color c){
        DrawTextEx(font,s,{float(x),float(y)},float(size),1,c);
    };
    text(TextFormat("拔锚方案    /    第 %d 天",b.day),155,98,28,gold);
    text("按第 21 夜结算后的资源和完整航程记录判定",155,154,19,RAYWHITE);
    auto allowed=b.routes();
    const char* titles[]={"守港人","独立船厂","影子商会"};
    for(int i=0;i<3;i++) {
        int y=218+86*i;
        bool open=allowed&(1u<<i);
        text(titles[i],159,y,23,open?sage:RAYWHITE);
        text(open?"已满足":"未满足",986,y,19,open?sage:gold);
    }
    text(TextFormat("信用 %d/5    堤防 %d/4    %s",b.credit(),b.wall,b.mother==3?"母机完好":"替代机无法并网"),376,220,19,RAYWHITE);
    text(TextFormat("图纸 %d/2    港币 %d/70",b.bench.blueprints,b.cash),376,306,19,RAYWHITE);
    text(TextFormat("夜航记录 %d/3    夜航订单或隐瞒均计入",b.secret()),376,392,19,RAYWHITE);
    text(b.assisted==b.day?"今日已委托支援":b.worked?"今日已收工":"每日开工前由房主选择一次补救",156,471,18,gold);
    text("1  两废件修堤并增信     2  八币采购图纸     3  两箱一级货换夜航记录，风声 +1",156,516,18,RAYWHITE);
    text("K  返回     /     记得预留当夜租金和浪潮损失",156,597,18,gold);
}
}
