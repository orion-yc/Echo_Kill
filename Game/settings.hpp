#pragma once
#include "acoustics.hpp"
#include "portable.hpp"
#include <array>

namespace ek {
enum Binding { Ahead, Back, Left, Right, Sprint, Use, Other, Drop, Mark, Book, Chart, BindCount };
struct Preferences {
    int window=0,quality=1,fps=1,sensitivity=100,shake=35;
    Levels sound{};
    bool tips=true;
    std::array<int,BindCount> keys={KEY_W,KEY_S,KEY_A,KEY_D,KEY_LEFT_SHIFT,KEY_E,
        KEY_F,KEY_SPACE,KEY_Q,KEY_B,KEY_M};
    bool save(const fs::path& data) const;
    bool load(const fs::path& data);
    bool bind(int i,int code);
    int ready_key() const {return keys[Book]==KEY_SPACE||keys[Chart]==KEY_SPACE?KEY_F6:KEY_SPACE;}
    const char* ready_label() const {return ready_key()==KEY_F6?"F6":"空格";}
    std::string key(Binding b) const;
    std::string hint(std::string_view text) const;
    void display() const;
    bool operator==(const Preferences&) const=default;
};
struct Options {
    Preferences draft;
    bool open=false, listening=false, keyboard=false;
    int row=0;
    const char* error="";
    void show(const Preferences& active);
    bool input(Preferences& active,const fs::path& data);
    void draw(Font ui) const;
};
extern Preferences prefs;
void sample_keys();
bool tapped(int code);
void type_room(std::string& address);
void begin_ui();
int preferences_test(bool read);
}
