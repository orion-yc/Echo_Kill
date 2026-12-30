#include "portable.hpp"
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
    auto glyphs = LoadCodepoints("锈潮作坊七号泊位：防波堤·进入船坞退出游戏港区雨夜电力正常", &n);
    std::set<int> codes(glyphs, glyphs+n);
    UnloadCodepoints(glyphs);
    for (int i = 32; i < 127; ++i) codes.insert(i);
    std::vector<int> all(codes.begin(),codes.end());
    auto f = LoadFontEx(path.c_str(),56,all.data(),int(all.size()));
    if (f.texture.id) SetTextureFilter(f.texture,TEXTURE_FILTER_BILINEAR);
    return f;
}

bool capture(const fs::path& dir) {
    rlDrawRenderBatchActive();
    Image shot = LoadImageFromScreen();
    if (!IsImageValid(shot)) return false;
    const auto color = GetImageColor(shot,0,0);
    int varied = 0;
    for (int y=0; y<shot.height; y+=12) for (int x=0; x<shot.width; x+=12)
        varied += ColorToInt(GetImageColor(shot,x,y)) != ColorToInt(color);
    int bytes=0;
    auto png = ExportImageToMemory(shot, ".png", &bytes);
    std::ofstream file(dir/"view.png",std::ios::binary);
    if (png) file.write(reinterpret_cast<char*>(png),bytes);
    MemFree(png);
    UnloadImage(shot);
    return varied > 200 && bytes > 0 && file.good();
}

void draw_harbor(float clock);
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
    int frame=0;
    bool captured=false;
    while (!WindowShouldClose()) {
        BeginDrawing();
        draw_harbor(float(GetTime()));
        DrawRectangleGradientH(0,0,920,720,{6,15,19,245},{6,15,19,0});
        auto label = [&](const char* text,float x,float y,float size,Color c) {
            DrawTextEx(ui,text,{x,y},size,2,c);
        };
        const Color amber{255,167,69,255};
        DrawRectangle(78,180,42,4,amber);
        label("SECTOR   07    /    DRY DOCK",78,201,18,amber);
        label("Echo_Kill",72,236,88,RAYWHITE);
        label("锈潮作坊：七号泊位",78,352,32,{225,232,225,255});
        label("ESC   /   退出游戏",78,638,18,RAYWHITE);
        if (smoke && frame==6) captured=capture(data);
        EndDrawing();
        if (smoke && ++frame>=8) break;
    }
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
