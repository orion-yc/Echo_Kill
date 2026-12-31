#include "voyage.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace ek {
static float gap(Vector3 a, Vector3 b) { return std::hypot(a.x-b.x,a.z-b.z); }
static constexpr Vector3 port{0,1.2f,-4.5f}, wreck{0,1.2f,-39}, counter{0,1.2f,6};

float deck(Vector3 pos) {
    if(pos.x>=7.f) {
        if(pos.x>17.f) {
            if(pos.z<-1.5f) return pos.y>7?9.2f:1.2f;
            if(pos.z>=7.f) return 5.2f;
            float step=std::clamp(floorf((pos.z+1.5f)/.425f)+1,0.f,20.f)*.2f;
            return pos.x<19.f?1.2f+step:9.2f-step;
        }
        return Lift::level(std::clamp(int(std::round((pos.y-1.2f)*.25f)),0,2));
    }
    return 1.2f+(pos.x>5.2f ? std::clamp(floorf((pos.z-1.1f)/.375f)+1,0.f,8.f)*.15f:0.f);
}
static float obstruction(Vector3 origin, Vector3 dir, float dist, float margin) {
    for (const auto& b:solids) {
        auto hit=GetRayCollisionBox({origin,dir},{{b.left-margin,b.bottom-margin,b.nearZ-margin},
                                                {b.right+margin,b.top+margin,b.farZ+margin}});
        if(hit.hit) dist=std::min(dist,hit.distance);
    }
    return dist;
}

static bool clear_path(Vector3 a,Vector3 b) {
    a.y+=.44f; b.y+=.44f;
    Vector3 d=Vector3Subtract(b,a);
    return Vector3Length(d)<.01f || obstruction(a,Vector3Normalize(d),Vector3Length(d),0)>=Vector3Length(d);
}

bool Voyage::rescue_open() const {
    if(book.rescued||book.worked||job.ended||job.phase||book.failure)return false;
    const int lane=book.passage();
    return lane>0||(lane==0&&online!=1);
}
Act Voyage::target(int seat) const {
    const auto& p=crew[seat];
    if (p.driving) {
        if(book.day>=8&&gap(boat,{19,.62f,-29.5f})<3.95f) return Act::Market;
        if(book.bench.fitted(1,1)&&gap(boat,{-18,.6f,-32})<4.1f) return Act::OldPier;
        if (gap(boat,port)<3.8f) return Act::Dock;
        if (gap(boat,wreck)<3.8f) return Act::Land;
        return Act::None;
    }
    if (p.carrying && gap(p.pos,counter)<2.1f) return Act::Deliver;
    if (!p.carrying && owner==-1 && fabsf(p.pos.y-parcel.y)<.7f && gap(p.pos,parcel)<1.8f && clear_path(p.pos,parcel)) return Act::Collect;
    if(Lift::inside(p.pos)) return Act::Lift;
    if(!job.live && fabsf(p.pos.y-5.2f)<.1f && gap(p.pos,{13.5f,5.2f,4.2f})<2.3f) return Act::Bench;
    if(p.pos.x>8.1f&&p.pos.x<11.3f&&p.pos.z>-2 && p.pos.z<-.4f&&fabsf(p.pos.y-lift.y)>.2f) return Act::Call;
    if(p.pos.y>9.f && !job.live) {
        if(gap(p.pos,{9,9.2f,2.8f})<1.96f) return Act::Pump;
        if(gap(p.pos,{13.7f,9.2f,5.6f})<2.3f) return Act::Desk;
        if(gap(p.pos,{14.45f,9.2f,-3.8f})<1.75f) return Act::Signal;
    }
    if (helm==-1 && gap(p.pos,boat)<4.4f) return Act::Board;
    if(p.zone==Zone::OldCity && !book.bench.explored && gap(p.pos,{-18,1.2f,-36})<1.6f)
        return Act::Search;
    if (p.zone==Zone::Yard && gap(p.pos,{-3,1.2f,3.5f})<1.8f && grid.press<Power::pressTime)
        return Act::Press;
    if (p.zone==Zone::Yard && gap(p.pos,{3.65f,1.2f,-2.55f})<1.8f &&
        !grid.recovered&&!job.battery&&job.core==-1)
        return Act::Crane;
    if (p.zone==Zone::Wreck && gap(p.pos,{-2,1.2f,-42.7f})<1.75f &&
        !tow&&!grid.recovered&&!grid.secured&&job.core==-1)
        return Act::Cable;
    if(p.zone==Zone::Wreck&&rescue_open()&&
       gap(p.pos,{2.75f,1.2f,-45.25f})<1.35f) return Act::Rescue;
    return Act::None;
}

std::string Voyage::action(int seat) const {
    if(at_goal(seat)) return "执行终局任务";
    if(target(seat)==Act::Lift) return lift.moving()?"升降中":lift.y>9?"下行":"上行 F 下行";
    if(target(seat)==Act::Call) return lift.moving()?"运行中":"召回升降机";
    if(target(seat)==Act::Bench) return book.worked?"收工改装":"排产一批";
    if(target(seat)==Act::OldPier) return "登上旧城";
    if(target(seat)==Act::Market) return "拆船市场";
    if(target(seat)==Act::Search) return "打捞蓝图";
    if(target(seat)==Act::Rescue) return "救援求生员";
    if(target(seat)==Act::Desk) return "轮选委托";
    if(target(seat)==Act::Signal) return book.beacon?"关闭信号灯":"开启信号灯";
    if(target(seat)==Act::Cable&&landed) return "请用绞盘";
    if(target(seat)==Act::Pump) return book.pump?"水泵已修好":book.parts?"修泵用一废件":"缺少废件";
    if(target(seat)==Act::Crane && grid.feed==2) return "暂停吊机";
    if(target(seat)==Act::Press && grid.feed==1) return "暂停生产";
    static const char* text[]={"","登艇掌舵","靠岸回到作坊","登上沉船","搬起封箱","柜台交货",
        "生产机通电","吊机通电","挂接母机"};
    return text[int(target(seat))];
}

static bool can_walk(Vector3 pos,Zone where) {
    if(where==Zone::Market && (pos.x<14.82f||pos.x>23.2f||pos.z< -33.8f||pos.z> -29.8f)) return false;
    if(where==Zone::OldCity && (pos.x< -21.7f||pos.x> -14.3f||pos.z< -37.7f||pos.z> -32.25f)) return false;
    if (where==Zone::Yard && (pos.x< -6.75f||pos.x>20.72f || pos.z>9.1f || pos.z < -4.25f)) return false;
    if (where==Zone::Wreck && (fabsf(pos.x)>3.7f || pos.z < -48.8f || pos.z > -39.25f)) return false;
    for(auto b:solids)
        if (b.bottom<pos.y+1.8f && b.top>pos.y+.02f && pos.x>b.left-.31f && pos.x<b.right+.31f &&
            pos.z>b.nearZ-.31f && pos.z<b.farZ+.31f) return false;
    return true;
}

void Voyage::tick(int seat,Controls pad,float dt) {
    auto& p=crew[seat];
    p.walking=false;
    p.running=false;
    p.actionTime=std::max(0.f,p.actionTime-dt);
    if(!p.actionTime) p.gesture=0;
    p.markTime=std::max(0.f,p.markTime-dt);
    if(book.failure||job.ended) return;
    if(book.stage==3) return;
    if(pad.finish>=0&&can_finish()&&(online&(1u<<seat))){
        if(pad.finish)job.finishVotes|=1u<<seat;
        else job.finishVotes&=~(1u<<seat);
    }
    if((pad.use||pad.special)&&final_action(seat,pad.special)) return;
    if(lift.riders&(1u<<seat)) return;
    if(pad.start && seat==0 && can_begin()) {
        council.ready=0;
        job.live=true;
        return;
    }
    if(!book.settled && online!=1 && (council.ready&(1u<<seat))) return;
    if(pad.duty>=0 && pad.duty<4 && pad.day==book.day && !job.live &&
       controller(pad.duty,online)==seat) {
        int old=int(book.jobs[pad.duty]);
        for(int n=1;n<int(Work::Count);n++)
            if(book.assign(pad.duty,Work((old+n)%int(Work::Count)))) break;
        return;
    }
    if((pad.use||pad.special||pad.machine||pad.barter||pad.drop) && target(seat)!=Act::None) {
        p.lastStep=p.pos;
        p.gesture=int(target(seat));
        p.actionTime=.64f;
        switch(target(seat)) {
        case Act::Press:case Act::Pump: p.heading=-PI*.5f;break;
        case Act::Crane:p.heading=PI*.5f;break;
        case Act::Desk:case Act::Bench:p.heading=PI;break;
        default:break;
        }
    }
    if(pad.barter && job.campaign && gap(p.pos,counter)<2.1f) {
        release_stock(); return;
    }
    if(target(seat)==Act::Bench && (pad.machine||pad.use||pad.special||pad.barter)) {
        operate(seat,pad.machine?pad.machine:pad.use?1:pad.special?2:3);
        return;
    }
    if(target(seat)==Act::Desk && !book.worked) {
        if(pad.special) { book.verified=true; return; }
        if(pad.barter) {
            if(book.verified) book.negotiated=true;
            return;
        }
    }
    if(pad.special) {
        if(Lift::inside(p.pos)) use_lift(seat,true);
        else if(!job.live && target(seat)==Act::Cable && !tow) tow=true;
        else extra(seat);
        return;
    }
    if(pad.ping) {
        const Vector3 origin=Vector3Add(p.pos,{0,1,0});
        const Vector3 direction{sinf(pad.yaw),0,-cosf(pad.yaw)};
        p.mark=Vector3Add(origin,Vector3Scale(direction,obstruction(origin,direction,8,.05f)));
        p.markTime=7;
    }
    if(pad.drop && !p.driving && p.carrying) {
        for(float angle:{0.f,PI*.5f,-PI*.5f,PI}) {
            Vector3 where=Vector3Add(p.pos,{.79f*sinf(p.heading+angle),0,-.79f*cosf(p.heading+angle)});
            where.y=deck(where);
            if(Lift::inside(where)||fabsf(where.y-p.pos.y)>.62f) continue;
            if(!can_walk(where,p.zone) || !clear_path(p.pos,where)) continue;
            parcel=where;
            owner=-1; p.carrying=false;
            break;
        }
        return;
    }
    if (pad.use) {
        switch (target(seat)) {
        case Act::Market:
            p.driving=false;p.zone=Zone::Market;p.pos={19,1.2f,-30.3f};p.heading=0;
            helm=-1;speed=0;boat={19,.62f,-27};course=PI;break;
        case Act::Rescue:
            // The rush contract replaces the daily cash and wall on filing.
            // Keep the once-per-day flag in the shared book in both modes.
            book.rescued=true;
            if(job.live) {
                job.cash+=3;
                job.wall=std::min(9,job.wall+1);
            } else {
                book.cash+=3;
                book.wall=std::min(9,book.wall+1);
            }
            break;
        case Act::OldPier:
            p.driving=false;p.zone=Zone::OldCity;p.pos={-18,1.2f,-32.7f};
            p.heading=0;helm=-1;speed=0;boat={-18,.62f,-29.5f};course=PI; break;
        case Act::Search:
            book.bench.explored=true;++book.bench.blueprints;book.parts+=3;break;
        case Act::Pump:
            if(!book.worked&&!book.pump&&book.parts>0) {
                --book.parts; book.wall=std::min(9,book.wall+1);book.pump=true;
            }
            break;
        case Act::Desk:
            if(!book.worked) {
                council.votes[seat]=(council.votes[seat]+1)%3;
                book.assignedBuyer=council.winner(online);
            }
            break;
        case Act::Signal: book.beacon=!book.beacon;break;
        case Act::Lift: case Act::Call: use_lift(seat,false);break;
        case Act::Board:
            p.driving=true; p.zone=Zone::Skiff; p.pos=boat; helm=seat; speed=0; break;
        case Act::Dock: case Act::Land: {
            const bool home=target(seat)==Act::Dock;
            if(home && tow) unload_rig();
            p.driving=false; p.zone=home?Zone::Yard:Zone::Wreck;
            p.pos=home?Vector3{0,1.2f,-3.7f}:Vector3{0,1.2f,-39.8f};
            p.heading=home?PI:0; helm=-1; speed=0;
            boat={0,.62f,home?-7.f:-36.5f};
            course=home?0:PI;
            break;
        }
        case Act::Collect: owner=seat; p.carrying=true; break;
        case Act::Deliver:
            if(!job.live && !book.reserve(Work::Salvage,assigned_to(seat,online))) break;
            owner=-2; p.carrying=false; ++delivered;
            if(!job.live) {
                grid.scrap=book.parts;
                if(!book.bench.sampleClaimed) {++book.bench.salvage;book.bench.sampleClaimed=true;}
            }
            break;
        case Act::Press:
            if(!job.live && !grid.paid) {
                if(!book.reserve(Work::Press,assigned_to(seat,online))) break;
                grid.scrap=book.parts+2;
            }
            grid.switch_to(1);
            break;
        case Act::Crane: grid.switch_to(2); break;
        case Act::Cable:
            if(!tow && !landed) grid.secured=true;
            break;
        default: break;
        }
        return;
    }
    if(p.driving) {
        course += pad.side*dt*1.48f;
        speed += (pad.forward*(pad.forward>0 ? tow?5.6f:8.6f:4.f)-speed)*(1-std::exp(-dt*3));
        float x=std::clamp(boat.x+sinf(course)*speed*dt,-25.f,25.f);
        if((boat.z>=-29.5f||fabsf(x+18.f)>5.5f)&&(boat.z>=-27||fabsf(x-19.f)>5.8f)) boat.x=x;
        float boundary=fabsf(boat.x+18.f)<5.5f?-29.5f:-36.5f;
        if(fabsf(boat.x-19.f)<5.8f) boundary=-27;
        boat.z=std::clamp(boat.z-cosf(course)*speed*dt,boundary,-7.f);
        p.pos=boat; p.heading=course;
        return;
    }
    Vector2 dir=Vector2Normalize({pad.side,pad.forward});
    if (Vector2LengthSqr(dir)<.01f) return;
    p.heading=pad.yaw+atan2f(dir.x,dir.y);
    float step=(p.carrying?2.6f:pad.run?5.4f:3.8f)*dt;
    auto walk=[&](Vector3 dest){
        dest.y=deck(dest);
        if(fabsf(dest.y-p.pos.y)>.31f) return;
        if(Lift::inside(dest) && (lift.moving()||fabsf(dest.y-lift.y)>.08f)) return;
        if(can_walk(dest,p.zone)) p.pos=dest;
    };
    const Vector3 oldPosition=p.pos;
    Vector3 next=p.pos;
    next.x+=sinf(p.heading)*step;
    walk(next);
    next=p.pos;
    next.z-=cosf(p.heading)*step;
    walk(next);
    p.walking=Vector3DistanceSqr(p.pos,oldPosition)>0.f;
    p.running=pad.run&&!p.carrying;
}

Camera3D follow(const Voyage& game,int seat,float yaw,float pitch) {
    const auto& p=game.crew[seat];
    Vector3 pivot=Vector3Add(p.pos,{0,p.driving?1.8f:1.48f,0});
    const Vector3 back={-sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
    float dist=p.driving?6.7f:3.4f;
    dist=std::max(.08f,obstruction(pivot,back,dist+.05f,.10f)-.05f);
    if (back.y<0) dist=std::min(dist,(pivot.y-1.34f)/(-back.y));
    return {Vector3Add(pivot,Vector3Scale(back,dist)),pivot,{0,1,0},60,CAMERA_PERSPECTIVE};
}

bool route_check(std::string& result, std::vector<Voyage>& frames) {
    Voyage g;
    const auto& p=g.crew[0];
    auto move=[&](float x,float z){
        for(int i=0;i<420 && gap(p.pos,{x,0,z})>.12f;++i) {
            Controls in;
            in.forward=1;
            in.yaw=atan2f(x-p.pos.x,p.pos.z-z);
            g.tick(0,in,1.f/60);
        }
        return gap(p.pos,{x,0,z})<.14f;
    };
    auto use=[&](Act act){
        if (g.target(0)!=act) return false;
        g.tick(0,{.use=true},1.f/60);
        if (act!=Act::None) frames.push_back(g);
        return true;
    };
    auto cross=[&](Act destination){
        for(int i=0;i<330;++i) {
            g.tick(0,{.forward=1},1.f/60);
            if(i==120) {
                if (!use(Act::None) || !p.driving) return false;
                frames.push_back(g);
            }
            if (g.target(0)==destination) return use(destination);
        }
        return false;
    };
    result="walk from counter";
    if(!move(0,-3.8f) || !use(Act::Board)) return false;
    result="outbound";
    if(!cross(Act::Land) || !move(1.6f,-42.6f)) return false;
    result="salvage";
    if(!use(Act::Collect) || !p.carrying || !move(0,-39.8f) || !use(Act::Board)) return false;
    result="return";
    if(!cross(Act::Dock) || !move(0,5.35f)) return false;
    result="unload";
    if (!use(Act::Deliver) || !use(Act::None) || p.carrying || g.delivered!=1) return false;
    result="counter -> skiff -> wreck -> crate -> yard -> delivered once";
    return true;
}

bool handling_check(std::string& result) {
    Voyage g;
    auto& p=g.crew[0];
    int shots=0;
    for(auto pos: {Vector3{1.07f,1.2f,.1f}, Vector3{-2.66f,1.2f,3.f},
                   Vector3{6,1.2f,2.1f},Vector3{6,1.2f,4.5f},Vector3{.2f,1.2f,-4.17f}}) {
        pos.y=deck(pos);
        p.pos=pos; p.carrying=true; g.owner=0;
        g.tick(0,{.drop=true},.016f);
        result="box grounded and reachable";
        if(p.carrying || g.owner!=-1 || g.target(0)!=Act::Collect || !can_walk(g.parcel,p.zone)) return false;
        g.tick(0,{.use=true},.016f);
        if(!p.carrying || g.owner!=0) return false;
        for(int angle=0;angle<360;angle+=5) for(float pitch:{-.29f,.15f,.57f,1.10f}) {
            auto cam=follow(g,0,angle*DEG2RAD,pitch);
            auto delta=Vector3Subtract(cam.position,cam.target);
            result="camera inside wall";
            for(auto b:solids) {
                auto hit=GetRayCollisionBox({cam.target,Vector3Normalize(delta)},
                    {{b.left,b.bottom,b.nearZ},{b.right,b.top,b.farZ}});
                if(hit.hit && hit.distance<Vector3Length(delta)) return false;
            }
            ++shots;
        }
    }
    result="stairs";
    p.pos={6,1.2f,.5f};
    for(int i=0;i<110;++i) g.tick(0,{.forward=1,.yaw=PI},1.f/60);
    if(p.pos.y<2.39f) return false;
    for(int i=0;i<110;++i) g.tick(0,{.forward=1},1.f/60);
    if(p.pos.y>1.21f || !p.carrying) return false;
    result="ping expiry";
    g.tick(0,{.ping=true},.02f);
    if(p.markTime<=0) return false;
    for(int i=0;i<360;++i) g.tick(0,{},.02f);
    if(p.markTime>0) return false;
    result=std::to_string(shots)+" camera rays, 5 drop/pickups, stairs and ping passed";
    return true;
}
}
