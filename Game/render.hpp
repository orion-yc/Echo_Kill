#pragma once
#include "voyage.hpp"
#include "rlgl.h"
#include <filesystem>

namespace ek {
struct GeometryCache {
    rlRenderBatch batch{};
    int count=0,variant=-1;
    void begin();
    void end(int key);
    void draw(Shader program) const;
    void release();
};
struct Painter {
    Shader surfaces{}, sea{}, depth{}, sky{};
    Model ocean{};
    RenderTexture2D shadow{};
    Texture2D steel[3]{};
    mutable GeometryCache structure,district,actors;
    Font signFont{};
    mutable RenderTexture2D dispatch{};
    mutable std::array<int,10> manifest{};
    void update_dispatch(const Ledger& b) const;
    void draw_dispatch(const Ledger& b) const;
    void init(Font font,int quality=1);
    void detail(int quality);
    void release();
    void draw(const Voyage& g, Camera3D camera, float t, int count,float endTime=0) const;
};
void tug_hull();
void lower_quarter(float age);
Vector3 escape_skiff(float age);
Camera3D departure_camera(int route,float age);
void weather_fx(const Voyage& g,const Camera3D& camera,float t);
void weather_hud(Font font,const Voyage& g);
void indicators(const Voyage& g,float t);
void fittings(const Voyage& w);
void buoys(float t);
void industry(const Voyage& w);
void instruments(const Voyage& w,float t);
void skyline(float t,bool lit,bool moving);
void dock_base();
void dispatch_desk();
void returned_crate();
void worker(Vector3 pos,float yaw,float speed,int seat,bool carrying,int gesture=0,float phase=0,bool driving=false,float cycle=0);
void boat_model(Vector3 pos,float heading,float time);
void cargo(Vector3 center);
void dock_model(const Voyage& world);
void lift_model(const Lift& l);
void shop_model(const Voyage& w,float t);
void market_ui(Font ui,const Ledger& b,bool remote);
void market_model(const Ledger& b);
void routes_ui(Font font,const Ledger& b);
void finale_ui(Font ui,const Voyage& g,int seat);
bool destiny_check(std::string& report);
void bench_ui(Font ui,const Voyage& g);
bool bench_check(std::string& report);
bool upgrade_check(std::string& report);
void wreck_model();
void rigging_base();
void rigging_model(const Voyage& world);
bool rigging_check(std::string& result);
Font load_ui();
bool capture(const std::filesystem::path& dir,const char* name);
void team_status(Font ui,const Voyage& g,unsigned mask,int local);
void power_status(Font ui,const Voyage& world);
void ledger_ui(Font ui,const Voyage& g,int selected,bool host);
}
