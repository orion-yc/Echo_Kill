#include "portable.hpp"
#include "render.hpp"
#include "session.hpp"
#include "archive.hpp"
#include "trace.hpp"
#include "invite.hpp"
#include "acoustics.hpp"
#include "settings.hpp"
#include "passage.hpp"
#include "performance.hpp"
#include "journal.hpp"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <fstream>
#include <set>
#include <vector>

namespace ek {
Font load_ui() {
    auto path = chinese_font();
    if (path.empty()) return GetFontDefault();
    int n = 0;
    constexpr char letters[] =
#include "glyphs.inc"
    ;
    auto glyphs = LoadCodepoints(letters, &n);
    std::set<int> codes(glyphs, glyphs+n);
    UnloadCodepoints(glyphs);
    for (int i = 32; i < 127; ++i) codes.insert(i);
    std::vector<int> all(codes.begin(),codes.end());
    auto f = LoadFontEx(path.c_str(),76,all.data(),int(all.size()));
    if(!f.texture.id||f.texture.id==GetFontDefault().texture.id) throw std::runtime_error("UI font unavailable");
    for(int cp:all) if(cp>127) {
        auto glyph=GetGlyphInfo(f,cp);
        if(glyph.value!=cp||glyph.image.width<1)throw std::runtime_error("UI glyph missing");
    }
    // Source Han's em box has a larger line gap than the HUD row height.
    f.baseSize=63;
    for(int n=0;n<f.glyphCount;n++) f.glyphs[n].offsetY-=6;
    SetTextureFilter(f.texture,TEXTURE_FILTER_BILINEAR);
    return f;
}

void team_status(Font ui,const Voyage& g,unsigned mask,int local) {
    int n=0;
    for(int i=0;i<4;++i) if(mask&(1u<<i)) {
        auto& player=g.crew[i];
        const char* area=player.driving?"掌舵":player.zone==Zone::Wreck?"沉船":"作坊";
        const auto distance=Vector3Distance(g.crew[local].pos,player.pos);
        float y=30+36*n++;
        DrawRectangle(958,int(y),290,32,{7,17,21,215});
        auto text=TextFormat("P%d   %s   %.0fm   %s",i+1,area,distance,player.carrying?"搬箱":"");
        DrawTextEx(ui,text,{973,y+6},18,1,i==local?Color{255,167,69,255}:RAYWHITE);
    }
}

void power_status(Font ui,const Voyage& world){
    const auto& grid=world.grid;
    const auto& job=world.job;
    const bool battery=job.live&&job.battery;
    const Color amber{255,177,72,255}, idle{161,184,186,255};
    DrawRectangle(914,195,332,104,{8,19,24,229});
    for(int row=0;row<2;row++) {
        const bool on=row?grid.crane_running(battery):grid.press_running();
        const bool paused=row?grid.crane_paused(battery):grid.press_paused();
        float fraction=row?grid.crane/Power::craneTime:grid.press/Power::pressTime;
        int y=205+31*row;
        const char* name=row?"吊机":"生产";
        const char* state=fraction>=1?"完成":job.ended?"结束":row&&job.core!=-1?"已拆芯":
            row&&!grid.secured?"待挂接":paused?"暂停":on?(row&&battery?"电池":"运行"):"待机";
        const Color color=paused?Color{255,145,127,255}:on&&row&&battery?Color{126,235,255,255}:on?amber:idle;
        DrawTextEx(ui,TextFormat("%s  %s",name,state),{928.f,float(y)},17,1,color);
        DrawRectangle(1026,y+4,97,10,{52,72,78,255});
        DrawRectangle(1026,y+4,int(97*fraction),10,color);
        const float remaining=row?Power::craneTime-grid.crane:Power::pressTime-grid.press;
        int seconds=int(ceilf(remaining/(world.book.beacon?.75f:1.f)));
        DrawTextEx(ui,TextFormat("%i%%",int(100*fraction)),{1132.f,float(y)},16,0,RAYWHITE);
        if((paused||on)&&!job.ended)DrawTextEx(ui,TextFormat("余%d秒",seconds),{1180.f,float(y)},15,0,color);
    }
    DrawTextEx(ui,TextFormat("废件 %i   成品 %i   主电 %s%s",grid.scrap,grid.goods,
        grid.feed==1?"生产":grid.feed==2?"吊机":"空闲",battery?"   电池已接入":""),{928,270},15,0,amber);
}

void contract_ui(Font ui,const Voyage& w,int me) {
    const auto& j=w.job;
    const Color gold{255,180,83,255}, panel{8,17,23,237};
    auto text=[&](const char* s,float x,float y,int size,Color c){
        DrawTextEx(ui,prefs.hint(s).c_str(),{x,y},float(size),1,c);
    };
    if(j.phase) {
        const char* prompts[]={"","巡堤队提前到了，订单怎么办？","沉船支架正在松动，带走什么？","最后一路电，先保哪边？"};
        const char* lines[][3]={{"","",""},
            {"退订金 4 币，延长 18 秒","用两箱一级储备交差","照原定时间开机"},
            {"挂接整机，需要 52 秒吊装","带回控制芯，无需吊机","保住铭牌，撤回作坊"},
            {"先用 48 秒生产，再尝试吊装","先保吊机，再尝试赶工","动用备用电池，堤防 -2，可并行"}};
        DrawRectangle(0,0,1280,720,{5,13,19,202});
        DrawRectangle(254,118,772,484,panel);
        text(TextFormat("第八日   /   停电前的九十秒      %d / 3",j.phase),303,164,20,gold);
        text(prompts[j.phase],303,221,28,RAYWHITE);
        text(TextFormat("期限 %.0f 秒    储备 %d 箱    堤防 %d",j.remaining,w.book.common+w.book.locker,j.wall),
            303,280,19,gold);
        for(int i=0;i<3;i++) text(TextFormat("%d    %s",i+1,lines[j.phase][i]),307,351.f+i*63,22,
            j.phase==1&&i==1&&w.book.locker<2&&w.book.common<2?GRAY:RAYWHITE);
        return;
    }
    if (j.ended) {
        DrawRectangle(0,0,1280,720,{4,8,12,156});
        DrawRectangle(324,158,632,410,panel);
        DrawRectangle(324,158,632,5,gold);
        text("停电前的九十秒   /   收工账本",368,201,28,gold);
        text(j.order?"巡堤队收到两箱货":"未能按时交货",368,268,25,RAYWHITE);
        text(w.grid.recovered?"吊回完整母机":j.core==-2?"控制芯已入库":"仅保留母机铭牌",
            368,318,24,RAYWHITE);
        text(TextFormat("余款 %d 港币    堤防 %d    废件 %d",j.cash,j.wall,w.grid.scrap),368,383,22,gold);
        text(TextFormat("%s   /   %s%s",j.extended?"已退订金":"正常期限",j.battery?"堤灯熄灭":"堤灯保留",
            w.book.rescued?"   /   已救援":""),
            368,425,18,RAYWHITE);
        if(j.remaining>0)text(TextFormat("全员同意    提前 %.1f 秒交付",j.remaining),368,459,18,gold);
        text(j.campaign?(me==0?"R  确认结果，继续第八天":"等待房主确认结果"):
           me==0?"R  回到试航前的作坊      ESC  菜单":"等待房主返回作坊      ESC  菜单",368,503,18,RAYWHITE);
        return;
    }
    if(!j.live) {
        if(!me && w.can_begin()) {
            const int y=prefs.tips?362:126;
            DrawRectangle(35,y,382,38,panel);
            text("R   可选练习：九十秒试航，不计入航程",49,float(y+9),16,{171,197,198,255});
        }
        return;
    }
    DrawRectangle(521,26,238,46,panel);
    text(TextFormat("余时  %03d   /   退潮",int(ceilf(j.remaining))),541,37,21,gold);
    if(j.campaign) text(j.reserved?"已用储备交货":w.grid.goods>=2?"订单已备齐":
        j.extended?"已退订金，延期 18 秒":"柜台 T 交两箱储备",48,137,18,gold);
    else text(!me?"练习中    B  退出试航，回到原进度":"练习中    房主可结束试航",48,137,18,gold);
    if(w.rescue_open()||w.book.rescued){
        DrawRectangle(34,174,407,74,panel);
        text(w.book.rescued?"右舷救援完成    已入账":
            w.grid.secured?"已挂接    可去沉船右后方救人":"支线    沉船右后方有求救信号",48,184,17,gold);
        text(w.book.rescued?TextFormat("现有 %d 币    堤防 %d / 9",j.cash,j.wall):
            "靠近按 E    得 3 币，堤防 +1（上限 9）",48,216,16,RAYWHITE);
    }else if(w.book.passage()<0){
        DrawRectangle(34,174,407,74,panel);
        text("救援航线已关闭    右舷没有委托",48,184,17,gold);
        text("下次旧箱回流时，可凭证谈判重开航线",48,216,16,RAYWHITE);
    }
    if(w.can_finish()){
        const bool voted=(j.finishVotes&(1u<<me))!=0;
        DrawRectangle(34,262,407,77,panel);
        text(TextFormat("货物与%s已到位    %d / %d 同意",w.grid.recovered?"整机":"控制芯",
            std::popcount(j.finishVotes&w.online),std::popcount(w.online)),48,272,17,gold);
        text(voted?"F5  撤回同意    等待期间仍可行动":
            w.rescue_open()?"F5  同意提前交付    仍有求救信号":"F5  同意提前交付    全员同意后结算",
            48,304,16,RAYWHITE);
    }
    auto extra=w.alternative(me);
    static const char* names[]={"","退订金 4 币，延期 18 秒","启用备用电池，堤防 -2",
                                "拆下控制芯，放弃整机","将控制芯交回柜台"};
    if(extra!=Secondary::None) {
        DrawRectangle(457,495,368,44,panel);
        text(TextFormat("F    %s",names[int(extra)]),474,506,20,gold);
    }
}

bool capture(const fs::path& dir,const char* name="view.png") {
    rlDrawRenderBatchActive();
    Image shot = LoadImageFromScreen();
    if (!IsImageValid(shot)) return false;
    const auto color = GetImageColor(shot,0,0);
    int varied = 0;
    for (int y=0; y<shot.height; y+=12) for (int x=0; x<shot.width; x+=12)
        varied += ColorToInt(GetImageColor(shot,x,y)) != ColorToInt(color);
    int bytes=0;
    auto png = ExportImageToMemory(shot, ".png", &bytes);
    std::ofstream file(dir/name,std::ios::binary);
    if (png) file.write(reinterpret_cast<char*>(png),bytes);
    MemFree(png);
    UnloadImage(shot);
    return varied > 200 && bytes > 0 && file.good();
}

int run(bool smoke,bool interfaceTest=false,Passage* passage=nullptr,Performance* perf=nullptr,
        bool retryTest=false,int refusedPort=0,bool menuTest=false) {
    bool testing=smoke||interfaceTest||passage||perf||retryTest||refusedPort||menuTest;
    auto data = perf?perf->dir:passage?passage->data:init_storage(testing);
    if(menuTest){
        auto saved=data/"Interface"/"campaign.ek";
        data/="Title";
        fs::create_directories(data);
        fs::copy_file(saved,data/"campaign.ek",fs::copy_options::overwrite_existing);
        if(!prefs.bind(Chart,KEY_C))return 166;
    }
    if(refusedPort){
        data/="RefusalUI";
        fs::create_directories(data);
    }
    if(interfaceTest) {
        data/="Interface";
        fs::create_directories(data);
    }
    if(retryTest){
        auto vote=data/"Votes"/"2"/"campaign.ek";
        data/="SaveUI-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
        fs::create_directories(data);
        fs::copy_file(vote,data/"campaign.ek");
        std::ofstream(data/"Backups")<<"test obstruction";
    }
    std::ofstream log(data/"boot.log",std::ios::app);
    log << "Echo_Kill | offline | " << data << std::endl;
    if (!log) return 1;
    SetTraceLogLevel(LOG_WARNING);
    if(!testing||passage) prefs.load(data);
    if(passage) { prefs.quality=0;prefs.fps=0; }
    if(perf){ prefs.window=2;prefs.fps=0;prefs.tips=false; }
    Options options;
    SetConfigFlags(testing ? FLAG_WINDOW_HIDDEN : 0);
    InitWindow(1280,720,"Echo_Kill");
    if (!IsWindowReady()) return 2;
    bool direct=game_input(GetWindowHandle());
    log<<"window=Echo_Kill direct_keys="<<direct<<std::endl;
    if(smoke) SetTargetFPS(60);
    else prefs.display();
    auto ui = load_ui();
    const bool chinese = GetGlyphInfo(ui,0x9508).value == 0x9508;
    SetExitKey(KEY_NULL);
    Painter painter;
    painter.init(ui,prefs.quality);
    Soundscape audio;
    if(!testing||perf) {
        log<<"audio="<<audio.start()<<std::endl;
        if(perf) SetMasterVolume(0);
    }
    for(auto program:{painter.surfaces,painter.sea,painter.sky,painter.depth})
        if(program.id==rlGetShaderIdDefault()||!IsShaderValid(program)) return 4;
    Voyage world;
    Ledger resumed;
    bool fallback=false;
    bool available=!smoke && restore_book(data,resumed,&fallback);
    Profile profile;
    if(!smoke) profile.load(data);
    bool writeError=false;
    double savedUntil=0;
    auto saveWorld=[&](){
        const bool retry=writeError;
        writeError=!store_book(data,world.book);
        if(!writeError){
            resumed=world.book;
            available=true;
            if(retry) savedUntil=GetTime()+3.;
        }
        if(retry)log<<"save retry day="<<world.book.day<<" route="<<world.book.route
                    <<" stage="<<world.book.stage<<" saved="<<!writeError<<std::endl;
    };
    bool history=false;
    bool chart=false;
    bool market=false;
    bool routes=false;
    int batch=0;
    int historyDay=1;
    Voyage beforeTrial;
    Session net;
    VoyageJournal journal;
    if(!smoke&&!perf)journal.open(data,passage?passage->week:0);
    if(perf&&!perf->open(net)) return 113;
    if(fallback) net.notice="主档不可读，已找到最近有效备份";
    int viewed=0;
    bool previousHelm=false;
    float lastCourse=0;
    std::string ip,broker;
    const int relayPort=refusedPort?refusedPort:passage?passage->port:27078;
    if(refusedPort)broker="127.0.0.1";
    else if(!smoke) {
        std::ifstream address(data/"relay.txt");
        address >> broker;
    }
    bool entering=false;
    std::string lastRoom,requestedRoom;
    bool menu=!perf;
    bool playing=false;
    int pendingStart=0;
    bool ledger=false;
    int buyer=0;
    float yaw=0,pitch=.39f;
    std::vector<Voyage> shots;
    if(smoke) {
        std::string route;
        bool ok=route_check(route,shots);
        log<<"route: "<<route<<std::endl;
        if(!ok) return 5;
        ok=handling_check(route);
        log<<"handling: "<<route<<std::endl;
        if(!ok) return 6;
        ok=power_check(route);
        log<<"power: "<<route<<std::endl;
        if(!ok) return 7;
        ok=contract_check(route);
        log<<"contract: "<<route<<std::endl;
        if(!ok) return 8;
        ok=market_check(route);
        log<<"market: "<<route<<std::endl;
        if(!ok) return 9;
        ok=work_check(route);
        log<<"shift: "<<route<<std::endl;
        if(!ok) return 11;
        ok=growth_check(route);
        log<<"growth: "<<route<<std::endl;
        if(!ok) return 12;
        ok=night_check(route);
        log<<"night: "<<route<<std::endl;
        if(!ok) return 13;
        ok=week_check(route);
        log<<"week: "<<route<<std::endl;
        if(!ok) return 14;
        ok=trace_check(route);
        log<<"cargo: "<<route<<std::endl;
        if(!ok) return 15;
        ok=return_check(route);
        log<<"return: "<<route<<std::endl;
        if(!ok) return 16;
        ok=bonus_check(route);
        log<<"bonus: "<<route<<std::endl;
        if(!ok) return 17;
        ok=inquiry_check(route);
        log<<"inquiry: "<<route<<std::endl;
        if(!ok) return 18;
        ok=assignment_check(route);
        log<<"team: "<<route<<std::endl;
        if(!ok) return 19;
        ok=vote_check(route);
        log<<"vote: "<<route<<std::endl;
        if(!ok) return 20;
        ok=shop_check(route);
        log<<"shop: "<<route<<std::endl;
        if(!ok) return 22;
        ok=lift_check(route);
        log<<"lift: "<<route<<std::endl;
        if(!ok) return 21;
        ok=bench_check(route);
        log<<"bench: "<<route<<std::endl;
        if(!ok) return 23;
        ok=tow_check(route);
        log<<"tow: "<<route<<std::endl;
        if(!ok) return 24;
        ok=rigging_check(route);
        log<<"rigging: "<<route<<std::endl;
        if(!ok) return 124;
        ok=upgrade_check(route);
        log<<"upgrade: "<<route<<std::endl;
        if(!ok) return 25;
        ok=companion_check(route);
        log<<"companions: "<<route<<std::endl;
        if(!ok) return 26;
        ok=incident_check(route);
        log<<"incident: "<<route<<std::endl;
        if(!ok) return 27;
        ok=expansion_check(route);
        log<<"market walk: "<<route<<std::endl;
        if(!ok) return 28;
        ok=destiny_check(route);
        log<<"routes: "<<route<<std::endl;
        if(!ok) return 29;
        ok=ending_check(route);
        log<<"endings: "<<route<<std::endl;
        if(!ok) return 30;
        ok=cycle_check(route);
        log<<"cycle: "<<route<<std::endl;
        if(!ok) return 32;
        for(int i=1;i<=4;++i) {
            Voyage ending;
            if(!restore_book(data/"Votes"/("ending-"+std::to_string(i)),ending.book)) return 31;
            shots.push_back(ending);
        }
    }
    int frame=0;
    bool captured=false;
    bool poll=false;
    const int sequence[]={0,KEY_F9,KEY_RIGHT,KEY_RIGHT,KEY_DOWN,KEY_LEFT,KEY_TAB,
        KEY_DOWN,KEY_DOWN,KEY_DOWN,KEY_DOWN,KEY_DOWN,KEY_ENTER,KEY_H,KEY_F10,0,
        KEY_ENTER,KEY_B,KEY_THREE,KEY_B,KEY_R,KEY_F,KEY_B,KEY_B,KEY_ENTER,KEY_M,KEY_ESCAPE,KEY_N,KEY_TAB,KEY_ENTER,KEY_ESCAPE,
        KEY_TAB,KEY_ENTER,KEY_N,KEY_ENTER,KEY_N,KEY_M,KEY_I,KEY_T,KEY_ESCAPE,
        KEY_ENTER,KEY_M,KEY_TAB,KEY_TAB,KEY_ESCAPE,KEY_B,KEY_M,KEY_ESCAPE,KEY_ESCAPE,
        KEY_C,KEY_M,KEY_TAB,KEY_ESCAPE,KEY_ESCAPE,KEY_ESCAPE,KEY_F9,KEY_TAB,0};
    const int saveSequence[]={0,KEY_C,KEY_THREE,KEY_ENTER,0,KEY_E,KEY_ESCAPE,KEY_F8,KEY_C,0};
    const int titleSequence[]={0,KEY_ENTER,KEY_ESCAPE,KEY_H,KEY_ESCAPE,KEY_ENTER,KEY_F7,KEY_ESCAPE,KEY_C,
        KEY_N,KEY_THREE,KEY_B,KEY_ESCAPE,KEY_ONE,KEY_ENTER,KEY_B,
        KEY_ESCAPE,KEY_ESCAPE,KEY_C,0};
    const int refusal[]={0,KEY_ENTER,KEY_B,KEY_THREE,KEY_B,KEY_ESCAPE,KEY_G,0,KEY_J,
        KEY_ENTER,0,KEY_ENTER,KEY_B,KEY_ENTER,0};
    int step=0,prior=0;
    float endingStarted=-1;
    int endingSeen=0;
    while (!WindowShouldClose()) {
        // Transitions which skip EndDrawing must still consume the last key edge.
        if(poll) PollInputEvents();
        poll=true;
        // On a subsequent test run the previous recording may still be saved.
        if((interfaceTest||refusedPort)&&pendingStart){
            if(prior)PlayAutomationEvent({0,1,{prior}});
            prior=KEY_F7;
            PlayAutomationEvent({0,2,{prior}});
        }else if(refusedPort){
            if(prior)PlayAutomationEvent({0,1,{prior}});
            prior=0;
            if(step>=int(std::size(refusal)*2))break;
            bool waiting=step==16||step==22;
            if(waiting&&net.mode!=Session::Offline){
                if(GetTime()>20)return 148;
            }else{
                if(waiting){
                    if(!menu||!playing||world.book.assignedBuyer!=2||world.book.worked||
                       net.notice.empty()||!lastRoom.empty())return 149;
                    log<<(step==16?"relay":"join")<<" refused; unsaved buyer=2 kept"<<std::endl;
                }
                if(!(step%2))prior=refusal[step/2];
                if(prior)PlayAutomationEvent({0,2,{prior}});
                ++step;
            }
        }else if(interfaceTest||retryTest||menuTest){
            if(prior) PlayAutomationEvent({0,1,{prior}});
            if(step>=int((menuTest?std::size(titleSequence):retryTest?std::size(saveSequence):std::size(sequence))*2)) break;
            prior=step%2?0:(menuTest?titleSequence:retryTest?saveSequence:sequence)[step/2];
            if(prior) PlayAutomationEvent({0,2,{prior}});
            if(prior==KEY_B) PlayAutomationEvent({0,1,{prior}});
            if(prior) log<<step/2<<" key="<<prior<<" menu="<<menu<<" book="<<ledger<<" D="<<world.book.day<<std::endl;
            step++;
        }
        float t=float(GetTime());
        bool online=net.mode!=Session::Offline;
        const bool joinedRemote=net.mode==Session::Client&&net.seat>0;
        net.poll(world);
        if(!joinedRemote&&net.mode==Session::Client&&net.seat>0){
            writeError=false;
            if(!requestedRoom.empty()){
                lastRoom=requestedRoom;
                requestedRoom.clear();
                journal.reset();
            }
        }
        if(net.mode==Session::Offline)requestedRoom.clear();
        if(joinedRemote&&net.mode==Session::Offline)journal.leave(GetTime(),world,true);
        else journal.sample(GetTime(),world,net,playing,menu);
        if(perf) perf->arrange(world,net,yaw);
        if(passage) {
            int result=passage->input(world,net,menu,entering,ledger,chart,market,routes,ip);
            if(result<0) return 106;
            if(result>0) break;
        }
        sample_keys();
        if(online && net.mode==Session::Offline) {
            // A refused invitation or failed initial registration never
            // replaced the local world. Only discard an actual peer replica.
            if(joinedRemote){
                writeError=false;
                world={};
                playing=ledger=history=chart=market=routes=false;
            }
            menu=true;
            if(!testing)EnableCursor();
        }
        if(net.mode==Session::Client && net.seat>=0 && viewed==0) {
            menu=false; if(!testing) DisableCursor();
        }
        viewed=std::max(net.seat,0);
        bool pending=net.mode==Session::Client && net.seat<0;
        if(menu&&!pending&&!pendingStart&&!entering&&!smoke&&!options.open&&tapped(KEY_F9)) options.show(prefs);
        if(options.open) {
            int quality=prefs.quality;
            if(options.input(prefs,data)){
                prefs.display();
                if(prefs.quality!=quality) painter.detail(prefs.quality);
            }
            if(net.mode!=Session::Offline) net.step(world,{},std::min(GetFrameTime(),.05f));
            audio.listen(world,viewed,yaw,options.open?options.draft.sound:prefs.sound,true);
            BeginDrawing();
            painter.draw(world,{{-9,5,-13},{4,2,0},{0,1,0},52,CAMERA_PERSPECTIVE},t,net.present);
            begin_ui();
            options.draw(ui);
            if(interfaceTest&&step==113) captured=capture(data,"keys.png");
            EndMode2D();
            EndDrawing();
            poll=false;
            continue;
        }
        if(writeError&&net.mode!=Session::Client&&!entering&&tapped(KEY_F8))saveWorld();
        bool previouslyEntering=entering;
        const bool fromMenu=menu;
        int launch=0;
        if (menu && !pending && !entering && !smoke && !online) {
            if(pendingStart) {
                if(tapped(KEY_ESCAPE)){pendingStart=0;continue;}
                if(tapped(KEY_F7)) {launch=pendingStart;pendingStart=0;}
                else if(tapped(KEY_C))pendingStart=0;
            }else {
                if(profile.sign)for(int k=0;k<3;k++)if(tapped(KEY_ONE+k))launch=KEY_ONE+k;
                if(tapped(KEY_H))launch=KEY_H;
                if(tapped(KEY_G))launch=KEY_G;
                if(tapped(KEY_ENTER)&&!playing)launch=KEY_ENTER;
                if(launch==KEY_G&&broker.empty()){
                    net.notice="请先在玩家目录的 relay.txt 填写中继地址";
                    launch=0;
                }
                const bool newWorld=launch&&(!playing||(launch>=KEY_ONE&&launch<=KEY_THREE));
                if(newWorld&&writeError)launch=0;
                else if(newWorld&&(available||playing)){
                    pendingStart=launch;
                    launch=0;
                }
            }
            if(launch>=KEY_ONE&&launch<=KEY_THREE&&profile.start(world,launch-KEY_ONE)) {
                journal.reset();
                menu=ledger=history=writeError=false;
                yaw=0;pitch=.39f;buyer=world.book.assignedBuyer;
                if(!testing) DisableCursor();
            }
            if(!playing&&profile.sign&&(launch==KEY_ENTER||launch==KEY_H||launch==KEY_G))
                profile.start(world,0);
            if(available&&!pendingStart&&!launch&&!writeError&&tapped(KEY_C)) {
                journal.reset();
                writeError=false;
                world={}; world.book=resumed;
                log<<"continue day="<<resumed.day<<" cash="<<resumed.cash<<" wall="<<resumed.wall<<std::endl;
                world.grid.scrap=resumed.parts; world.grid.goods=resumed.common;
                buyer=resumed.assignedBuyer;
                ledger=world.book.settled&&!world.book.route;
                menu=false; history=false; yaw=0; pitch=.39f; if(!testing) DisableCursor();
            }
            if(launch==KEY_H && net.open(passage?passage->port:27077,passage!=nullptr)) {
                if(!playing)journal.reset();
                menu=false;if(!testing)DisableCursor();
            }
            if(menu&&!pendingStart&&!launch&&!writeError&&tapped(KEY_J)) {
                entering=true;ip.clear();
                while(GetCharPressed()){}
            }
            if(launch==KEY_G&&net.relay(broker,relayPort)) {
                if(!playing)journal.reset();
                menu=false;
                if(!testing)DisableCursor();
            }
            if(menu&&!entering&&!pendingStart&&!launch&&!writeError&&tapped(KEY_U)&&!lastRoom.empty()) {
                if(lastRoom.starts_with("R")) net.relay(broker,relayPort,lastRoom);
                else net.join(lastRoom,passage?passage->port:27077);
                continue;
            }
        }
        if (tapped(KEY_ESCAPE)) {
            if(routes) {routes=false;continue;}
            if(market){market=false;continue;}
            if(chart) {chart=false; continue;}
            if(history){ history=false; continue; }
            if(ledger && !world.book.failure) { ledger=false; continue; }
            ledger=false;
            if(entering) { entering=false; continue; }
            if(pending) { net.leave(); continue; }
            if(menu) break;
            menu=true;
            if(!testing) EnableCursor();
        }
        if (menu && online && tapped(KEY_L)) {
            journal.leave(GetTime(),world,false);
            net.leave(); world={}; viewed=0; yaw=0; playing=pending=writeError=false;
        }
        if (entering) {
            if(previouslyEntering)type_room(ip);
            if(tapped(KEY_BACKSPACE)&&!ip.empty()) ip.pop_back();
            if(tapped(KEY_ENTER)){
                entering=false;
                if(ip.starts_with("R")){
                    if(broker.empty()) net.notice="未设置中继地址";
                    else net.relay(broker,relayPort,ip);
                } else net.join(ip.empty()?"127.0.0.1":ip,refusedPort?refusedPort:passage?passage->port:27077);
                if(net.mode==Session::Client)requestedRoom=ip.empty()?"127.0.0.1":ip;
                continue;
            }
        } else if(menu&&!pending&&!pendingStart&&
             (launch==KEY_ENTER||(playing&&tapped(KEY_ENTER))||(smoke&&frame==4))) {
            if(!playing&&net.mode==Session::Offline)journal.reset();
            menu=false;
            if(!testing) DisableCursor();
        }
        if(!menu) playing=true;
        if (smoke && frame>=8) {
            world=shots.at(frame-8);
            yaw=world.crew[0].driving ? world.course : world.crew[0].heading;
        }
        const auto& me=world.crew[viewed];
        if(menu||world.job.live||world.job.ended) market=false;
        if(menu) routes=false;
        if(!menu&&!chart&&!market&&!world.book.route&&(!world.book.failure||world.book.failure==4)&&
           world.book.day>=15&&tapped(KEY_K)) routes=!routes;
        if(!menu&&!chart&&!routes&&!world.job.live&&!world.job.ended&&!world.book.failure&&world.book.day>=8&&tapped(KEY_Y))
            market=!market;
        const unsigned myBit=1u<<viewed;
        auto update=[&](Controls cmd){
            if(cmd.start&&!viewed&&world.can_begin())beforeTrial=world;
            if(!menu&&!ledger&&!chart&&!market&&!routes&&!world.job.phase&&!world.job.ended) {
                if(world.can_finish()&&tapped(KEY_F5))
                    cmd.finish=(world.job.finishVotes&myBit)?0:1;
                cmd.barter=tapped(KEY_T);
                if(tapped(KEY_X)) cmd.machine=4;
                if(tapped(KEY_ONE)) cmd.machine=5;
                if(tapped(KEY_TWO)) cmd.machine=6;
                for(int i=0;i<5;i++) if(tapped(KEY_THREE+i)) cmd.machine=8+i;
                if(tapped(KEY_Z)) cmd.machine=7;
            }
            if(net.mode!=Session::Offline && tapped(KEY_P))
                cmd.pause=!(world.council.pause&myBit);
            net.step(world,cmd,ledger&&net.mode==Session::Offline ? 0.f : std::min(GetFrameTime(),.05f));
            if(!viewed&&world.book.settled&&available&&
               (world.book.bench.mounts!=resumed.bench.mounts||world.book.route!=resumed.route||
                world.book.stage!=resumed.stage)&&!writeError){
                saveWorld();
            }
        };
        if(!fromMenu&&!menu && !smoke && !market&&!routes&&!world.job.live && tapped(prefs.keys[Chart])) {
            chart=!chart;
            batch=history&&trace(world.book,historyDay).code?historyDay:chart_record(world.book,ledger);
        }
        if(menu || world.job.ended) chart=false;
        if(world.job.live || world.job.ended || world.book.route) ledger=false;
        else if(!menu && world.book.failure) ledger=true;
        else if(!fromMenu&&!menu&&!market&&!routes&&!chart&&tapped(prefs.keys[Book])) { ledger=!ledger; history=false; }
        if(routes) {
            if(!viewed&&!world.council.paused(net.present))
                for(int i=1;i<=3;++i) if(tapped(KEY_ZERO+i)) world.book.rescue_plan(i);
            if(net.mode!=Session::Offline) update({});
        } else if(market) {
            if(!viewed && !world.council.paused(net.present))
                for(int i=1;i<=6;++i) if(tapped(KEY_ZERO+i)) world.book.expand(i);
            if(net.mode!=Session::Offline) update({});
        } else if(chart) {
            if(tapped(KEY_LEFT)) batch=next_record(world.book,batch,-1);
            if(tapped(KEY_RIGHT)) batch=next_record(world.book,batch,1);
            if(tapped(KEY_TAB)) {
                int linked=paired_record(world.book,batch);
                if(linked)batch=linked;
            }
            if(!viewed && !world.council.paused(net.present) && batch && batch==returned_on(world.book,world.book.day)) {
                if(tapped(KEY_I)) world.book.inquire(Inquiry::Investigate);
                if(tapped(KEY_V)) world.book.inquire(Inquiry::Repay);
                if(tapped(KEY_Z)) world.book.inquire(Inquiry::Conceal);
                if(tapped(KEY_X)) world.book.inquire(Inquiry::Accuse);
                if(tapped(KEY_T)) world.book.inquire(Inquiry::Negotiate);
            }
            if(net.mode!=Session::Offline) update({});
        } else if(!menu && ledger && !smoke) {
            auto& book=world.book;
            Controls plan{};
            if(!history&&(!book.worked||book.final_vote())) {
                for(int i=0;i<3;i++) if(tapped(KEY_ONE+i)) plan.ballot=i;
                if(net.mode!=Session::Offline && tapped(prefs.ready_key()))
                    plan.ready=!(world.council.ready&myBit);
            }
            if(!history&&!book.worked) for(int i=0;i<4;i++) {
                if(tapped(KEY_F1+i)&&controller(i,net.present)==viewed) {
                    plan.duty=i;
                    plan.day=book.day;
                }
            }
            update(plan);
            if(tapped(KEY_TAB)) {
                history=!history;
                historyDay=std::max(1,book.day-int(!book.settled));
            }
            if(history){
                const int last=std::max(1,book.day-int(!book.settled));
                if(tapped(KEY_UP)) --historyDay;
                if(tapped(KEY_DOWN)) ++historyDay;
                if(tapped(KEY_LEFT)&&historyDay>7) historyDay-=7;
                if(tapped(KEY_RIGHT)&&(historyDay-1)/7<(last-1)/7) historyDay+=7;
                historyDay=std::clamp(historyDay,1,last);
                if(tapped(KEY_ENTER)&&trace(book,historyDay).code) {chart=true;batch=historyDay;}
            } else if(viewed==0 && !world.council.paused(net.present)) {
                if(tapped(KEY_L)) book.transfer();
                if((book.failure||(book.day==14&&!book.expanded()&&!book.worked)) && tapped(KEY_R)) {
                    if(!retry_week(world,data)) {
                        net.notice="找不到匹配的周起点，请检查备份";
                        menu=true;ledger=false;EnableCursor();continue;
                    }
                    writeError=false;
                    yaw=0; pitch=.39f; buyer=world.book.assignedBuyer;
                    continue;
                }
                if(book.final_vote()&&tapped(KEY_ENTER)&&world.council.approved(net.present)&&
                   (book.routes()&(1u<<book.assignedBuyer))) {
                    if(world.elect()) ledger=false;
                } else if(plan.duty<0 && tapped(KEY_ENTER) &&
                   world.council.approved(net.present) && book.work()) {
                    book.ship(book.assignedBuyer);
                    book.settle();
                    if(book.final_vote()) world.council={};
                    saveWorld();
                    log<<"settled day="<<book.day<<" cash="<<book.cash<<" wall="<<book.wall
                       <<" saved="<<!writeError<<std::endl;
                }
                if(writeError&&tapped(KEY_S)&&!tapped(KEY_F8))saveWorld();
                if(!writeError && tapped(KEY_N)) world.tomorrow();
            }
            buyer=book.assignedBuyer;
        } else if(!menu && !smoke&&!fromMenu) {
            if(world.job.phase && viewed==0) {
                for(int i=1;i<=3;i++) if(tapped(KEY_ZERO+i)) world.decision(i);
            }
            if(net.mode==Session::Offline) for(int i=1;i<4;i++) if(tapped(KEY_F1+i)) {
                world.possess(i);
                yaw=world.crew[0].heading;
            }
            auto d=testing?Vector2{}:GetMouseDelta();
            yaw+=d.x*.00003f*prefs.sensitivity;
            pitch=std::clamp(pitch+d.y*.000028f*prefs.sensitivity,-.3f,1.13f);
            if(!viewed&&!world.council.paused(net.present)&&
               ((world.job.ended&&tapped(KEY_R))||
                ((!world.job.campaign&&(world.job.live||world.job.ended))&&tapped(prefs.keys[Book])))) {
                if(world.job.campaign) {world.file_result();ledger=true;continue;}
                beforeTrial.held=world.held;
                world=beforeTrial;
                world.council.ready=world.council.pause=0;
                buyer=world.book.assignedBuyer;
                yaw=0; pitch=.39f;
                continue;
            }
            const auto& k=prefs.keys;
            if(perf&&perf->scene==2) update({1,.72f,yaw});
            else update({float(IsKeyDown(k[Ahead])-IsKeyDown(k[Back])),float(IsKeyDown(k[Right])-IsKeyDown(k[Left])),
                yaw,tapped(k[Use]),IsKeyDown(k[Sprint]),tapped(k[Drop]),
                tapped(k[Mark]),tapped(k[Other]),tapped(KEY_R)});
            if (me.driving!=previousHelm) yaw=me.driving?world.course:me.heading;
            else if (me.driving) yaw+=world.course-lastCourse;
            previousHelm=me.driving; lastCourse=world.course;
        } else if(net.mode!=Session::Offline && !pending)
            update({});
        if(!smoke&&world.book.stage==3&&!profile.unlock(data,world.book)) net.notice="图鉴保存失败";
        BeginDrawing();
        Camera3D cam=menu ? Camera3D{{-9,4.9f+.08f*sinf(t),-13},{4,2,0},{0,1,0},52,CAMERA_PERSPECTIVE} :
            follow(world,viewed,yaw,pitch);
        int ending=world.book.stage==3?world.book.route:0;
        if(ending!=endingSeen){endingStarted=t;endingSeen=ending;}
        float age=ending?(smoke?5.5f:std::max(0.f,t-endingStarted)):0.f;
        if(!menu&&ending)cam=departure_camera(ending,age);
        if(!testing||perf) audio.listen(world,viewed,yaw,prefs.sound,menu||world.council.paused(net.present));
        if(!menu&&!ledger&&!chart&&!world.book.route&&!world.council.paused(net.present)){
            float amount=me.driving?.09f*world.rainfall()+.005f*fabsf(world.speed):me.walking?.037f:0;
            cam.target.y+=amount*prefs.shake*.01f*sinf(t*(me.driving?3.5f:me.running?14.f:9.4f));
        }
        painter.draw(world,cam,t,menu?int(net.present):15,age);
        begin_ui();
        auto label = [&](const char* text,float x,float y,float size,Color c) {
            auto display=menu?std::string(text):prefs.hint(text);
            DrawTextEx(ui,display.c_str(),{x,y},size,2,c);
        };
        const Color amber{255,167,69,255};
        if(menu&&pendingStart){
            DrawRectangle(0,0,1280,720,{4,13,17,174});
            DrawRectangle(225,151,830,417,{12,28,35,250});
            DrawRectangle(225,151,830,5,amber);
            const char* destination=pendingStart==KEY_H?"新建局域网房间":pendingStart==KEY_G?"新建中继房间":
                pendingStart==KEY_TWO?"新航程  /  孤岛":pendingStart==KEY_THREE?"新航程  /  病船":"新航程  /  七号泊位";
            label(destination,272,199,30,amber);
            if(available)label(TextFormat("上次收工    第 %d 夜     %d 港币     堤防 %d / 9",resumed.day,
                resumed.cash,resumed.wall),272,275,23,RAYWHITE);
            label(playing?"将放弃本次未保存的操作，新航程首次收工会替换当前存档。":
                  "新航程首次收工会替换当前存档。",272,340,21,RAYWHITE);
            label("ESC    返回菜单",272,435,20,amber);
            if(available) label("C    读取上次收工",540,435,20,amber);
            label("F7     确认从第一天开始",272,502,20,{171,192,194,255});
        } else if(menu) {
            DrawRectangleGradientH(0,0,900,720,{6,15,19,248},{6,15,19,0});
            DrawRectangle(78,180,42,4,amber);
            label("SECTOR   07    /    DRY DOCK",78,201,18,amber);
            label("Echo_Kill",72,236,88,RAYWHITE);
            label("锈潮作坊：七号泊位",78,352,32,{225,232,225,255});
            if(playing) label(online?"联机仍在进行，按 P 表决暂停":"已暂停    /    每日收工自动保存",80,405,18,amber);
            else label("第七夜，留下 60 港币，守住海堤。",80,405,18,RAYWHITE);
            DrawRectangle(78,450,338,51,amber);
            label(entering?"房间码或房主地址":pending?"正在连接":net.mode==Session::Offline?
                playing?"ENTER    返回作坊":"ENTER    登上七号泊位":"ENTER    返回房间",96,463,23,{21,27,29,255});
            if (entering) {
                label(ip.empty()?"127.0.0.1":ip.c_str(),81,522,26,amber);
                label("ENTER   加入     ESC   取消",81,562,17,RAYWHITE);
            } else if (!pending) {
                label(net.mode==Session::Offline?"H  局域网开房    J  加入好友    G  中继开房":"L   离开房间",
                    81,531,19,RAYWHITE);
                if(available && net.mode==Session::Offline)
                    label(TextFormat("C   继续经营    第 %d 日收工",resumed.day),81,564,18,amber);
                label(net.notice.c_str(),81,599,17,amber);
                label("F9   设置与改键",303,638,18,amber);
                if(!lastRoom.empty()&&net.mode==Session::Offline) label("U  重连上个房间",497,638,18,amber);
            }
            label(pending?"ESC   /   取消":"ESC   /   退出游戏",78,638,18,RAYWHITE);
            if(profile.sign&&!entering&&!online) {
                DrawRectangle(738,400,491,245,{12,24,28,239});
                label("下一航次     /     选择港口",766,420,22,amber);
                label("1   七号泊位",766,471,19,RAYWHITE);
                label("2   孤岛    无巡堤队",766,510,19,RAYWHITE);
                label("3   病船    只收维修件",766,549,19,RAYWHITE);
                label(TextFormat("图鉴 %i / 6    招牌 %i",std::popcount(unsigned(profile.codex)),profile.sign),766,599,17,amber);
            }
            if(smoke && frame==2) capture(data,"title.png");
        } else if(world.book.stage==3) {
            finale_ui(ui,world,viewed);
        } else {
            DrawRectangleGradientH(0,0,520,126,{8,17,21,230},{8,17,21,0});
            DrawRectangle(30,33,4,58,amber);
            bool guide=prefs.tips&&world.book.day==1&&!world.book.worked&&!world.job.live&&
                !world.job.ended&&!world.delivered&&!me.carrying&&!me.driving&&me.zone==Zone::Yard;
            label(world.job.live?"07    /    停电前的九十秒":guide?"第一天    /    接下首单":
                TextFormat("第 %02d 天    /    七号泊位",world.book.day),51,34,17,amber);
            const char* task=world.job.live? (world.job.core==viewed?"带控制芯回柜台按 F 入库":
                me.zone==Zone::Wreck?"左侧母机：挂接或拆芯":
                me.driving?"双灯是船坞，高桅灯是沉船":"左机生产，右机备用电，码头吊装"):
                world.delivered ? "封箱已入库" :
                me.driving ? (me.carrying||world.tow?"沿双灯返航，靠近码头":"驶向高桅灯，靠近沉船") :
                me.carrying ? (me.zone==Zone::Wreck?"搬箱回艇":"将封箱送到柜台") :
                me.zone==Zone::Wreck ? "寻找带有批签的封箱" : "走到双灯之间，登上小艇";
            label(guide?"按 B 打开账本，查看三封委托":task,50,63,24,RAYWHITE);
            if(guide&&world.can_begin()&&!ledger&&!chart) {
                DrawRectangle(34,127,436,178,{10,24,29,233});
                DrawRectangle(34,127,4,178,amber);
                label("第七夜前留下 60 币，守住海堤",55,146,20,amber);
                const auto preview=world.book.forecast();
                label(preview.issue!=Issue::None?"班表需要调整，在账本查看缺口。":
                    preview.common<2?"货物不足，用 F1 至 F4 调整排班。":
                    "四人班表已就绪，可以交出两箱货。",55,187,17,RAYWHITE);
                label(net.present==1?"1、2、3 选买家，回车交货并收工。":
                    TextFormat("1、2、3 投票，%s 准备，房主回车。",prefs.ready_label()),55,220,17,RAYWHITE);
                label("每天扣租 7 币，账本能预估夜末余款。",55,258,16,amber);
            }
            if(net.mode!=Session::Offline) team_status(ui,world,net.present,viewed);
            if(net.mode==Session::Host)label(net.awaiting_relay()?"中继中断，正在恢复房间":
                TextFormat("房间码  %s",net.code.c_str()),933,163,17,amber);
            if(net.mode==Session::Offline&&!world.job.live)
                label("F2 - F4  接管伙伴",956,53,17,amber);
            if(!world.job.live&&!world.job.ended&&!world.book.worked&&!world.book.rescued){
                if(world.rescue_open())
                    label(world.book.passage()>0?"救援航线通行  /  沉船右舷有求救信号":"额外委托  /  搜救沉船右舷",
                        34,guide?413:172,17,amber);
                else if(world.book.passage()<0)
                    label("航线关闭，救援暂停    M 查看货流",34,172,17,amber);
            }
            power_status(ui,world);
            weather_hud(ui,world);
            if(world.target(viewed)==Act::Bench) bench_ui(ui,world);
            if(!world.job.live&&world.target(viewed)==Act::Cable)
                label(world.tow?"拖架就绪，回艇返航":world.book.bench.fitted(1,2)?
                    "F  重货绞盘一次回收":"F  手摇绞盘分两趟回收",459,494,21,amber);
            if(me.driving && world.book.bench.fitted(1,1))
                label("左前方蓝灯：旧城屋顶",42,220,18,amber);
            if(!world.job.live&&(world.tow||world.landed))
                label(TextFormat("重件上岸 %d / 2    %s",world.landed,world.tow?"拖运中":""),
                    39,179,19,amber);
            if(me.driving) label(TextFormat("排产 %d   Q 呼叫支援",world.book.bench.queued),
                945,354,17,RAYWHITE);
            if(world.book.beacon) {
                label("堤灯开启    设备供电 75%",945,312,16,amber);
                if(me.driving) {
                    float delta=atan2f(-me.pos.x,me.pos.z+4.5f)-me.heading;
                    label(TextFormat("返航  %s   %.0f 米",cosf(delta)>.98f?"直行":sinf(delta)>0?"右转":"左转",
                        hypotf(me.pos.x,me.pos.z+4.5f)),510,153,22,amber);
                }
            }
            if(world.target(viewed)==Act::Desk) {
                int suspect=world.book.forgery();
                label(!world.book.verified?"F  查验印章":
                    suspect<0?"印章真实    T  谈回收价":TextFormat("第 %d 单假章已纠正    T  谈价",suspect+1),
                    448,467,20,RAYWHITE);
                label(TextFormat("当前委托 %d    %s",world.council.votes[viewed]+1,
                    world.book.negotiated?"每单加价 2 币":"等待议价"),457,504,18,amber);
            }
            auto action=world.action(viewed);
            if(!action.empty()) {
                DrawRectangle(465,554,350,49,{11,20,25,240});
                label("E",483,565,21,amber);
                label(action.c_str(),594,566,20,RAYWHITE);
            }
            DrawRectangleGradientV(0,622,1280,98,{5,11,14,0},{5,11,14,242});
            std::string move;
            for(auto b:{Ahead,Left,Back,Right}) move+=prefs.key(b)+" ";
            std::string controls=me.driving?prefs.hint("W S  油门与倒车      A D  转向      E  靠岸"):
                move+" 移动    "+prefs.key(Sprint)+" 快走    鼠标 环顾    "+prefs.key(Use)+
                " 互动    "+prefs.key(Drop)+" 放下    "+prefs.key(Mark)+" 标记";
            DrawTextEx(ui,controls.c_str(),{35,673},17,1,RAYWHITE);
            label("ESC   菜单",1112,673,17,RAYWHITE);
            contract_ui(ui,world,viewed);
            if(!world.job.live&&!world.job.ended) {
                label("M  港图    B  账本",863,673,17,amber);
                if(ledger || (smoke && frame==7)) {
                    if(history) history_ui(ui,world.book,historyDay);
                    else {
                        ledger_ui(ui,world,buyer,viewed==0);
                        DrawTextEx(ui,writeError?"存档失败  S 重试":"TAB  查账",{966,610},17,1,amber);
                    }
                    if(smoke) capture(data,"orders.png");
                }
            }
            if(chart) map_ui(ui,world.book,batch,!viewed,world.council.paused(net.present));
            if(!chart&&!history&&!world.book.failure&&world.book.day>=8&&world.book.day<=14&&!world.job.live&&!world.job.ended)
                label(world.book.expanded()?"扩建已完成":"Y  拆船市场  /  第十四夜前完成扩建",343,647,17,amber);
            if(market) market_ui(ui,world.book,me.zone!=Zone::Market);
            if(!chart&&!history&&(!world.book.failure||world.book.failure==4)&&world.book.day>=15 && !world.book.route)
                label("K   拔锚资格与补救",487,646,17,amber);
            if(routes) routes_ui(ui,world.book);
            if(world.book.route) finale_ui(ui,world,viewed);
            if(net.mode!=Session::Offline && !chart) {
                const auto& c=world.council;
                label(c.paused(net.present)?"已暂停   P  继续":
                    TextFormat("P  表决暂停   %i / %i",std::popcount(c.pause&net.present),std::popcount(net.present)),
                    538,ledger?13:99,16,amber);
            }
            if(smoke && frame==5) {
                Ledger record;
                record.work(); record.ship(2); record.settle();
                map_ui(ui,record,1);
                captured=capture(data,"chart.png");
            }
        }
        if(writeError||GetTime()<savedUntil){
            DrawRectangle(604,13,646,43,writeError?Color{111,35,22,250}:Color{16,65,59,245});
            label(writeError?"存档失败   检查写入权限或文件占用，按 F8 重试":
                "已重新保存   可以安全退出",625,24,18,RAYWHITE);
        }
        if (smoke && frame==6) captured=capture(data);
        if(retryTest&&step==11){
            Ledger disk;
            if(!writeError||world.book.route!=3||world.book.stage!=1||
               !restore_book(data,disk)||!disk.final_vote()||!capture(data,"blocked.png"))return 121;
            fs::rename(data/"Backups",data/"obstruction.txt");
            log<<"vote retained on disk while route=3 stage=1 pending"<<std::endl;
        }
        if(menuTest&&(step==3||step==7||step==13||step==27||step==31||step==37)) {
            Ledger disk;
            if(!restore_book(data,disk)||disk.day!=4||disk.cash!=47)return 161;
            log<<"pause check "<<step/2<<" menu="<<menu<<" ledger="<<ledger<<" day="<<world.book.day
               <<" buyer="<<world.book.assignedBuyer<<" disk="<<disk.day<<std::endl;
            if((step==3||step==7)&&(!menu||pendingStart!=(step==3?KEY_ENTER:KEY_H)||
               net.mode!=Session::Offline||!capture(data,step==3?"new.png":"host.png")))return 165;
            if(step==13&&(menu||!playing||world.book.day!=1||world.book.cash!=8||pendingStart))return 167;
            if(step==27&&(!menu||world.book.day!=5||world.book.assignedBuyer!=2))return 162;
            if(step==31&&(menu||!ledger||world.book.day!=5||world.book.assignedBuyer!=2))return 163;
            if(step==37&&(menu||!ledger||chart||world.book.day!=4||world.book.cash!=47))return 164;
        }
        if(retryTest&&step==15){
            Ledger disk;
            log<<"F8 pending="<<writeError<<" paused="<<menu<<std::endl;
            if(writeError||!menu||!restore_book(data,disk)||disk.route!=3||disk.stage!=1||
               !capture(data,"saved.png"))return 122;
        }
        if(passage&&passage->doneAt>0&&frame!=world.book.day&&(!ending||age>=5.2f)) {
            if(!capture(data,TextFormat("day-%d.png",world.book.day))) return 107;
            frame=world.book.day;
        }
        if(passage&&passage->count==3&&passage->week==1&&passage->index&&ledger&&!captured) {
            if(!capture(data,"binding.png"))return 169;
            captured=true;
        }
        if(interfaceTest&&step%2&&step>=31&&step<=59) {
            if(step==43&&(!world.job.live||!world.job.extended||world.job.cash!=4))return 119;
            if(step==47&&(!ledger||world.job.live||world.job.extended||world.book.cash!=8||
                world.book.parts!=2||world.book.assignedBuyer!=2))return 120;
            if(step==59&&(!history||!chart||batch!=1||trace(world.book,batch).code!=70013))return 115;
            if(!capture(data,TextFormat("ui-%d.png",step/2)))return 116;
        }
        if(interfaceTest&&step%2&&step>=73) {
            // Same night, two receipts: an old yard consignment was found
            // and a new patrol shipment was sold. Exercise both UI entry points.
            int keyIndex=step/2;
            const char* name=keyIndex==36?"returned":keyIndex==41?"sold":keyIndex==42?"backlink":
                keyIndex==43?"forward":keyIndex==46?"counter":keyIndex==50?"resume":keyIndex==51?"review":nullptr;
            if(name) {
                auto shown=trace(world.book,batch);
                int expected=keyIndex==41||keyIndex==43||keyIndex==50?70041:70013;
                log<<"D4 "<<name<<" shown="<<shown.code<<" expected="<<expected
                   <<" chart="<<chart<<" settled="<<world.book.settled<<std::endl;
                if(!capture(data,TextFormat("%s.png",name))||!chart||world.book.day!=4||
                   shown.code!=expected||world.book.settled!=(keyIndex!=36)||
                   (keyIndex>36&&world.book.inquiries[0]!=Inquiry::Negotiate))return 151;
            }
        }
        if (smoke && frame>=8)
            captured &= capture(data,world.book.stage==3?TextFormat("ending-%d.png",frame-15):
                                TextFormat("trip-%02d.png",frame-8));
        EndMode2D();
        EndDrawing();
        poll=false;
        if(perf&&perf->finish_frame()){
            BeginDrawing();
            painter.draw(world,cam,t,15);
            captured=capture(data,"scene.png");
            EndDrawing();
            if(!captured)return 114;
            break;
        }
        if (smoke && ++frame>=8+int(shots.size())) break;
    }
    if(refusedPort){
        Ledger disk;
        if(writeError||!world.book.settled||world.book.cash!=16||world.book.parts!=3||
           !restore_book(data,disk)||disk.receipts!=world.book.receipts||disk.ordered!=2)return 150;
        log<<"resumed and sold to buyer 2, day=1 cash=16 parts=3 PASS"<<std::endl;
    }
    if(menuTest){
        if(menu||!ledger||chart||world.book.day!=4||world.book.cash!=47)return 168;
        log<<"new and host prompts, F7 before first settlement, D5 pause, C restored D4 cash=47 PASS"<<std::endl;
    }
    if(passage&&passage->week==3&&!passage->index){
        Ledger saved;
        Profile collection;
        if(writeError||!restore_book(data,saved)||saved.day!=21||saved.stage!=3||
           saved.route!=world.book.route||saved.witness!=world.book.witness||
           saved.receipts!=world.book.receipts||!collection.load(data)||collection.sign!=saved.route||
           !(collection.codex&(1<<(saved.route-1)))||(saved.witness&&!(collection.codex&32)))return 138;
        log<<"verified saved ending route="<<saved.route<<" witness="<<saved.witness
           <<" sign="<<collection.sign<<" codex="<<collection.codex<<std::endl;
    }
    if(retryTest){
        if(menu||ledger||world.book.route!=3||world.book.stage!=1||world.book.cash!=resumed.cash)return 123;
        log<<"continued route=3 stage=1 cash="<<world.book.cash<<" PASS"<<std::endl;
    }
    if(interfaceTest) {
        Preferences stored;
        if(!captured||!stored.load(data)||stored.keys[Use]!=KEY_H||stored.quality!=0||
           GetScreenWidth()!=1920||GetScreenHeight()!=1080||world.book.day!=4||
           world.book.receipts[0].cash!=16||world.book.receipts[0].buyer!=2||!menu||!options.keyboard) return 105;
        log<<"1080p low, E -> H, trial delay 4 -> restored 8 and vote, D1 shipyard sold, D2 cash=16, history -> 70013, D4 sale -> 70041, return -> 70013, settings reopened PASS"<<std::endl;
    }
    if(smoke) {
        Voyage view;
        for(int i=1;i<=4;++i){
            Voyage opener;
            if(!restore_book(data/"Votes"/("ending-"+std::to_string(i)),opener.book))return 139;
            BeginDrawing();
            painter.draw(opener,departure_camera(opener.book.route,.1f),7.f,15,.1f);
            finale_ui(ui,opener,0);
            captured &= capture(data,TextFormat("departure-%d.png",i));
            EndDrawing();
        }
        Ledger cases;
        if(!restore_book(data/"Inquiries"/"Reopened",cases))return 117;
        for(int i=0;i<3;++i) {
            BeginDrawing();
            ClearBackground({10,19,26,255});
            if(i==2)history_ui(ui,cases,1);
            else map_ui(ui,cases,i?4:1);
            captured &= capture(data,i==2?"history.png":i?"chart-reopened.png":"chart-closed.png");
            EndDrawing();
        }
        Voyage pricing;
        if(!restore_book(data/"Branches"/"source-1",pricing.book)||!pricing.tomorrow())return 118;
        auto checkOffer=[&](const char* name,int selected) {
            BeginDrawing();
            ClearBackground({10,19,26,255});
            ledger_ui(ui,pricing,selected,true);
            captured &= capture(data,name);
            EndDrawing();
        };
        Voyage failed;
        auto lossFrame=[&](const char* name) {
            BeginDrawing();
            ClearBackground({10,19,26,255});
            ledger_ui(ui,failed,failed.book.assignedBuyer,true);
            captured &= capture(data,name);
            EndDrawing();
        };
        auto creditDir=data/"Cycle"/"Credit";
        if(!restore_book(creditDir,failed.book)||!failed.tomorrow()||failed.book.failure!=1)return 152;
        lossFrame("debt-loss.png");
        failed=Voyage{};
        if(!restore_book(creditDir/"Rush",failed.book)||!failed.tomorrow())return 153;
        failed.decision(3);failed.decision(1);failed.decision(2);failed.file_result();
        if(failed.book.failure!=2)return 154;
        lossFrame("rush-loss.png");
        checkOffer("orders-return.png",1);
        pricing=Voyage{};
        pricing.book.heat=3;pricing.book.wall=8;
        checkOffer("orders-inspection.png",1);
        pricing.book.assign(1,Work::Shop);
        checkOffer("orders-short.png",1);
        auto shot=[&](const char* name,Vector3 pos,Vector3 target,int actors=0,bool hud=false,float time=7.f) {
            BeginDrawing();
            painter.draw(view,{pos,target,{0,1,0},48,CAMERA_PERSPECTIVE},time,actors);
            if(hud) {
                power_status(ui,view);
                weather_hud(ui,view);
                std::string verb=view.action(0);
                if(!verb.empty()) {
                    DrawRectangle(472,604,356,45,{6,13,18,230});
                    DrawTextEx(ui,TextFormat("E   %s",verb.c_str()),{515,616},21,1,RAYWHITE);
                }
            }
            captured &= capture(data,name);
            EndDrawing();
        };
        shot("dock-before.png",{-12,10,-21},{5,5,1});
        for(int branch:{4,1,3}){
            view=Voyage{};
            if(!restore_book(data/"Inquiries"/std::to_string(branch),view.book))return 159;
            auto shipment=trace(view.book,chart_record(view.book,false));
            if(shipment.code!=70012||shipment.recovery!=2||shipment.handoff!=(branch==3?0:2))return 160;
            shot(branch==4?"desk-closed.png":branch==1?"desk-open.png":"desk-unknown.png",
                {.29f,3.46f,3.42f},{.56f,3.48f,8.94f});
            if(branch==4) {
                view.crew[0].heading=PI;
                auto cam=follow(view,0,PI,.09f);
                shot("desk-player.png",cam.position,cam.target,1,true);
            }
        }
        for(int branch:{4,1}){
            view=Voyage{};
            view.online=branch==4?3:1;
            if(!restore_book(data/"Inquiries"/std::to_string(branch),view.book)||!view.tomorrow())return 129;
            shot(branch==4?"lane-closed.png":"lane-open.png",{4,3.5f,-39.7f},{1.68f,2.2f,-45.25f});
        }
        view=Voyage{};
        if(!restore_book(data/"Votes"/"2",view.book))return 33;
        view.book.settled=false;view.book.day=9;view.book.waveBonus=0;
        shot("dock-after.png",{-12,10,-21},{5,5,1});
        shot("workbench.png",{10.9f,7.65f,.25f},{13.5f,6.55f,4.6f});
        shot("shop.png",{14.6f,11.45f,.3f},{11.46f,10.29f,5.25f});
        shot("wreck.png",{5.8f,3.75f,-34.6f},{0,2.7f,-44});
        {
            auto saved=view;
            view=Voyage{};
            view.tick(0,{.start=true},.016f);
            view.crew[1].zone=Zone::Wreck;view.crew[1].pos={-1.2f,1.2f,-42.7f};
            view.tick(1,{.use=true},.016f);
            shot("rig-attached.png",{.5f,3.6f,-39.65f},{-2.9f,2.39f,-42.7f},0,true);
            view.crew[0].pos={2.6f,1.2f,-2.6f};
            view.tick(0,{.use=true},.016f);view.advance(31);
            view.tick(0,{.use=true},.016f);
            shot("rig-paused.png",{4.7f,6.22f,-18.f},{-.9f,4.66f,-22.85f},0,true);
            view.tick(0,{.use=true},.016f);view.advance(21);
            shot("rig-arrived.png",{-3.8f,3.6f,-8.9f},{1.1f,4.02f,-3.f},1,true);
            view=Voyage{};
            view.crew[1].zone=Zone::Wreck;view.crew[1].pos={-1.2f,1.2f,-42.7f};
            view.tick(1,{.special=true},.016f);
            view.boat={0,.62f,-19.f};view.course=PI;
            shot("rig-winch.png",{6.2f,3.62f,-24.83f},{0,1.4f,-21.7f});
            view=saved;
        }
        shot("old-city.png",{-13.5f,4,-25},{-18,2,-36});
        shot("market.png",{14.8f,3.72f,-26},{19,2,-34.5f});
        shot("machine.png",{-.18f,2.87f,1.11f},{-3.26f,2.34f,3.22f});
        view=Voyage{};
        for(int i=0;i<4;i++){
            view.crew[i].pos={-3.87f+i*1.18f,1.2f,-3.35f};
            view.crew[i].heading=0;
        }
        shot("crew-front.png",{-2.10f,2.6f,-7.16f},{-2.10f,2.12f,-3.35f},15);
        for(auto& actor:view.crew) actor.heading=PI;
        shot("crew-back.png",{-2.10f,2.6f,-7.16f},{-2.10f,2.12f,-3.35f},15);
        view.crew[0].heading=PI*.5f;
        view.crew[0].pos={-3.68f,1.2f,-2.15f};
        view.crew[0].walking=view.crew[0].running=true;
        shot("crew-stride.png",{-3.23f,2.37f,-5.23f},{-3.68f,2.06f,-2.15f},1,false,16.f/2.35f);
        shot("crew-step.png",{-3.23f,2.37f,-5.23f},{-3.68f,2.06f,-2.15f},1,false,16.17f/2.35f);
        view.crew[0].walking=view.crew[0].running=false;
        view.crew[0].carrying=true;
        view.crew[0].pos={11.f,9.2f,3.53f};
        view.crew[0].heading=-.31f;
        view.crew[1].pos={10.72f,9.2f,2.98f};
        view.tick(1,{.use=true},.02f);view.tick(1,{},.32f);
        if(view.crew[1].gesture!=int(Act::Pump)) return 34;
        shot("crew-tools.png",{12.6f,10.87f,.67f},{10.35f,10.13f,2.88f},3);
        shot("tool-contact.png",{10.43f,10.61f,1.06f},{10.28f,10.35f,2.72f},2);
        view.crew[0].pos={-2.22f,1.2f,3.5f};
        view.crew[0].carrying=false;
        view.tick(0,{.use=true},.02f);view.tick(0,{},.29f);
        shot("lever.png",{-2.7f,2.7f,1.48f},{-2.41f,2.42f,3.58f},1);
        view=Voyage{};
        view.crew[0].heading=PI;
        shot("day-counter.png",{1.56f,3.32f,1.63f},{0,2.46f,6.37f},1,true);
        view.shiftSeconds=222;view.book.day=7;view.book.beacon=true;
        view.boat={0,.62f,-16};view.course=PI;view.helm=0;
        auto& pilot=view.crew[0];
        pilot.pos=view.boat;pilot.zone=Zone::Skiff;pilot.driving=true;pilot.heading=PI;
        shot("storm-return.png",{0,4.9f,-22.7f},{0,2.08f,-11.68f},1,true);
        view=Voyage{};
        view.online=3;
        view.tick(0,{.start=true},.016f);
        view.crew[1].zone=Zone::Wreck;
        view.crew[1].pos={-1.3f,1.2f,-42.7f};
        view.tick(1,{.use=true},.016f);
        if(!view.grid.secured)return 121;
        BeginDrawing();
        painter.draw(view,follow(view,1,.75f,.36f),7.f,3);
        contract_ui(ui,view,1);
        power_status(ui,view);
        weather_hud(ui,view);
        captured &= capture(data,"rescue.png");
        EndDrawing();
        view.crew[0].pos={-2,1.2f,3.5f};
        view.tick(0,{.use=true},.016f);
        view.advance(4);
        view.crew[0].pos={2.6f,1.2f,-2.6f};
        view.tick(0,{.use=true},.016f);
        view.advance(6);
        view.crew[0].pos={2,1.2f,3.5f};
        view.tick(0,{.special=true},.016f);
        if(!view.job.battery||!view.grid.press_paused()||!view.grid.crane_running(true))return 122;
        view.crew[0].pos={2.6f,1.2f,-2.6f};
        shot("battery-handoff.png",{1.1f,3.27f,-.61f},{3.54f,2.36f,-2.6f},3,true);
        view.crew[0].pos={-2,1.2f,3.5f};
        view.tick(0,{.use=true},.016f);
        view.advance(13);
        if(view.outage()||view.grid.crane!=19||view.grid.press!=17)return 123;
        view.crew[0].pos={2.6f,1.2f,-2.6f};
        shot("battery-parallel.png",{1.1f,3.27f,-.61f},{3.54f,2.36f,-2.6f},3,true);
        view.advance(34);
        view.tick(0,{.finish=1},.016f);
        for(int step=0;step<2;++step){
            if(step==1){view.tick(1,{.finish=1},.016f);view.advance(.016f);}
            if(view.job.ended!=bool(step)||view.job.remaining<32)return 130;
            BeginDrawing();
            painter.draw(view,follow(view,1,.75f,.36f),7.f,3);
            power_status(ui,view);
            contract_ui(ui,view,1);
            captured &= capture(data,step?"rush-early.png":"rush-vote.png");
            EndDrawing();
        }
        view=Voyage{};
        view.shiftSeconds=224;view.book.day=7;
        view.crew[0].pos={13.5f,5.2f,3.01f};
        view.crew[0].heading=PI;
        view.operate(0,1);view.advance(15);
        view.grid.switch_to(2);
        if(!view.outage()||view.darkness()<.95f||view.rainfall()<.95f) return 35;
        shot("blackout.png",{11,7.14f,.24f},{13.65f,6.54f,3.64f},1,true);
        view=Voyage{};
        view.book.heat=3;
        if(!view.book.work()||!view.book.ship(1)||!view.book.settle()||!view.book.inspected) return 36;
        shot("inspection.png",{1.56f,3.32f,1.63f},{0,2.46f,6.37f},1,true);
    }
    journal.leave(GetTime(),world,false);
    painter.release();
    if (ui.texture.id!=GetFontDefault().texture.id) UnloadFont(ui);
    CloseWindow();
    log << "exit | cjk=" << chinese << " | capture=" << captured << std::endl;
    return smoke && (!captured || !chinese) ? 3 : 0;
}
}
int main(int argc,char** argv) {
    try {
        if(argc==4&&std::string(argv[1])=="--performance"){
            ek::Performance perf(std::stoi(argv[2]),std::stoi(argv[3]));
            return ek::run(false,false,nullptr,&perf);
        }
        if(argc==3&&std::string(argv[1])=="--performance-peer") return ek::performance_client(std::stoi(argv[2]));
        if((argc==6||argc==7)&&std::string(argv[1])=="--passage"){
            ek::Passage run(std::stoi(argv[2]),std::stoi(argv[3]),std::stoi(argv[4]),std::stoi(argv[5]),
                argc==7?std::stoi(argv[6]):2);
            return ek::run(false,false,&run);
        }
        if(argc==2&&std::string(argv[1])=="--interface-test") return ek::run(false,true);
        if(argc==2&&std::string(argv[1])=="--menu-test") return ek::run(false,false,nullptr,nullptr,false,0,true);
        if(argc==2&&std::string(argv[1])=="--save-ui-test") return ek::run(false,false,nullptr,nullptr,true);
        if(argc==3&&std::string(argv[1])=="--refusal-ui-test"){
            int port=std::stoi(argv[2]);
            if(port<1024||port>65535)return 151;
            return ek::run(false,false,nullptr,nullptr,false,port);
        }
        if(argc==2&&std::string(argv[1])=="--settings-write") return ek::preferences_test(false);
        if(argc==2&&std::string(argv[1])=="--settings-read") return ek::preferences_test(true);
        if(argc==2&&std::string(argv[1])=="--audio-test") return ek::acoustics_test();
        if(argc==3&&std::string(argv[1])=="--relay-test") return ek::relay_service(std::stoi(argv[2]),true);
        if(argc==3&&std::string(argv[1])=="--relay-recovery-test")return ek::relay_recovery_test(std::stoi(argv[2]));
        if(argc==4&&std::string(argv[1])=="--relay-passage")
            return ek::relay_service(std::stoi(argv[2]),true,std::stoi(argv[3]));
        if(argc==2&&std::string(argv[1])=="--relay") return ek::relay_service(27078,false);
        if(argc==3&&std::string(argv[1])=="--invite-test") return ek::invite_test(std::stoi(argv[2]));
        if(argc==2 && std::string(argv[1])=="--save-test") return ek::save_test(false);
        if(argc==2 && std::string(argv[1])=="--restore-test") return ek::save_test(true);
        if(argc==2 && std::string(argv[1])=="--recovery-test") return ek::recovery_test();
        if(argc==4 && std::string(argv[1])=="--room-test")
            return ek::room_test(argv[2],std::stoi(argv[3]));
        if(argc==5 && std::string(argv[1])=="--fleet")
            return ek::fleet_test(std::stoi(argv[2]),std::stoi(argv[3]),std::stoi(argv[4]));
        return ek::run(argc>1 && std::string(argv[1])=="--smoke");
    }
    catch(const std::exception&) { return 10; }
}
