#pragma once
#include "session.hpp"
#include <filesystem>
#include <fstream>

namespace ek {
// One append-only observation stream per local play session. Never use it to
// drive the simulation or decide which save to restore.
class VoyageJournal {
    std::ofstream file;
    int day=0,seat=0,role=0,phase=0,mode=0,feed=0,stage=0;
    int helm=-1,owner=-1,core=-1;
    unsigned present=0,finishVotes=0;
    double previous=0,elapsed=0,dayTime=0,practiceTime=0;
    bool counting=false,closed=false,battery=false,cable=false,rescue=false;
    bool interrupted=false,started=false,extended=false,reserved=false;
    void row(const char* event,const Voyage& world);
    void clock(double now);
public:
    void open(const std::filesystem::path& root,int replayWeek=0);
    void sample(double now,const Voyage& world,const Session& session,bool playing,bool menu);
    void leave(double now,const Voyage& world,bool lost);
    void reset();
};
}
