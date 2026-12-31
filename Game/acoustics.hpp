#pragma once
#include "voyage.hpp"

namespace ek {
struct Levels {
    int master=75, environment=65, equipment=80, signals=85;
    bool operator==(const Levels&) const=default;
};
class Soundscape {
    AudioStream stream{};
    float gesture[4]{}, mark[4]{};
    Vector3 impact{};
    bool active=false, pressing=false, lifting=false;
    int lastDay=0;
    bool lastSettled=false;
public:
    bool start();
    void listen(const Voyage& world,int seat,float yaw,const Levels& levels,bool quiet);
    ~Soundscape();
};
int acoustics_test();
}
