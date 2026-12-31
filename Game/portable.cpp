#include "portable.hpp"
#include <windows.h>
#include <imm.h>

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
    return "Content/Fonts/SourceHanSansCN-Regular.otf";
}
bool game_input(void* window) {
    // Movement, shortcuts and the ASCII-only invite field use direct input.
    // Restrict this change to the HWND owned by this process.
    auto hwnd=static_cast<HWND>(window);
    if(!hwnd||GetWindowThreadProcessId(hwnd,nullptr)!=GetCurrentThreadId()) return false;
    ImmAssociateContextEx(hwnd,nullptr,0);
    auto context=ImmGetContext(hwnd);
    if(!context)return true;
    ImmReleaseContext(hwnd,context);
    return false;
}
}
