#pragma once
#include "raylib.h"
#include "economy.hpp"
#include <array>
#include <string>
#include <vector>

namespace ek {
enum class Zone : int { Yard, Skiff, Wreck };
enum class Act { None, Board, Dock, Land, Collect, Deliver, Press, Crane, Cable };
struct Power {
    static constexpr float pressTime=48.f, craneTime=52.f;
    // Feed 0 is disconnected, 1 drives the press, 2 powers the dock crane.
    int feed=0, scrap=2, goods=0;
    float press=0, crane=0;
    bool paid=false, secured=false, recovered=false;
    void switch_to(int machine);
    void advance(float dt,bool battery=false);
};
struct Contract {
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
};
struct Controls {
    float forward=0, side=0, yaw=0;
    bool use=false, run=false, drop=false, ping=false, special=false, start=false;
    int duty=-1,day=0;
    int ballot=-1,ready=-1,pause=-1;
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
    unsigned online=1;
    Council council;
    Ledger book;
    Power grid;
    Contract job;
    std::array<Mariner,4> crew{};
    Vector3 boat{0,.62f,-7.0f};
    float course=0, speed=0;
    int helm=-1, delivered=0;
    Vector3 parcel{1.6f,1.2f,-43};
    int owner=-1;
    Act target(int seat) const;
    bool can_begin() const;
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
float deck(Vector3 pos);
}
