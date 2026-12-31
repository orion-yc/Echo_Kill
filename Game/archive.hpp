#pragma once
#include "economy.hpp"
#include "raylib.h"
#include <filesystem>

namespace ek {
struct Voyage;
struct Profile {
    int sign=0,codex=0;
    bool load(const std::filesystem::path& dir);
    bool unlock(const std::filesystem::path& dir,const Ledger& b);
    bool start(Voyage& g,int port) const;
};
bool retry_week(Voyage& g,const std::filesystem::path& dir);
bool cycle_check(std::string& report);
bool store_book(const std::filesystem::path& root, const Ledger& b);
bool restore_book(const std::filesystem::path& root, Ledger& b,bool* recovered=nullptr);
int recovery_test();
bool verify_locked_save(const std::filesystem::path& dir);
int save_test(bool read);
void history_ui(Font ui,const Ledger& b,int selectedDay);
}
