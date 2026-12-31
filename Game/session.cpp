#define NOUSER
#define NOGDI
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "session.hpp"
#include "invite.hpp"
#include "archive.hpp"
#include <fstream>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <random>
#include <thread>

namespace ek {
namespace {
using Bytes=std::vector<unsigned char>;
using Clock=std::chrono::steady_clock;
constexpr unsigned signature=0x414b4545;
constexpr unsigned saveVersion=12;
constexpr unsigned limit=65536;

// Only named fields cross the wire. No object layout, alignment or addresses.
struct Packet {
    Bytes bytes{};
    size_t cursor=0;
    bool reading=false;
    void field(unsigned& u) {
        if (reading) {
            if(cursor+4>bytes.size()) throw std::runtime_error("short packet");
            std::memcpy(&u,bytes.data()+cursor,4);
            cursor+=4;
        } else {
            auto p=reinterpret_cast<unsigned char*>(&u);
            bytes.insert(bytes.end(),p,p+4);
        }
    }
    void field(int& v) { unsigned i=std::bit_cast<unsigned>(v); field(i); v=std::bit_cast<int>(i); }
    void field(float& v) {
        unsigned i=std::bit_cast<unsigned>(v); field(i); v=std::bit_cast<float>(i);
        if(!std::isfinite(v)||std::abs(v)>1000000) throw std::runtime_error("float");
    }
    void field(bool& v) { unsigned i=v; field(i); v=i!=0; }
    void field(Vector3& v) { field(v.x); field(v.y); field(v.z); }
    template<typename... T> void fields(T&... values) { (field(values),...); }
    void controls(Controls& c) {
        fields(c.forward,c.side,c.yaw,c.use,c.run,c.drop,c.ping,c.special,c.start,c.duty,c.day);
        if(c.duty<-1||c.duty>3) throw std::runtime_error("duty");
        fields(c.ballot,c.ready,c.pause,c.barter,c.machine,c.finish);
        if(c.finish < -1||c.finish>1)throw std::runtime_error("finish vote");
        if(c.machine<0||c.machine>32) throw std::runtime_error("machine");
        if(c.ballot<-1||c.ballot>2||c.ready<-1||c.ready>1||c.pause<-1||c.pause>1)
            throw std::runtime_error("invalid ballot");
        c.forward=std::clamp(c.forward,-1.f,1.f);
        c.side=std::clamp(c.side,-1.f,1.f);
    }
    void snapshot(Voyage& g,int& slot,unsigned& mask) {
        fields(slot,mask,g.boat,g.course,g.speed,g.helm,g.delivered,g.parcel,g.owner);
        fields(g.lift.y,g.lift.goal,g.lift.riders);
        field(g.shiftSeconds);
        if(g.shiftSeconds<0||g.shiftSeconds>3600) throw std::runtime_error("shift clock");
        field(g.held);
        for(auto& delay:g.stalled) field(delay);
        fields(g.landed,g.tow,g.rigAwarded);
        auto& grid=g.grid;
        fields(grid.feed,grid.scrap,grid.goods,grid.press,grid.crane,grid.paid,grid.secured,grid.recovered);
        auto& j=g.job;
        fields(j.live,j.ended,j.extended,j.battery,j.order,j.cash,j.wall,j.core,j.remaining);
        fields(j.phase,j.plan,j.campaign,j.reserved,j.finishVotes);
        if(j.finishVotes>15)throw std::runtime_error("finish seats");
        if(j.phase<0||j.phase>3) throw std::runtime_error("contract");
        if(reading) g.book.weekStart.reset();
        ledger(g.book);
        fields(g.council.ready,g.council.pause);
        for(int& vote:g.council.votes) {
            field(vote);
            if(vote<0||vote>2) throw std::runtime_error("vote");
        }
        g.online=mask;
        if(slot<1||slot>3||mask>15||!(mask&1)||!(mask&(1u<<slot))||
           g.helm<-1||g.helm>3||g.owner<-2||g.owner>3) throw std::runtime_error("seat");
        for(auto& p:g.crew) {
            int z=int(p.zone);
            fields(p.pos,z,p.heading,p.carrying,p.walking,p.driving,p.mark,p.markTime);
            fields(p.lastStep,p.gesture,p.actionTime,p.running);
            if(p.gesture<0||p.gesture>int(Act::Market)||p.actionTime<0||p.actionTime>1)
                throw std::runtime_error("gesture");
            if(z<0||z>4) throw std::runtime_error("zone");
            p.zone=Zone(z);
        }
    }
    void duties(std::array<Work,4>& jobs) {
        for(auto& job:jobs) {
            int i=int(job); field(i);
            if(i<0||i>=int(Work::Count)) throw std::runtime_error("work");
            job=Work(i);
        }
    }
    void ledger(Ledger& b,unsigned version=saveVersion) {
        fields(b.day,b.cash,b.parts,b.common,b.refined,b.wall,b.heat,b.waveBonus,
               b.salvageBonus,b.ordered,b.nextWave,b.nextCatch,b.machines);
        if(b.day<1||b.day>21||b.ordered<-1||b.ordered>2) throw std::runtime_error("ledger");
        fields(b.completed,b.pressCount,b.assignedBuyer,b.worked,b.improved,b.pendingUpgrade,b.canRefine,b.running);
        fields(b.settled,b.inspected,b.failure);
        if(b.assignedBuyer<0||b.assignedBuyer>2) throw std::runtime_error("buyer");
        duties(b.jobs);
        for(auto& r:b.receipts) {
            fields(r.day,r.buyer,r.paid,r.cash,r.parts,r.common,r.refined,r.wall,r.heat,r.tide,r.inspection);
            duties(r.crew);
            if(r.day<0||r.day>21||r.buyer<-1||r.buyer>2) throw std::runtime_error("receipt");
        }
        if(version>=2) for(auto& item:b.inquiries){
            int i=int(item);field(i);
            if(i<0||i>int(Inquiry::Negotiate)) throw std::runtime_error("inquiry");
            item=Inquiry(i);
        }
        if(version>=3) fields(b.beacon,b.pump,b.verified,b.negotiated);
        if(version>=4) {
            auto& m=b.bench;
            fields(m.salvage,m.dismantled,m.symbol,m.blueprints,m.slots,m.queued,m.sampleClaimed);
            if(m.queued<0||m.queued>4||m.slots<1||m.slots>2||m.symbol<0||m.symbol>2)
                throw std::runtime_error("workshop");
            for(int& owner:m.queueOwners) {
                field(owner);
                if(owner<0||owner>3) throw std::runtime_error("queue owner");
            }
            for(auto& pair:m.mounts) for(int& v:pair) {
                field(v);
                if(v<0||v>3) throw std::runtime_error("mount");
            }
        }
        if(version>=5) fields(b.bench.debt,b.bench.explored);
        if(version>=6) field(b.rescued);
        if(version>=7) {
            fields(b.warehouse,b.regular,b.locker);
            if(b.warehouse<1||b.warehouse>2||b.regular<-1||b.regular>2||b.locker<0||b.locker>2)
                throw std::runtime_error("locker");
        } else if(b.day>7||(b.day==7&&b.settled&&!b.failure)) b.renew();
        if(version>=8) fields(b.mother,b.lightsLost);
        if(version>=9) fields(b.extension,b.craneRights);
        if(version>=10) {
            fields(b.reputation,b.shadow,b.assisted,b.route,b.stage,b.witness);
            if(b.route<0||b.route>3||b.stage<0||b.stage>3) throw std::runtime_error("route");
        }
        if(version>=11) {
            fields(b.port,b.sign,b.codex);
            if(b.port<0||b.port>2||b.sign<0||b.sign>3) throw std::runtime_error("port");
        }
    }
};

void close_socket(SOCKET& s) {
    if (s!=INVALID_SOCKET) closesocket(s);
    s=INVALID_SOCKET;
}
bool prepare(SOCKET s) {
    u_long on=1;
    int yes=1;
    setsockopt(s,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<char*>(&yes),sizeof yes);
    return ioctlsocket(s,FIONBIO,&on)==0;
}
static unsigned local_address() {
    char name[256]{};
    if(gethostname(name,sizeof name)) return INADDR_LOOPBACK;
    addrinfo hints{},*first=nullptr;
    hints.ai_family=AF_INET; hints.ai_socktype=SOCK_STREAM;
    if(getaddrinfo(name,nullptr,&hints,&first)) return INADDR_LOOPBACK;
    unsigned candidate=INADDR_LOOPBACK;
    for(auto* item=first;item;item=item->ai_next) {
        auto ip=ntohl(reinterpret_cast<sockaddr_in*>(item->ai_addr)->sin_addr.s_addr);
        if((ip>>24)==127 || (ip>>16)==0xa9fe) continue;
        candidate=ip;
        if((ip>>16)==0xc0a8) break;
    }
    freeaddrinfo(first);
    return candidate;
}
static SOCKET dial(const sockaddr_in& address) {
    SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(s==INVALID_SOCKET || !prepare(s) ||
       (connect(s,reinterpret_cast<const sockaddr*>(&address),sizeof address) && WSAGetLastError()!=WSAEWOULDBLOCK))
        close_socket(s);
    return s;
}
// A day alone cannot distinguish a sale ballot from a final vote on night 21.
static unsigned command_phase(const Voyage& w) {
    if(w.job.live) return 1;
    if(w.job.ended) return 2;
    if(w.book.route) return 5+w.book.stage;
    if(w.book.final_vote()) return 4;
    return w.book.settled?3:0;
}
static bool discrete(const Controls& c) {
    return c.use||c.drop||c.ping||c.special||c.duty>=0||c.ballot>=0||
        c.ready>=0||c.pause>=0||c.barter||c.machine||c.finish>=0;
}
struct Link {
    SOCKET s=INVALID_SOCKET;
    Bytes rx,tx;
    Controls motion{};
    std::vector<Controls> pending;
    unsigned phase=0;
    unsigned sequence=0;
    Clock::time_point last{};
    void attach(SOCKET socket) {
        close_socket(s);
        s=socket;
        rx.clear(); tx.clear(); pending.clear(); motion={}; sequence=0; last=Clock::now();
    }
    void receive(Controls input,unsigned context) {
        if(context!=phase||input.day!=motion.day)pending.clear();
        phase=context;
        motion={.forward=input.forward,.side=input.side,.yaw=input.yaw,.run=input.run,.day=input.day};
        if(discrete(input)) {
            if(pending.size()>=128) throw std::runtime_error("too many pending actions");
            input.forward=input.side=0;
            input.start=false;
            pending.push_back(input);
        }
    }
    void queue(Packet& packet) {
        if(tx.size()>limit*2) throw std::runtime_error("slow link");
        Packet h;
        unsigned size=unsigned(packet.bytes.size()), id=signature;
        h.fields(id,size);
        tx.insert(tx.end(),h.bytes.begin(),h.bytes.end());
        tx.insert(tx.end(),packet.bytes.begin(),packet.bytes.end());
    }
    bool flush() {
        if(tx.empty()) return true;
        int n=send(s,reinterpret_cast<const char*>(tx.data()),int(tx.size()),0);
        if(n==SOCKET_ERROR) return WSAGetLastError()==WSAEWOULDBLOCK;
        tx.erase(tx.begin(),tx.begin()+n);
        return true;
    }
    template<typename F> bool read(F handle) {
        unsigned char data[8192];
        for(int part=0;part<12;++part) {
            int n=recv(s,reinterpret_cast<char*>(data),sizeof data,0);
            if(n==SOCKET_ERROR) {
                if(WSAGetLastError()!=WSAEWOULDBLOCK) return false;
                break;
            }
            if(n==0) return false;
            rx.insert(rx.end(),data,data+n);
            last=Clock::now();
            while(rx.size()>=8) {
                unsigned sig,count;
                std::memcpy(&sig,rx.data(),4);
                std::memcpy(&count,rx.data()+4,4);
                if(sig!=signature||count>limit||count==0) return false;
                if(rx.size()<8+count) break;
                Packet p{Bytes(rx.begin()+8,rx.begin()+8+count),0,true};
                handle(p);
                if(p.cursor!=p.bytes.size()) return false;
                rx.erase(rx.begin(),rx.begin()+8+count);
            }
        }
        return Clock::now()-last<std::chrono::seconds(10);
    }
};
}

static unsigned checksum(const Bytes& data) {
    unsigned sum=2166136261u;
    for(auto byte:data) sum=(sum^byte)*16777619u;
    return sum;
}

static bool parse_book(const std::filesystem::path& file, Ledger& b) {
    try {
        if(!std::filesystem::is_regular_file(file)||std::filesystem::file_size(file)>limit) return false;
        std::ifstream in(file,std::ios::binary);
        unsigned header[3]{};
        if(!in.read(reinterpret_cast<char*>(header),sizeof header) ||
           header[0]!=0x4b424b45 || header[1]<1 || header[1]>saveVersion) return false;
        Bytes contents((std::istreambuf_iterator<char>(in)),{});
        if(contents.empty()||checksum(contents)!=header[2]) return false;
        Packet packet{std::move(contents),0,true};
        Ledger loaded;
        packet.ledger(loaded,header[1]);
        if(header[1]>=12){
            bool embedded=false;
            packet.field(embedded);
            if(embedded){
                auto start=std::make_shared<Ledger>();
                packet.ledger(*start,header[1]);
                if(!loaded.matches_start(*start))return false;
                loaded.weekStart=std::move(start);
            }
        }
        if(packet.cursor!=packet.bytes.size()||!loaded.settled||!loaded.worked||loaded.running||
           loaded.receipts[loaded.day-1].day!=loaded.day) return false;
        b=loaded;
        return true;
    } catch(const std::exception&) { return false; }
}

bool restore_book(const std::filesystem::path& root, Ledger& b,bool* recovered) {
    if(recovered) *recovered=false;
    auto load=[&](const auto& file){
        if(!parse_book(file,b))return false;
        // Old saves kept the boundary in a sibling directory. Bind it now so
        // that the next daily backup can travel independently of that directory.
        if(b.day>7&&!b.weekStart){
            auto prior=std::make_shared<Ledger>();
            const auto slot=root/(b.day<=14?"week-2":"week-3");
            if(parse_book(slot/"campaign.ek",*prior)&&b.matches_start(*prior)){
                prior->weekStart.reset();
                b.weekStart=std::move(prior);
            }
        }
        return true;
    };
    if(load(root/"campaign.ek")) return true;
    namespace fs=std::filesystem;
    try {
        auto folder=root/"Backups";
        if(!fs::is_directory(folder)) return false;
        std::vector<fs::path> files;
        for(const auto& entry:fs::directory_iterator(folder))
            if(entry.is_regular_file() && entry.path().extension()==".ek" &&
               entry.path().filename().string().starts_with("save-")) files.push_back(entry.path());
        std::sort(files.rbegin(),files.rend());
        for(auto& file:files) if(load(file)) {
            if(recovered) *recovered=true;
            return true;
        }
    } catch(const std::exception&) {}
    return false;
}

// Windows readers that do not share DELETE can briefly prevent an atomic rename.
// Keep the verified temporary payload intact and never unlink the last good save.
static bool publish_save(const std::filesystem::path& from,const std::filesystem::path& to) {
    DWORD error=0;
    for(int attempt=0;attempt<=6;++attempt) {
        if(MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            if(attempt) std::ofstream(to.parent_path()/"storage.log",std::ios::app)
                <<"replace recovered after "<<attempt<<" retries; previous Win32="<<error<<'\n';
            return true;
        }
        error=GetLastError();
        if(attempt==6 || (error!=ERROR_SHARING_VIOLATION&&error!=ERROR_LOCK_VIOLATION&&
           error!=ERROR_ACCESS_DENIED)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10<<attempt));
    }
    std::ofstream(to.parent_path()/"storage.log",std::ios::app)
        <<"replace failed Win32="<<error<<"; retained "<<from.filename().string()<<'\n';
    return false;
}

bool store_book(const std::filesystem::path& root,const Ledger& b) {
    try {
        if(!b.settled) return false;
        Packet packet;
        Ledger copy=b;
        packet.ledger(copy);
        bool embedded=bool(b.weekStart);
        packet.field(embedded);
        if(embedded){
            Ledger start=*b.weekStart;
            packet.ledger(start);
        }
        const unsigned header[]={0x4b424b45u,saveVersion,checksum(packet.bytes)};
        auto stamp=std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+
            "-"+std::to_string(GetCurrentProcessId());
        auto tmp=root/("campaign-"+stamp+".tmp"), target=root/"campaign.ek";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(header),sizeof header);
        out.write(reinterpret_cast<const char*>(packet.bytes.data()),packet.bytes.size());
        out.close();
        Ledger check;
        if(!out || !parse_book(tmp,check)) {
            std::ofstream(root/"storage.log",std::ios::app)<<"temporary payload verification failed "<<stamp<<'\n';
            return false;
        }
        namespace fs=std::filesystem;
        auto folder=root/"Backups";
        fs::create_directories(folder);
        if(fs::is_regular_file(target)) {
            unsigned prior[2]{};
            std::ifstream previous(target,std::ios::binary);
            previous.read(reinterpret_cast<char*>(prior),sizeof prior);
            previous.close();
            if(!parse_book(target,check)) fs::copy_file(target,folder/("damaged-"+stamp+".bin"));
            else if(prior[1]<header[1]) fs::copy_file(target,folder/("legacy-"+stamp+".ek"));
        }
        auto backup=folder/("save-"+stamp+"-day-"+std::to_string(b.day)+".ek");
        if(!fs::copy_file(tmp,backup)||!parse_book(backup,check)) {
            std::ofstream(root/"storage.log",std::ios::app)<<"backup verification failed "<<stamp<<'\n';
            return false;
        }
        if((b.day==7||b.day==14)&&!b.failure) {
            auto slot=root/("week-"+std::to_string(1+b.day/7));
            fs::create_directories(slot);
            auto next=slot/("checkpoint-"+stamp+".tmp");
            fs::copy_file(tmp,next);
            if(!publish_save(next,slot/"campaign.ek")) return false;
        }
        return publish_save(tmp,target);
    } catch(const std::exception& ex) {
        std::ofstream(root/"storage.log",std::ios::app)<<"save failed: "<<ex.what()<<'\n';
        return false;
    }
}

bool verify_locked_save(const std::filesystem::path& dir) {
    namespace fs=std::filesystem;
    fs::create_directories(dir);
    auto file=dir/"campaign.ek";
    Ledger b;
    if(!b.work()||!b.ship(2)||!b.settle()||!store_book(dir,b)) return false;
    if(!b.dawn()||!b.work()||!b.ship(0)||!b.settle())return false;
    auto reader=[&](){
        return CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                           nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    };
    HANDLE lock=reader();
    if(lock==INVALID_HANDLE_VALUE)return false;
    bool blocked=!store_book(dir,b);
    CloseHandle(lock);
    Ledger read;
    if(!blocked||!restore_book(dir,read)||read.day!=1)return false;
    lock=reader();
    if(lock==INVALID_HANDLE_VALUE)return false;
    std::thread release([lock]{
        std::this_thread::sleep_for(std::chrono::milliseconds(95));
        CloseHandle(lock);
    });
    bool published=store_book(dir,b);
    release.join();
    return published&&restore_book(dir,read)&&read.day==2&&read.cash==b.cash&&read.parts==b.parts;
}

struct Session::Transport {
    SOCKET server=INVALID_SOCKET;
    sockaddr_in broker{};
    Link waiting;
    bool greeting=false;
    bool registered=false;
    bool offered=false;
    Clock::time_point retryAt{};
    int retryMs=500;
    struct Applicant {
        SOCKET s=INVALID_SOCKET;
        unsigned hello[5]{};
        int length=0;
        Clock::time_point start{};
    };
    std::array<Applicant,6> applicants{};
    std::array<std::array<unsigned,4>,4> keys{};
    std::array<Clock::time_point,4> expiry{};
    bool sentHello=false;
    std::array<Link,4> links;
    bool up=false;
    float elapsed=0;
    Transport() { WSADATA info{}; up=WSAStartup(MAKEWORD(2,2),&info)==0; }
    ~Transport() {
        close_socket(server);
        close_socket(waiting.s);
        for(auto& app:applicants) close_socket(app.s);
        for(auto& link:links) close_socket(link.s);
        if(up) WSACleanup();
    }
};
Session::Session(){
    std::random_device random;
    for(auto& v:ticket) v=random();
}
Session::~Session()=default;
void Session::leave() {
    wire.reset();
    mode=Offline; seat=0; present=1; notice.clear(); code.clear();
}
bool Session::open(int port,bool loopback) {
    leave();
    wire=std::make_unique<Transport>();
    SOCKET& s=wire->server;
    s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_port=htons(static_cast<unsigned short>(port));
    addr.sin_addr.s_addr=htonl(loopback?INADDR_LOOPBACK:INADDR_ANY);
    if(s==INVALID_SOCKET || !prepare(s) || bind(s,reinterpret_cast<sockaddr*>(&addr),sizeof addr) ||
       listen(s,4)) { leave(); notice="开房失败，请检查端口"; return false; }
    code=encode_room(loopback?INADDR_LOOPBACK:local_address());
    mode=Host; notice="房间已开启";
    return true;
}
bool Session::join(const std::string& ip,int port) {
    leave();
    wire=std::make_unique<Transport>();
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_port=htons(static_cast<unsigned short>(port));
    unsigned address=0;
    if(decode_room(ip,address)) addr.sin_addr.s_addr=htonl(address);
    else if(inet_pton(AF_INET,ip.c_str(),&addr.sin_addr)!=1) {
        leave(); notice="房间码或地址无效"; return false;
    }
    SOCKET s=dial(addr);
    wire->links[0].attach(s);
    if(s==INVALID_SOCKET) {
        leave(); notice="无法连接房主"; return false;
    }
    mode=Client; seat=-1; notice="正在连接";
    return true;
}
bool Session::relay(const std::string& address,int port,std::string invite) {
    const bool host=invite.empty();
    if(!host && (invite.size()!=8 || invite[0]!='R' ||
       invite.find_first_not_of("ABCDEFGHJKLMNPQRSTUVWXYZ23456789")!=std::string::npos)) {
        notice="中继码无效";return false;
    }
    if(!join(address,port)) return false;
    code=host ? make_relay_code():invite;
    auto& broker=wire->broker;
    broker.sin_family=AF_INET;
    broker.sin_port=htons(static_cast<unsigned short>(port));
    inet_pton(AF_INET,address.c_str(),&broker.sin_addr);
    if(host) {
        mode=Host;
        seat=0;
        wire->waiting.attach(wire->links[0].s);
        wire->links[0].s=INVALID_SOCKET;
    }
    wire->greeting=true;
    notice="正在连接中继";
    return true;
}
bool Session::queued_use(int slot) const {
    if(!wire)return false;
    const auto& queue=wire->links.at(slot).pending;
    return std::any_of(queue.begin(),queue.end(),[](const Controls& c){return c.use;});
}
bool Session::awaiting_relay() const {
    return mode==Host&&wire&&wire->offered&&!wire->registered&&present!=15;
}

void Session::poll(Voyage& world) {
    if(mode==Offline) return;
    SOCKET incoming=INVALID_SOCKET;
    if(wire->broker.sin_port!=0) {
        bool host=mode==Host;
        auto& pending=host?wire->waiting:wire->links[0];
        // The spare listener is a separate connection from each joined peer.
        // Losing it must never tear down those pairs or the host's world.
        auto retry=[&]{
            pending.attach(INVALID_SOCKET);
            wire->registered=false;
            wire->retryAt=Clock::now()+std::chrono::milliseconds(wire->retryMs);
            wire->retryMs=std::min(8000,wire->retryMs*2);
            notice="中继暂不可用，正在恢复房间";
        };
        if(host && pending.s==INVALID_SOCKET && present!=15 && Clock::now()>=wire->retryAt) {
            pending.attach(dial(wire->broker));
            wire->greeting=true; wire->registered=false;
            if(pending.s==INVALID_SOCKET)retry();
        }
        if(pending.s!=INVALID_SOCKET && (host||seat<0) && (host||!wire->registered)) {
            if(wire->greeting && pending.tx.empty()) {
                auto hello=(host?"H":"J")+code;
                pending.tx.assign(hello.begin(),hello.end());
                wire->greeting=false;
            }
            bool failed=false;
            if(!pending.tx.empty()) {
                fd_set writable,errors;
                FD_ZERO(&writable); FD_SET(pending.s,&writable);
                FD_ZERO(&errors); FD_SET(pending.s,&errors);
                timeval instant{};
                int result=select(0,nullptr,&writable,&errors,&instant);
                if(result<0||FD_ISSET(pending.s,&errors))failed=true;
                else if(result>0&&FD_ISSET(pending.s,&writable))failed=!pending.flush();
            }
            char answer=0;
            if(!failed && pending.tx.empty()) {
                int n=recv(pending.s,&answer,1,0);
                failed=n==0||(n<0&&WSAGetLastError()!=WSAEWOULDBLOCK);
            }
            if(answer=='W'&&host) {
                if(!wire->registered)notice="中继已就绪";
                wire->registered=wire->offered=true;
                pending.last=Clock::now();
                wire->retryMs=500;
            }
            if(answer=='K') {
                wire->registered=true;
                if(host) {incoming=pending.s;pending.s=INVALID_SOCKET;}
                else pending.last=Clock::now();
            }
            const auto timeout=std::chrono::seconds(wire->registered?15:6);
            if(failed||answer=='N'||answer=='F'||(pending.s!=INVALID_SOCKET&&Clock::now()-pending.last>timeout)) {
                if(host&&wire->offered)retry();
                else{
                    leave();
                    notice=answer=='F'?"房间已满":answer=='N'?"房间码无效":"中继连接中断";
                    return;
                }
            }
            if(!host && !wire->registered) return;
        }
    }
    if(mode==Client && seat<0) {
        auto& link=wire->links[0];
        fd_set writing,errors;
        FD_ZERO(&writing); FD_ZERO(&errors);
        FD_SET(link.s,&writing); FD_SET(link.s,&errors);
        timeval tv{};
        select(0,nullptr,&writing,&errors,&tv);
        if(FD_ISSET(link.s,&errors)||Clock::now()-link.last>std::chrono::seconds(6)) {
            leave(); notice="无法连接房主"; return;
        }
        if(!FD_ISSET(link.s,&writing)) return;
        if(!wire->sentHello) {
            Packet identity;
            unsigned tag=signature;
            identity.field(tag);
            for(auto& word:ticket) identity.field(word);
            link.tx=identity.bytes;
            wire->sentHello=true;
        }
        if(!link.flush()) {leave();notice="房间握手失败";return;}
    }
    if(mode==Host) {
        for(int i=1;i<4;++i) if(!(present&(1u<<i)) && wire->keys[i]!=std::array<unsigned,4>{}
                && Clock::now()>=wire->expiry[i]) {
            if(world.helm==i) {
                world.boat={0,.62f,-7};world.helm=-1;world.speed=world.course=0;
            }
            if(world.owner==i) {
                world.owner=-1;
                world.parcel=world.crew[i].driving?Vector3{0,1.2f,-3}:world.crew[i].pos;
            }
            if(world.job.core==i) world.job.core=-1;
            wire->keys[i]={};
            world.held&=~(1u<<i);
            world.lift.riders&=~(1u<<i);
            world.crew[i]=arrival(i);
            world.council.votes[i]=0;
        }
        if(wire->server!=INVALID_SOCKET) incoming=accept(wire->server,nullptr,nullptr);
        if(incoming!=INVALID_SOCKET) {
            if(prepare(incoming)) for(auto& app:wire->applicants) if(app.s==INVALID_SOCKET) {
                app={};
                app.start=Clock::now();app.s=incoming;incoming=INVALID_SOCKET;break;
            }
            close_socket(incoming);
        }
        for(auto& app:wire->applicants) {
            if(app.s==INVALID_SOCKET) continue;
            int n=recv(app.s,reinterpret_cast<char*>(app.hello)+app.length,int(sizeof app.hello)-app.length,0);
            if(Clock::now()-app.start>std::chrono::seconds(5)||!n||(n<0&&WSAGetLastError()!=WSAEWOULDBLOCK)) {
                close_socket(app.s);continue;
            }
            if(n<0) continue;
            app.length+=n;
            if(app.length!=sizeof app.hello) continue;
            std::array<unsigned,4> key{};
            std::copy_n(app.hello+1,4,key.begin());
            if(app.hello[0]!=signature||key==std::array<unsigned,4>{}) {close_socket(app.s);continue;}
            int index=1;
            while(index<4 && wire->keys[index]!=key) ++index;
            bool reconnect=index!=4;
            if(!reconnect) {
                index=1;
                while(index<4 && wire->keys[index]!=std::array<unsigned,4>{}) ++index;
            }
            if(index==4 || (present&(1u<<index))) {
                const unsigned full[]={signature,4,4};
                send(app.s,reinterpret_cast<const char*>(full),sizeof full,0);
                close_socket(app.s);
            } else {
                wire->keys[index]=key;
                wire->links[index].attach(app.s);
                app.s=INVALID_SOCKET;
                present|=1u<<index;
                world.held&=~(1u<<index);
                // A friend takes over the partner in place, even on an elevator.
            }
        }
    }
    for(int i=0;i<4;++i) {
        auto& link=wire->links[i];
        if(link.s==INVALID_SOCKET) continue;
        bool ok=false,full=false;
        try {
            ok=link.read([&](Packet& pkt){
                if(mode==Client) {
                    if(pkt.bytes.size()==4) {
                        unsigned status=0; pkt.field(status); full=status==4;
                        throw std::runtime_error("room refused");
                    }
                    Voyage next;
                    int id=0;
                    unsigned players=0;
                    pkt.snapshot(next,id,players);
                    if(pkt.cursor!=pkt.bytes.size()) throw std::runtime_error("snapshot");
                    world=next; seat=id; present=players; notice.clear();
                } else {
                    Controls next;
                    unsigned sequence=0,phase=0;
                    pkt.fields(sequence,phase);
                    pkt.controls(next);
                    if(sequence<=link.sequence) return;
                    link.sequence=sequence;
                    if(next.day==world.book.day&&phase==command_phase(world))link.receive(next,phase);
                }
            });
        } catch(const std::runtime_error&) {}
        if(ok) continue;
        if(mode==Client) {
            leave(); notice=full?"房间已满":"已断开连接"; return;
        }
        link.attach(INVALID_SOCKET);
        present&=~(1u<<i);
        wire->expiry[i]=Clock::now()+std::chrono::seconds(90);
        world.held|=1u<<i;
        world.crew[i].walking=false;
        if(world.helm==i) world.speed=0;
        notice="好友掉线，保留席位 90 秒";
    }
}

void Session::step(Voyage& world,Controls local,float dt) {
    auto& c=world.council;
    if(mode!=Client && world.online!=present) {
        c.ready=0; c.pause=0; world.job.finishVotes=0;
        if(!world.book.worked) world.book.assignedBuyer=c.winner(present);
    }
    world.online=present;
    local.day=world.book.day;
    if(mode==Offline) {
        world.held=0;
        c.apply(present,0,local,world.book);
        world.tick(0,local,dt);
        world.assistants(dt);
        world.advance(dt);
        return;
    }
    if(mode==Client && seat<0) return;
    if(mode==Host) {
        auto apply=[&](int i,Controls input,float seconds) {
            // In a simultaneous reassignment and ready command, lock the new
            // choice only after the player has had the opportunity to make it.
            bool lockAfter=input.duty>=0&&input.ready==1;
            if(lockAfter)input.ready=-1;
            c.apply(present,i,input,world.book);
            if(!c.paused(present))world.tick(i,input,seconds);
            if(lockAfter)c.apply(present,i,{.day=input.day,.ready=1},world.book);
        };
        apply(0,local,dt);
        for(int i=1;i<4;++i) if(present&(1u<<i)) {
            auto& link=wire->links[i];
            if(link.motion.day!=world.book.day||link.phase!=command_phase(world)){
                link.motion={};
                link.pending.clear();
            }
            for(const auto& event:link.pending) {
                if(link.phase!=command_phase(world))break;
                apply(i,event,0);
            }
            link.pending.clear();
            if(!c.paused(present))world.tick(i,link.motion,dt);
        }
        if(!c.paused(present)) {world.assistants(dt);world.advance(dt);}
    }
    wire->elapsed+=dt;
    bool send_now=wire->elapsed>=.032f||discrete(local);
    if(send_now) wire->elapsed=0;
    for(int i=0;i<4;++i) {
        auto& link=wire->links[i];
        if(link.s==INVALID_SOCKET) continue;
        try {
            if(send_now) {
                Packet packet;
                if(mode==Client) {
                    ++link.sequence;
                    auto phase=command_phase(world);
                    packet.fields(link.sequence,phase);
                    packet.controls(local);
                }
                else { int id=i; packet.snapshot(world,id,present); }
                link.queue(packet);
            }
            if(!link.flush()) shutdown(link.s,SD_BOTH);
        } catch(const std::runtime_error&) { shutdown(link.s,SD_BOTH); }
    }
}
}
