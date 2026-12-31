#pragma once
#include "session.hpp"
#include "portable.hpp"
#include <chrono>
#include <fstream>

namespace ek {
struct Performance {
    using Clock=std::chrono::steady_clock;
    Clock::time_point launched=Clock::now();
    int scene,port;
    fs::path dir;
    std::ofstream log;
    std::vector<double> ms;
    double start=0,previous=0,sampling=0;
    bool prepared=false;
    Performance(int scenario,int tcp);
    bool open(Session& net);
    bool arrange(Voyage& g,const Session& net,float& yaw);
    bool finish_frame();
};
int performance_client(int port);
}
