#pragma once
#include "session.hpp"
#include "portable.hpp"
#include <fstream>
namespace ek {
// Drives only keyboard input, reading the same snapshots as a local player.
struct Passage {
    int week,count,index,port,plan;
    fs::path data;
    std::ofstream log;
    int prior=0,logged=0,entered=0,nextReport=105;
    double lastPress=-1,start=0,settledAt=0,doneAt=0;
    bool pressSeen=false,craneSeen=false,atSea=false;
    int pilot=2;
    std::string invite;
    bool requested=false,recovered=false;
    double lostAt=0;
    float previousZ=0,previousPress=0;
    int previousCash=0,previousParts=0,previousWall=0;
    int lastStage=-1;
    int setupKey=0,readyStep=0;
    unsigned readySeen=0,withdrawn=0;
    Passage(int w,int n,int id,int tcp,int ending=2);
    int input(const Voyage& g,const Session& net,bool menu,bool entering,bool ledger,bool chart,bool market,bool routes,
              const std::string& address);
};
}
