#include "render.hpp"
#include "settings.hpp"
#include "trace.hpp"
#include <stdexcept>

namespace ek {
namespace {
constexpr Color iron{43,52,53,255},brass{184,123,52,255},steel{130,137,125,255};
constexpr Color bone{229,217,180,255},ink{23,40,43,255},amber{251,181,81,255},
    mint{120,223,194,255},red{255,121,90,255},dim{155,177,173,255};
void bolt(float x,float y,float z,float r) {
    DrawCylinderEx({x,y,z},{x,y,z-.025f},r,r*.87f,8,steel);
}
}

void dispatch_desk() {
    DrawCube({.77f,3.7f,9.067f},5.02f,2.62f,.198f,iron);
    for(float x:{-1.685f,3.225f}) {
        DrawCube({x,3.7f,8.94f},.11f,2.61f,.12f,brass);
        for(float y:{2.5f,3.7f,4.9f})bolt(x,y,8.87f,.032f);
    }
    for(float y:{2.45f,4.95f})DrawCube({.77f,y,8.94f},4.8f,.096f,.12f,steel);
    for(float x:{-.61f,2.15f}) {
        DrawCube({x,5.f,8.77f},1.31f,.1f,.38f,iron);
        DrawCube({x,4.94f,8.71f},1.11f,.047f,.088f,{255,189,96,255});
    }
    // Bound ledgers, brass corner guards and a pen cup on the clear side.
    for(int i=0;i<3;i++) {
        float x=-1.85f+.055f*i,y=2.353f+i*.065f;
        DrawCube({x,y,6.55f},.53f,.063f,.62f,i==1?iron:Color{110,55,31,255});
        DrawCube({x-.02f,y,6.551f},.47f,.04f,.628f,{210,194,145,250});
        DrawCube({x+.16f,y,6.224f},.027f,.06f,.025f,brass);
    }
    DrawCylinder({-1.24f,2.325f,6.73f},.087f,.079f,.18f,14,steel);
    for(int i=-1;i<=1;i++)
        DrawCylinderEx({-1.24f,2.36f,6.73f},{-1.24f+.115f*i,2.66f+.034f*i,6.7f},
                       .012f,.011f,7,i?brass:iron);
}
void returned_crate() {
    DrawCube({1.35f,2.694f,6.39f},1.19f,.7f,.81f,{90,94,68,255});
    for(float y:{2.365f,3.018f})
        DrawCube({1.35f,y,6.39f},1.23f,.077f,.86f,iron);
    for(float x:{.866f,1.834f}){
        DrawCube({x,2.694f,6.39f},.083f,.738f,.888f,brass);
        for(float y:{2.454f,2.919f})bolt(x,y,5.94f,.027f);
        DrawCube({x,2.747f,5.935f},.126f,.18f,.05f,iron);
        DrawCube({x,2.77f,5.892f},.064f,.103f,.04f,steel);
    }
    DrawCube({1.35f,2.68f,5.979f},.84f,.326f,.054f,iron);
}

void Painter::update_dispatch(const Ledger& b) const {
    auto s=trace(b,chart_record(b,false));
    auto effects=trade_effects(b);
    const std::array<int,10> state{b.day,b.port,s.code,s.recovery,s.handoff,int(s.action),
        effects.passage,effects.trust,prefs.keys[Chart],prefs.keys[Book]};
    if(dispatch.id&&manifest==state)return;
    if(!dispatch.id) {
        dispatch=LoadRenderTexture(1536,1024);
        if(!IsRenderTextureValid(dispatch))throw std::runtime_error("dispatch board");
    }
    manifest=state;
    BeginTextureMode(dispatch);
    ClearBackground(ink);
    auto text=[&](const char* str,float x,float y,float size,Color c) {
        DrawTextEx(signFont,str,{x,y},size,2,c);
    };
    DrawRectangleGradientV(0,0,1536,768,{38,67,69,255},{16,32,35,255});
    for(int x=0;x<1536;x+=64)DrawRectangle(x,0,2,768,{127,171,158,40});
    for(int y=0;y<768;y+=64)DrawRectangle(0,y,1536,2,{127,171,158,40});
    for(int n=1;n<5;n++)DrawRing({180,380},n*74.f,n*74.f+2,0,360,72,{148,179,151,63});
    for(int i=0;i<3;i++){
        float y=192+i*158.f;
        bool active=s.buyer==i;
        if(!i&&b.port==1)continue;
        Vector2 pin{580,y};
        DrawLineEx({180,380},pin,active?12:5,active?amber:Color{90,112,110,255});
        DrawCircleV(pin,active?27:16,active?amber:dim);
        if(active)DrawRing(pin,37,41,0,360,36,amber);
        text(buyer_name(i),498,y+41,58,active?amber:dim);
        if(!active||!s.recovery)continue;
        Color line=s.action==Inquiry::Accuse&&s.buyer==1?red:s.handoff?mint:dim;
        if(s.handoff)DrawLineEx(pin,{1300,y},9,line);
        else for(int x=626;x<1288;x+=62)DrawRectangle(x,int(y)-4,31,8,line);
        DrawRectangle(887,int(y)-17,34,34,line);
        DrawCircle(1300,int(y),22,line);
        DrawRing({1300,y},38,43,0,360,36,line);
        text(handoff_name(s.handoff),792,y+41,54,line);
        text(site_name(s.recovery),1150,y+41,54,bone);
    }
    DrawCircle(180,380,41,amber);
    text("07",145,343,62,ink);
    text(b.port==1?"孤岛":b.port==2?"病船":"七号泊位",69,444,55,bone);
    DrawRectangle(0,0,1536,121,ink);
    text(TextFormat("第 %02d 天",b.day),45,24,64,bone);
    text(effects.passage<0?"救援停航":effects.passage?"救援通行":"航线待核实",
         366,22,67,effects.passage<0?red:effects.passage?mint:dim);
    text(s.code?TextFormat("%s  %05d",s.recovery?"寻回旧箱":"出货批号",s.code):"等待首单",
         885,13,77,amber);
    DrawRectangle(0,120,1536,5,brass);
    DrawRectangle(0,640,1536,128,ink);
    text(TextFormat("街坊信任 %+d",effects.trust),43,672,57,dim);
    text(s.recovery?inquiry_name(s.action):"港务处",716,672,57,bone);
    text(prefs.hint(s.code?"M  港图":"B  账本").c_str(),1080,672,55,amber);
    DrawRectangle(0,768,768,256,bone);
    DrawRectangle(20,786,728,76,{143,61,29,255});
    text(TextFormat("D%02d    /    %s",s.sourceDay,buyer_name(s.buyer)),73,790,62,bone);
    text(TextFormat("NO. %05d",s.code),65,855,142,ink);
    EndTextureMode();
    GenTextureMipmaps(&dispatch.texture);
    SetTextureFilter(dispatch.texture,TEXTURE_FILTER_TRILINEAR);
}

void Painter::draw_dispatch(const Ledger& b) const {
    rlSetTexture(dispatch.texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    rlNormal3f(0,0,-1);
    auto sign=[](float x,float y,float z,float width,float height,float u,float v,float top){
        rlTexCoord2f(0,top);rlVertex3f(x,y,z);
        rlTexCoord2f(0,v);rlVertex3f(x,y-height,z);
        rlTexCoord2f(u,v);rlVertex3f(x-width,y-height,z);
        rlTexCoord2f(u,top);rlVertex3f(x-width,y,z);
    };
    sign(3.17f,4.9f,8.95f,4.8f,2.4f,1,.25f,1);
    if(returned_on(b,b.day))sign(1.748f,2.813f,5.944f,.796f,.266f,.5f,0,.25f);
    rlEnd();
    rlSetTexture(0);
}
}
