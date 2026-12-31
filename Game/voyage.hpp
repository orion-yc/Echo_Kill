#pragma once
#include "raylib.h"
#include "economy.hpp"
#include <array>
#include <string>
#include <vector>

namespace ek {
enum class Zone : int { Yard, Skiff, Wreck, OldCity, Market };
enum class Act { None, Board, Dock, Land, Collect, Deliver, Press, Crane, Cable, Lift, Call, Pump, Desk, Signal, Bench, OldPier, Search, Rescue, Market };
struct Lift {
    float y=1.2f,goal=1.2f;
    unsigned riders=0;
    bool moving() const {return y!=goal;}
    static bool inside(Vector3 p) {return p.x>=8.2f&&p.x<=11.2f&&p.z<=-2.f&&p.z>=-4.5f;}
    static float level(int n){return 1.2f+n*4;}
};
struct Power {
    static constexpr float pressTime=48.f, craneTime=52.f;
    // Feed 0 is disconnected, 1 drives the press, 2 powers the dock crane.
    int feed=0, scrap=2, goods=0;
    float press=0, crane=0;
    bool paid=false, secured=false, recovered=false;
    bool press_running() const {return feed==1&&paid&&press<pressTime;}
    bool crane_running(bool battery) const {return secured&&!recovered&&(feed==2||battery);}
    bool press_paused() const {return paid&&press<pressTime&&feed!=1;}
    bool crane_paused(bool battery) const {return secured&&!recovered&&!crane_running(battery);}
    void switch_to(int machine);
    void advance(float dt,bool battery=false);
};
struct Contract {
    bool campaign=false,reserved=false;
    unsigned finishVotes=0;
    int phase=0,plan=0;
    bool live=false, ended=false, extended=false, battery=false, order=false;
    int cash=8, wall=5, core=-1;
    float remaining=90;
};
enum class Secondary { None, Delay, Battery, Strip, Store };
struct Block { float left, nearZ, right, farZ, bottom, top; };
inline constexpr Block solids[] = {
    {-5.2f,0,-4.94f,9.4f,1.2f,5.5f}, {4.94f,0,5.2f,9.4f,1.2f,5.5f},
    {-5,9.2f,5,9.5f,1.2f,5.5f}, {-5,0,-1.45f,.25f,1.2f,5.5f},
    {1.45f,0,5,.25f,1.2f,5.5f}, {-1.45f,0,1.45f,.25f,4.1f,5.5f},
    {-5.2f,-.25f,5.2f,9.5f,5.5f,5.75f},
    {-2.4f,6.0f,2.4f,7.1f,1.2f,2.25f}, {-4.8f,2,-3,4.9f,1.2f,3.3f},
    {3,2,4.8f,4.9f,1.2f,3.3f}, {3.6f,-3.8f,5,-2.4f,1.2f,6},
    {5.09f,1.15f,5.31f,9.5f,1.2f,3.42f},
    {5.2f,9.22f,7,9.5f,1.2f,3.42f},
    {-3.9f,-49,3.9f,-46,1.2f,4.6f}, {-3.8f,-44,-2,-41.4f,1.2f,3},
    {7,-2,17,9.5f,4.97f,5.2f},{7,-4.5f,8.2f,-2,4.97f,5.2f},
    {11.2f,-4.5f,17,-2,4.97f,5.2f},
    {7,-2,17,9.5f,8.97f,9.2f},{7,-4.5f,8.2f,-2,8.97f,9.2f},
    {11.2f,-4.5f,17,-2,8.97f,9.2f},
    {7,-4.5f,17,9.5f,12.92f,13.2f},
    {7,9.17f,17,9.5f,1.2f,13},{6.95f,.9f,7.16f,9.2f,1.2f,13},
    {6.95f,-4.5f,7.16f,.9f,4.98f,13},
    {12,3.9f,15,5.65f,5.2f,7.3f},{11.8f,5.6f,15.6f,6.8f,9.2f,10.25f},
    {7.9f,2.1f,9.55f,3.5f,9.2f,11.2f}
    ,{13.7f,-4.1f,15.2f,-3.5f,9.2f,10.6f}
};
struct Mariner {
    Vector3 pos{0,1.2f,4.9f};
    Zone zone = Zone::Yard;
    float heading = 0;
    bool carrying = false;
    bool walking = false;
    bool driving = false;
    Vector3 mark{};
    float markTime=0;
    Vector3 lastStep{};
    int gesture=0;
    float actionTime=0;
    bool running=false;
};
inline Mariner arrival(int seat) {
    Mariner worker;
    worker.pos.x=seat==1?-1.f:seat==2?1.f:seat==3?2.f:0.f;
    return worker;
}
struct Controls {
    float forward=0, side=0, yaw=0;
    bool use=false, run=false, drop=false, ping=false, special=false, start=false;
    int duty=-1,day=0;
    int ballot=-1,ready=-1,pause=-1;
    bool barter=false;
    int machine=0;
    int finish=-1;
};
struct Council {
    std::array<int,4> votes{0,0,0,0};
    unsigned ready=0,pause=0;
    int winner(unsigned present) const;
    bool approved(unsigned present) const {return present==1 || (ready&present)==present;}
    bool paused(unsigned present) const {return present!=1 && (pause&present)==present;}
    void apply(unsigned present,int seat,const Controls& cmd,Ledger& book);
};
int controller(int worker,unsigned present);
unsigned assigned_to(int seat,unsigned present);
struct Voyage {
    float shiftSeconds=0;
    bool outage() const;
    float darkness() const;
    float rainfall() const;
    Lift lift;
    void move_lift(float dt);
    void use_lift(int seat,bool down);
    void operate(int seat,int command);
    void run_queue();
    unsigned online=1;
    unsigned held=0;
    std::array<float,4> stalled{};
    void assistants(float dt);
    void possess(int index);
    const char* status(int worker) const;
    Council council;
    Ledger book;
    Power grid;
    Contract job;
    std::array<Mariner,4> crew{arrival(0),arrival(1),arrival(2),arrival(3)};
    Vector3 boat{0,.62f,-7.0f};
    float course=0, speed=0;
    int helm=-1, delivered=0;
    int landed=0;
    bool tow=false, rigAwarded=false;
    void unload_rig();
    void second_week();
    void decision(int option);
    void file_result();
    bool elect();
    bool at_goal(int seat) const;
    bool final_action(int seat,bool alternative);
    bool release_stock();
    Vector3 parcel{1.6f,1.2f,-43};
    int owner=-1;
    bool rescue_open() const;
    Act target(int seat) const;
    bool can_begin() const;
    bool can_finish() const;
    Secondary alternative(int seat) const;
    void extra(int seat);
    void advance(float dt);
    bool tomorrow();
    std::string action(int seat) const;
    void tick(int seat, Controls pad, float dt);
};
Camera3D follow(const Voyage& game, int seat, float yaw, float pitch);
bool route_check(std::string& result, std::vector<Voyage>& frames);
bool handling_check(std::string& result);
bool power_check(std::string& result);
bool contract_check(std::string& result);
bool assignment_check(std::string& report);
bool vote_check(std::string& report);
bool lift_check(std::string& report);
bool tow_check(std::string& report);
bool companion_check(std::string& report);
bool incident_check(std::string& report);
bool expansion_check(std::string& report);
bool ending_check(std::string& report);
bool shop_check(std::string& report);
bool bench_check(std::string& report);
float deck(Vector3 pos);
}
