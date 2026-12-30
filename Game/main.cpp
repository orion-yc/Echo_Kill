#include "portable.hpp"
#include "render.hpp"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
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
    auto f = LoadFontEx(path.c_str(),56,all.data(),int(all.size()));
    if (f.texture.id) SetTextureFilter(f.texture,TEXTURE_FILTER_BILINEAR);
    return f;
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

int run(bool smoke) {
    auto data = init_storage(smoke);
    std::ofstream log(data/"boot.log",std::ios::app);
    log << "Echo_Kill | offline | " << data << std::endl;
    if (!log) return 1;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | (smoke ? FLAG_WINDOW_HIDDEN : 0));
    InitWindow(1280,720,"Echo_Kill");
    if (!IsWindowReady()) return 2;
    SetTargetFPS(60);
    auto ui = load_ui();
    const bool chinese = GetGlyphInfo(ui,0x9508).value == 0x9508;
    SetExitKey(KEY_NULL);
    Painter painter;
    painter.init();
    if(painter.surfaces.id==rlGetShaderIdDefault() || painter.sea.id==rlGetShaderIdDefault()) return 4;
    Voyage world;
    bool menu=true;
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
    }
    int frame=0;
    bool captured=false;
    while (!WindowShouldClose()) {
        float t=float(GetTime());
        if (IsKeyPressed(KEY_ESCAPE)) {
            if(menu) break;
            menu=true;
            EnableCursor();
        }
        if(menu && (IsKeyPressed(KEY_ENTER)||(smoke && frame==4))) {
            menu=false;
            if(!smoke) DisableCursor();
        }
        if (smoke && frame>=8) {
            world=shots.at(frame-8);
            yaw=world.crew[0].driving ? world.course : world.crew[0].heading;
        }
        const auto& me=world.crew[0];
        if(!menu && !smoke) {
            auto d=GetMouseDelta();
            yaw+=d.x*.003f;
            pitch=std::clamp(pitch+d.y*.0028f,-.3f,1.13f);
            bool at_helm=me.driving;
            float course=world.course;
            world.tick(0,{float(IsKeyDown(KEY_W)-IsKeyDown(KEY_S)),float(IsKeyDown(KEY_D)-IsKeyDown(KEY_A)),
                yaw,IsKeyPressed(KEY_E),IsKeyDown(KEY_LEFT_SHIFT),IsKeyPressed(KEY_SPACE),
                IsKeyPressed(KEY_Q)},std::min(GetFrameTime(),.05f));
            if (me.driving!=at_helm) yaw=me.driving?world.course:me.heading;
            else if (me.driving) yaw+=world.course-course;
        }
        BeginDrawing();
        Camera3D cam=menu ? Camera3D{{-9,4.9f+.08f*sinf(t),-13},{4,2,0},{0,1,0},52,CAMERA_PERSPECTIVE} :
            follow(world,0,yaw,pitch);
        painter.draw(world,cam,t,1);
        auto label = [&](const char* text,float x,float y,float size,Color c) {
            DrawTextEx(ui,text,{x,y},size,2,c);
        };
        const Color amber{255,167,69,255};
        if(menu) {
            DrawRectangleGradientH(0,0,900,720,{6,15,19,248},{6,15,19,0});
            DrawRectangle(78,180,42,4,amber);
            label("SECTOR   07    /    DRY DOCK",78,201,18,amber);
            label("Echo_Kill",72,236,88,RAYWHITE);
            label("锈潮作坊：七号泊位",78,352,32,{225,232,225,255});
            DrawRectangle(78,467,310,51,amber);
            label("ENTER    登上七号泊位",96,480,23,{21,27,29,255});
            label("ESC   /   退出游戏",78,638,18,RAYWHITE);
            if(smoke && frame==2) capture(data,"title.png");
        } else {
            DrawRectangleGradientH(0,0,520,126,{8,17,21,230},{8,17,21,0});
            DrawRectangle(30,33,4,58,amber);
            label("07    /    首航回收",51,34,17,amber);
            const char* task=world.delivered ? "封箱已入库" :
                me.driving ? (me.carrying?"沿双灯返航，靠近码头":"驶向高桅灯，靠近沉船") :
                me.carrying ? (me.zone==Zone::Wreck?"搬箱回艇":"将封箱送到柜台") :
                me.zone==Zone::Wreck ? "寻找带有批签的封箱" : "走到双灯之间，登上小艇";
            label(task,50,63,24,RAYWHITE);
            auto action=world.action(0);
            if(!action.empty()) {
                DrawRectangle(520,554,240,49,{11,20,25,240});
                label("E",545,565,25,amber);
                label(action.c_str(),589,566,22,RAYWHITE);
            }
            DrawRectangleGradientV(0,622,1280,98,{5,11,14,0},{5,11,14,242});
            label(me.driving ? "W S  油门与倒车      A D  转向      E  靠岸" :
                "WASD  移动    SHIFT  快走    鼠标  环顾    E  互动    空格  放下    Q  标记",35,673,17,RAYWHITE);
            label("ESC   菜单",1112,673,17,RAYWHITE);
        }
        if (smoke && frame==6) captured=capture(data);
        if (smoke && frame>=8)
            captured &= capture(data,TextFormat("trip-%02d.png",frame-8));
        EndDrawing();
        if (smoke && ++frame>=8+int(shots.size())) break;
    }
    painter.release();
    if (ui.texture.id!=GetFontDefault().texture.id) UnloadFont(ui);
    CloseWindow();
    log << "exit | cjk=" << chinese << " | capture=" << captured << std::endl;
    return smoke && (!captured || !chinese) ? 3 : 0;
}
}
int main(int argc,char** argv) {
    try { return ek::run(argc>1 && std::string(argv[1])=="--smoke"); }
    catch(const std::exception&) { return 10; }
}
