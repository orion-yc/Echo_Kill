#pragma once
#include <string>
namespace ek {
std::string encode_room(unsigned ip);
bool decode_room(std::string code,unsigned& ip);
std::string make_relay_code();
int relay_service(int port,bool loopbackOnce);
int invite_test(int port);
}
