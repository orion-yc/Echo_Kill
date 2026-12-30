#pragma once
#include <array>
#include <string>

namespace ek {
struct Offer {
    int pay=0, amount=2, tier=1;
    int defense=0, heat=0, parts=0, nextWave=0, nextCatch=0;
};
struct Ledger {
    int day=1,cash=8,parts=2,common=0,refined=0,wall=5,heat=0;
    int waveBonus=0,salvageBonus=0,ordered=-1;
    int nextWave=0,nextCatch=0;
    static constexpr int workers=4;
    int machines=1;
    Offer quote(int buyer) const;
    bool ship(int buyer);
    int swell() const;
};
bool market_check(std::string& report);
}
