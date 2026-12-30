#include "invite.hpp"
#include <cstdint>
#include <random>
#include <string_view>

namespace ek {
namespace {
constexpr std::string_view letters="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
}
std::string encode_room(unsigned ip) {
    auto encoded=(std::uint64_t(ip)<<3) | ((ip^(ip>>8)^(ip>>16)^(ip>>24))&7);
    std::string s="LAAAAAAA";
    for(int i=7;i>0;i--) { s[i]=letters[encoded&31u]; encoded>>=5; }
    return s;
}
bool decode_room(std::string code,unsigned& ip) {
    if(code.size()!=8||code[0]!='L') return false;
    std::uint64_t encoded=0;
    for(unsigned i=1;i<code.size();++i) {
        auto value=letters.find(code[i]);
        if(value==letters.npos) return false;
        encoded=encoded*32+value;
    }
    ip=unsigned(encoded>>3);
    return ip!=0 && (ip>>24)<224 && encode_room(ip)==code;
}
std::string make_relay_code(){
    std::random_device source;
    std::string code="R";
    for(int i=0;i<7;i++) code+=letters[source()&31];
    return code;
}
}
