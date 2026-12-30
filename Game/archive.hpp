#pragma once
#include "economy.hpp"
#include "raylib.h"
#include <filesystem>

namespace ek {
bool store_book(const std::filesystem::path& root, const Ledger& b);
bool restore_book(const std::filesystem::path& root, Ledger& b,bool* recovered=nullptr);
int recovery_test();
int save_test(bool read);
void history_ui(Font ui,const Ledger& b,int page);
}
