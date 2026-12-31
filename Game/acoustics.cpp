#include "acoustics.hpp"
#include "portable.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <thread>

namespace ek {
namespace {
constexpr int rate=48000;
enum Source { Water, Rain, Motor, Gears, Pistons, Steam, Siren, Impact, Count };
struct Target {
    std::atomic<float> left{},right{},speed{1},cutoff{1};
    std::atomic<unsigned> strike{};
};
Target mix[Count];
struct Voice {
    float l=0,r=0,phase=0,noise=0,slow=0,filtered=0,burst=0,rpm=1;
    unsigned number=0;
};
Voice voices[Count];
unsigned seed=78409;
float noise(){
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
    return float(seed>>8)*(1.f/8388608)-1;
}
float osc(float t){return sinf(2*PI*t);}

// One audio thread owns every oscillator. Only the targets cross from the game.
void synth(void* buffer,unsigned frames) {
    float* output=static_cast<float*>(buffer);
    std::fill_n(output,2*frames,0.f);
    static constexpr float rates[]={.187f,1.75f,21.f,3.3f,.87f,.49f,1.48f,1.f};
    for(int i=0;i<Count;++i){
        Voice& v=voices[i];
        auto& m=mix[i];
        const float left=m.left,right=m.right,speed=m.speed,cutoff=m.cutoff;
        const unsigned request=m.strike;
        if(request!=v.number) {v.number=request;v.burst=1;v.phase=0;}
        if(left+right+v.l+v.r<.00001f) {v.burst=0;continue;}
        for(unsigned n=0;n<frames;n++) {
            v.l+=(left-v.l)*.0025f; v.r+=(right-v.r)*.0025f;
            v.rpm+=(speed-v.rpm)*.00028f;
            v.phase+=rates[i]*v.rpm/rate;
            if(v.phase>=1) v.phase-=1;
            const float p=v.phase,white=noise();
            v.noise+=.18f*(white-v.noise);
            v.slow+=.009f*(white-v.slow);
            float x=0;
            switch(i){
            case Water: x=(.72f+.24f*osc(p)+.12f*osc(3*p))*(v.slow*4+v.noise*.29f); break;
            case Rain: x=.32f*white+.4f*v.noise+((white>.997f)?1.2f:0.f); break;
            case Motor: x=.4f*osc(2*p)+.22f*osc(4*p)+.11f*osc(9*p)+.28f*v.noise+
                          .34f*expf(-17*p)*osc(7*p);break;
            case Gears: x=(.12f*osc(24*p)+.14f*osc(82*p)+.08f*osc(163*p))*(.74f+.26f*osc(p))+
                          expf(-22*p)*(.7f*osc(39*p)+.43f*white);break;
            case Pistons: x=.27f*osc(119*p+.9f*osc(p))+(.5f+.35f*osc(p))*v.noise+
                            .5f*expf(-12*p)*osc(47*p);break;
            case Steam: x=(.18f+1.18f*expf(-7*p)+v.burst)*(white-v.noise);break;
            case Siren: x=.38f*osc(372*p+12*osc(p))*std::clamp(6.f*osc(p),0.f,1.f);break;
            case Impact: x=v.burst*(.45f*osc(131*p)+.3f*osc(789*p)+white*v.burst*.46f);break;
            }
            v.burst*=i==Steam?.99984f:.99938f;
            v.filtered+=(x-v.filtered)*cutoff;
            output[2*n]+=v.l*v.filtered;
            output[2*n+1]+=v.r*v.filtered;
        }
    }
    for(unsigned n=0;n<2*frames;n++) output[n]/=1.f+std::abs(output[n]);
}
}

bool Soundscape::start() {
    InitAudioDevice();
    if(!IsAudioDeviceReady()) return false;
    stream=LoadAudioStream(rate,32,2);
    if(!IsAudioStreamValid(stream)) { CloseAudioDevice();return false; }
    SetAudioStreamCallback(stream,synth);
    PlayAudioStream(stream);
    active=true;
    return true;
}
Soundscape::~Soundscape() {
    if(active) {
        StopAudioStream(stream);
        UnloadAudioStream(stream);
        CloseAudioDevice();
    }
}
void Soundscape::listen(const Voyage& w,int seat,float yaw,const Levels& levels,bool quiet) {
    auto pos=w.crew[seat].pos;
    const bool sheltered=(fabsf(pos.x)<5.2f&&pos.z>.15f&&pos.z<9.4f)
        ||(pos.x>7&&pos.x<17&&pos.z>-4.5f&&pos.z<9.4f);
    const float scale=levels.master*.0001f*(quiet?.24f:1.f);
    const float outside=scale*levels.environment*(sheltered?.38f:1.f);
    const float machine=scale*levels.equipment;
    const float alert=scale*levels.signals;
    auto place=[&](Source i,Vector3 src,float gain,float pitch=1.f){
        float x=src.x-pos.x,z=src.z-pos.z,dy=fabsf(pos.y-src.y);
        float pan=std::clamp((cosf(yaw)*x+sinf(yaw)*z)/sqrtf(4+x*x+z*z),-.85f,.85f);
        bool across=dy>=3.3f;
        float volume=gain*(across?.54f:1.f)/(1+.021f*(x*x+z*z+dy*dy));
        mix[i].left=volume*sqrtf(1-pan);
        mix[i].right=volume*sqrtf(1+pan);
        mix[i].speed=pitch;
        mix[i].cutoff=across?.074f:(sheltered&&i<=Rain)?.15f:.94f;
    };
    const float rain=w.rainfall(),rpm=std::min(1.f,fabsf(w.speed)/9.f);
    place(Water,pos,(.25f+.29f*rain+.3f*rpm)*outside);
    place(Rain,pos,rain<.2f?0:.34f*rain*outside);
    place(Motor,w.boat,w.helm<0?0:(.39f+.33f*rpm)*machine,1+rpm*1.86f);
    bool press=!w.job.ended&&w.grid.press_running();
    bool crane=!w.job.ended&&w.grid.crane_running(w.job.battery);
    Vector3 bench{13.45f,5.2f,3.72f},pressRoom{-2.81f,1.2f,3.54f};
    Vector3 gear=pos.x>5?bench:pressRoom;
    place(Gears,gear,press?machine*.84f:0,w.book.beacon?.75f:1.f);
    const bool piston=crane||w.lift.moving();
    place(Pistons,w.lift.moving()?Vector3{9.65f,w.lift.y,-3.24f}:Vector3{3.65f,1.2f,-3},
        piston?.58f*machine:0);
    if((pressing&&!press)||(lifting&&!piston)) ++mix[Steam].strike;
    place(Steam,gear,(press?.115f:.042f)*machine);
    pressing=press; lifting=piston;
    const bool alarm=w.outage()||w.book.inspected||(w.job.live&&w.job.remaining<15);
    place(Siren,pos,alarm?.32f*alert:0,w.book.inspected?1.38f:1.f);
    bool strike=lastDay&&(w.book.day!=lastDay||w.book.settled!=lastSettled);
    if(strike) impact=pos;
    lastDay=w.book.day; lastSettled=w.book.settled;
    for(int i=0;i<4;i++){
        const auto& p=w.crew[i];
        if(p.actionTime>gesture[i]||p.markTime>mark[i]){ strike=true;impact=p.pos; }
        gesture[i]=p.actionTime; mark[i]=p.markTime;
    }
    if(w.book.settled||quiet) impact=pos;
    place(Impact,impact,.59f*alert);
    if(strike&&!quiet) ++mix[Impact].strike;
}

static std::atomic<unsigned> mixedFrames{};
static void monitor(void* buffer,unsigned frames) {
    // Check device callback after the mixer, before muting the automated run.
    auto* dst=static_cast<float*>(buffer);
    for(unsigned n=0;n<frames;++n){
        if(fabsf(dst[n])>.0001f) ++mixedFrames;
    }
    std::fill_n(dst,frames*2,0.f);
}

int acoustics_test(){
    const auto dir=init_storage(true);
    std::ofstream report(dir/"audio.log");
    std::vector<float> samples;
    auto segment=[&](const char* name,int frames){
        size_t start=samples.size();
        samples.resize(start+2*frames);
        synth(samples.data()+start,frames);
        double total=0,l=0,r=0;
        for(size_t n=start+frames;n<samples.size();n++){
            double v=samples[n];
            if(!std::isfinite(v)||fabs(v)>=1) throw std::runtime_error("invalid sound");
            (n%2?r:l)+=v*v;
            total+=v*v;
        }
        report<<name<<" RMS="<<sqrt(total/frames)<<" L/R="<<sqrt(l*2/frames)
              <<"/"<<sqrt(r*2/frames)<<std::endl;
        return sqrt(total/frames);
    };
    Voyage w;
    Soundscape sound;
    auto& p=w.crew[0];
    p.pos={11.4f,5.2f,3.75f};
    Levels plant{100,0,100,0};
    w.grid.switch_to(1);
    sound.listen(w,0,0,plant,false);
    double near=segment("press",rate*2);
    p.pos.y+=4;
    sound.listen(w,0,0,plant,false);
    double up=segment("upstairs",rate*2);
    w.grid.switch_to(1);
    sound.listen(w,0,0,plant,false);
    double idle=segment("disconnected",rate*2);
    if(near<.025||up>=.65*near||up<.006||idle>.24*up||!w.outage()) return 91;
    sound.listen(w,0,0,{100,0,0,80},false);
    if(segment("alarm",rate)<.015) return 92;
    w.grid={};
    w.lift.goal=9.2f;
    p.pos={9.7f,1.2f,-3};
    sound.listen(w,0,0,plant,false);
    if(segment("hydraulics",rate)<.04) return 93;
    w.lift.goal=1.2f;
    Voyage rush;
    rush.tick(0,{.start=true},.016f);
    rush.crew[0].pos={2,1.2f,3.5f};
    rush.tick(0,{.special=true},.016f);
    rush.crew[0].pos={3.1f,1.2f,-3.f};
    rush.advance(85);
    rush.crew[1].zone=Zone::Wreck;
    rush.crew[1].pos={-1.f,1.2f,-42.7f};
    rush.tick(1,{.use=true},.016f);
    sound.listen(rush,0,0,plant,false);
    auto powered=segment("battery-hoist",rate*2);
    rush.advance(5);
    sound.listen(rush,0,0,plant,false);
    auto stopped=segment("expired-hoist",rate*2);
    if(!rush.job.ended||rush.grid.crane!=5||rush.grid.recovered||powered<.035||stopped>powered*.1)return 101;
    p.actionTime=.64f;
    sound.listen(w,0,0,{100,0,0,100},false);
    if(segment("impact",rate/10)<.01) return 94;
    w.helm=0;w.speed=8;p.pos=w.boat;
    sound.listen(w,0,0,plant,false);
    if(segment("engine",rate)<.035) return 95;
    sound.listen(w,0,0,{100,100,0,0},false);
    auto calm=segment("waves",rate*2);
    w.book.day=7;
    sound.listen(w,0,0,{100,100,0,0},false);
    if(segment("storm",rate*2)<=calm||calm<.005) return 96;
    w.book.inspected=true;
    sound.listen(w,0,0,{0},false);
    if(segment("mute",rate)>.0001) return 97;
    Wave wav{unsigned(samples.size()/2),rate,32,2,samples.data()};
    if(!ExportWave(wav,"UserData/Test/harbor.wav")) return 98;
    if(!sound.start()) { report<<"No output device"<<std::endl; return 99; }
    AttachAudioMixedProcessor(monitor);
    sound.listen(w,0,0,{2,70,70,60},false);
    std::this_thread::sleep_for(std::chrono::milliseconds(680));
    sound.listen(w,0,0,{0},false);
    std::this_thread::sleep_for(std::chrono::milliseconds(170));
    DetachAudioMixedProcessor(monitor);
    report<<"nonzero samples (device mixer): "<<mixedFrames.load()<<std::endl;
    return mixedFrames<400?100:0;
}
}
