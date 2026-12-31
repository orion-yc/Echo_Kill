#pragma once
#include "economy.hpp"
#include "raylib.h"
namespace ek {
struct TradeEffects {
    int trust=0, passage=0;
    int premium(int buyer) const;
};
TradeEffects trade_effects(const Ledger& b,int through=21);
struct Shipment {
    int sourceDay=0, code=0, buyer=-1, tier=0, recovery=0, handoff=0;
    int recoveryDay=0;
    Inquiry action=Inquiry::None;
    TradeEffects before{},after{};
};
Shipment trace(const Ledger& b,int day);
int returned_on(const Ledger& b,int date);
const char* clue(int buyer);
bool return_check(std::string& report);
const char* choice(int source,int buyer);
void apply_return(Offer& offer,int source,int buyer);
bool bonus_check(std::string& report);
bool inquiry_check(std::string& report);
const char* consequence(Inquiry action,int buyer);
const char* inquiry_name(Inquiry action);
const char* buyer_name(int id);
const char* site_name(int id);
const char* handoff_name(int id);
int next_record(const Ledger& b,int day,int direction);
int chart_record(const Ledger& b,bool fromLedger);
int paired_record(const Ledger& b,int selected);
void map_ui(Font ui,const Ledger& b,int selected,bool host=true,bool paused=false);
bool trace_check(std::string& report);
}
