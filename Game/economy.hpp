#pragma once
#include <array>
#include <memory>
#include <string>

namespace ek {
enum class Inquiry : int { None, Investigate, Repay, Conceal, Accuse, Negotiate };
enum class Work : int { Salvage, Press, Shop, Repair, Refine, Upgrade, Count };
enum class Issue : int { None, Parts, Common, Cash, Locked, Busy, OneUpgrade };
struct Forecast {
    Issue issue=Issue::None;
    int shortage=0;
    int cash=0,parts=0,common=0,refined=0,wall=0,heat=0;
    int runs=0;
    bool upgrade=false;
    bool borrowed=false,automated=false;
};
struct Offer {
    int pay=0, amount=2, tier=1;
    int defense=0, heat=0, parts=0, nextWave=0, nextCatch=0;
};
struct Receipt {
    int day=0,buyer=-1,paid=0,cash=0,parts=0,common=0,refined=0,wall=0,heat=0,tide=0;
    bool inspection=false;
    std::array<Work,4> crew{};
    bool operator==(const Receipt&) const = default;
};
struct NightPreview {
    Receipt receipt{};
    int defense=0,heat=0,failure=0;
};
struct Workshop {
    int salvage=1, dismantled=0, symbol=0, blueprints=0;
    int slots=1, queued=0;
    std::array<int,4> queueOwners{};
    bool sampleClaimed=false;
    int debt=0;
    bool explored=false;
    std::array<std::array<int,2>,3> mounts{};
    int pattern() const {return (dismantled*2+1)%3;}
    bool fitted(int station,int upgrade) const;
    bool fit(int station,int upgrade);
    bool remove(int station,int socket,bool afterWork);
};
struct Ledger {
    // Host-only snapshot at the last week boundary. Never chain previous weeks.
    std::shared_ptr<const Ledger> weekStart;
    // If repayment failed at dawn, the last day the player could change
    // the outcome was yesterday. Do not retry from an insolvent checkpoint.
    int retry_boundary() const {
        const int lastChoice=day-int(failure==1&&!settled&&day>1);
        return (lastChoice-1)/7*7;
    }
    bool matches_start(const Ledger& prior) const;
    int port=0, sign=0, codex=0;
    int reputation=0, shadow=0, assisted=0, route=0, stage=0;
    bool witness=false;
    int credit() const;
    int secret() const;
    unsigned routes() const;
    bool rescue_plan(int option);
    bool final_vote() const {return day==21&&settled&&!failure&&!route;}
    int warehouse=1,regular=-1,locker=0;
    int mother=0; // nameplate, control core, complete machine, substitute
    int extension=0, craneRights=0;
    bool expand(int option);
    bool expanded() const {return mother>=3&&extension&&craneRights;}
    bool lightsLost=false;
    bool transfer();
    void renew();
    Workshop bench;
    int day=1,cash=8,parts=2,common=0,refined=0,wall=5,heat=0;
    int waveBonus=0,salvageBonus=0,ordered=-1;
    int nextWave=0,nextCatch=0;
    static constexpr int workers=4;
    int machines=1;
    std::array<Work,4> jobs{Work::Salvage,Work::Press,Work::Shop,Work::Repair};
    int completed=0,pressCount=0,assignedBuyer=0;
    bool worked=false, improved=false, pendingUpgrade=false, canRefine=false, running=false;
    bool settled=false,inspected=false;
    int failure=0;
    std::array<Receipt,21> receipts{};
    std::array<Inquiry,6> inquiries{};
    bool beacon=false,pump=false,verified=false,negotiated=false;
    bool rescued=false;
    int forgery() const {return day%3==0?(day/3)%3:-1;}
    bool inquire(Inquiry action);
    int trust() const;
    int passage() const;
    bool settle();
    bool assign(int worker,Work work);
    bool reserve(Work work,unsigned eligible=15);
    Forecast forecast() const;
    NightPreview preview(int buyer) const;
    bool work();
    bool dawn();
    Offer quote(int buyer) const;
    bool ship(int buyer);
    int swell() const;
};
bool market_check(std::string& report);
bool work_check(std::string& report);
bool growth_check(std::string& report);
bool night_check(std::string& report);
bool week_check(std::string& report);
}
