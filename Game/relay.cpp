#define NOUSER
#define NOGDI
#include <winsock2.h>
#include "invite.hpp"
#include "portable.hpp"
#include <array>
#include <chrono>
#include <fstream>
#include <thread>

namespace ek {
namespace {
struct Call {
    SOCKET sock=INVALID_SOCKET;
    int pair=-1;
    std::string greeting,out;
    ULONGLONG since=0;
    bool waiting=false;
    void stop() {
        if(sock!=INVALID_SOCKET) closesocket(sock);
        *this={};
    }
};
}

// A room accepts only pre-connected Echo_Kill endpoints. No arbitrary destination forwarding.
int relay_service(int port,bool loopbackOnce,int campaignWeek) {
    if(port<1024||port>65535||campaignWeek<0||campaignWeek>3||(!loopbackOnce&&campaignWeek)) return 60;
    WSADATA ws{};
    if(WSAStartup(MAKEWORD(2,2),&ws)) return 61;
    SOCKET listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in local{};
    local.sin_family=AF_INET;
    local.sin_port=htons(static_cast<unsigned short>(port));
    local.sin_addr.s_addr=htonl(loopbackOnce?INADDR_LOOPBACK:INADDR_ANY);
    u_long on=1;
    if(listener==INVALID_SOCKET||bind(listener,reinterpret_cast<sockaddr*>(&local),sizeof local)||
       listen(listener,12)||ioctlsocket(listener,FIONBIO,&on)) {
        if(listener!=INVALID_SOCKET) closesocket(listener);
        WSACleanup(); return 62;
    }
    auto folder=init_storage(loopbackOnce);
    if(campaignWeek){
        folder/="Passage-2-"+std::to_string(port);
        fs::create_directories(folder);
    }
    std::ofstream log(folder/(campaignWeek?"relay-week-"+std::to_string(campaignWeek)+".log":"relay.log"));
    log<<"ready "<<port<<std::endl;
    std::array<Call,48> calls{};
    bool matched=false,finished=false,cut=false;
    auto started=GetTickCount64();
    const auto deadline=campaignWeek==2?300000ull:campaignWeek?100000ull:30000ull;
    auto checkAt=started;
    while(!loopbackOnce || (!finished && GetTickCount64()-started<deadline)){
        // Only the independent loopback test broker can cut a live TCP pair.
        // No client ever receives a simulated disconnect message.
        if(campaignWeek==2&&!cut&&matched&&GetTickCount64()>=checkAt){
            checkAt=GetTickCount64()+25;
            std::string code;
            std::ifstream request(folder/"interrupt.txt");
            if(request>>code)for(auto& call:calls){
                if(call.pair<0||call.greeting!="J"+code)continue;
                calls[call.pair].stop();call.stop();
                cut=true;
                log<<"interrupted first TCP pair, room retained"<<std::endl;
                break;
            }
        }
        SOCKET newcomer=accept(listener,nullptr,nullptr);
        if(newcomer!=INVALID_SOCKET) {
            for(auto& c:calls) if(c.sock==INVALID_SOCKET) {
                if(ioctlsocket(newcomer,FIONBIO,&on)) break;
                c.sock=newcomer; c.since=GetTickCount64();
                newcomer=INVALID_SOCKET;
                break;
            }
            if(newcomer!=INVALID_SOCKET) closesocket(newcomer);
        }
        for(int i=0;i<int(calls.size());++i) {
            auto& c=calls[i];
            if(c.sock==INVALID_SOCKET) continue;
            auto end=[&]{
                if(c.pair>=0) { calls[c.pair].stop(); finished=true; }
                c.stop();
            };
            if(!c.out.empty()){
                int n=send(c.sock,c.out.data(),int(c.out.size()),0);
                if(n>0) c.out.erase(0,n);
                else if(WSAGetLastError()!=WSAEWOULDBLOCK) {end();continue;}
            }
            const auto idle=GetTickCount64()-c.since;
            // An idle room still needs to detect a silently broken return path.
            // Heartbeats are confined to the waiting slot, never a game stream.
            if(c.waiting&&c.out.empty()&&idle>4000){
                c.out="W";
                c.since=GetTickCount64();
            }
            if(!c.waiting && idle>(c.pair<0?6000:20000)) {end();continue;}
            char buffer[16384];
            int n=recv(c.sock,buffer,sizeof buffer,0);
            if(n==SOCKET_ERROR && WSAGetLastError()==WSAEWOULDBLOCK) continue;
            if(n<=0) {end();continue;}
            c.since=GetTickCount64();
            if(c.pair>=0) {
                auto& out=calls[c.pair].out;
                if(out.size()>262144) {end();continue;}
                out.append(buffer,n);continue;
            }
            c.greeting.append(buffer,n);
            if(c.greeting.size()<9) continue;
            if(c.greeting.size()!=9||c.greeting[1]!='R'||
               c.greeting.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789",1)!=std::string::npos) {
                end();continue;
            }
            if(c.greeting[0]=='H') {
                c.waiting=true; c.out="W";
                continue;
            }
            if(c.greeting[0]!='J'){end();continue;}
            int matches=0,available=-1;
            for(int k=0;k<int(calls.size());++k) {
                auto& candidate=calls[k];
                if(candidate.greeting.size()!=9 || candidate.greeting[0]!='H' ||
                   candidate.greeting.compare(1,8,c.greeting,1,8)!=0) continue;
                ++matches;
                if(candidate.waiting) available=k;
            }
            if(available<0) {
                send(c.sock,matches?"F":"N",1,0);
                end();continue;
            }
            auto& remote=calls[available];
            remote.pair=i;remote.out+="K";remote.waiting=false;remote.since=c.since;
            c.pair=available;c.out="K"; matched=true;
            log<<"connected"<<std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    for(auto& c:calls) c.stop();
    closesocket(listener);
    WSACleanup();
    const bool success=finished&&matched&&(campaignWeek!=2||cut);
    log<<"relay exit "<<success<<std::endl;
    return success?0:63;
}
}
