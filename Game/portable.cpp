#include "portable.hpp"
#include <windows.h>

namespace ek {
fs::path init_storage(bool testing) {
    wchar_t bin[32768]{};
    if (!GetModuleFileNameW(nullptr, bin, 32768)) throw std::runtime_error("executable path");
    const auto base = fs::path(bin).parent_path();
    const auto dir = base / "UserData" / (testing ? "Test" : "Player");
    fs::create_directories(dir / "Temp");
    SetEnvironmentVariableW(L"TEMP", (dir / "Temp").c_str());
    SetEnvironmentVariableW(L"TMP", (dir / "Temp").c_str());
    SetEnvironmentVariableW(L"__GL_SHADER_DISK_CACHE", L"0");
    fs::current_path(base);
    return dir;
}
std::string chinese_font() {
    wchar_t sys[MAX_PATH]{};
    GetWindowsDirectoryW(sys, MAX_PATH);
    for (auto name : {"simhei.ttf","simkai.ttf","simfang.ttf"}) {
        auto font = fs::path(sys)/"Fonts"/name;
        if (fs::exists(font)) return font.string();
    }
    return {};
}
}
