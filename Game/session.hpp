#pragma once
#include "voyage.hpp"
#include <memory>

namespace ek {
class Session {
    struct Transport;
    std::unique_ptr<Transport> wire;
    std::array<unsigned,4> ticket{};
public:
    enum Mode { Offline, Host, Client };
    Mode mode=Offline;
    int seat=0;
    unsigned present=1;
    std::string notice;
    std::string code;
    Session();
    ~Session();
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    bool open(int port, bool loopback=false);
    bool join(const std::string& ip,int port);
    bool relay(const std::string& address,int port,std::string invite={});
    bool awaiting_relay() const;
    void leave();
    void poll(Voyage& world);
    void step(Voyage& world,Controls local,float dt);
    bool queued_use(int slot) const;
};

int room_test(const std::string& role,int port);
int relay_recovery_test(int port);
int fleet_test(int count,int index,int port);
}
