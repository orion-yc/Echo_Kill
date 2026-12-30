#pragma once
#include <filesystem>
#include <string>

namespace ek {
namespace fs = std::filesystem;
fs::path init_storage(bool testing);
std::string chinese_font();
}
