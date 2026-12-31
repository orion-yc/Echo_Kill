#include "settings.hpp"
#include <algorithm>
#include <fstream>
#include <set>

namespace ek {
Preferences prefs;
static std::array<bool,512> edges{};
static std::string physicalText;
static int firstKey=0;
void sample_keys(){
    edges.fill(false);
    physicalText.clear();
    firstKey=0;
    for(int code=GetKeyPressed();code;code=GetKeyPressed()) {
        if(!firstKey)firstKey=code;
        if(code>0&&code<int(edges.size()))edges[code]=true;
        if((code>=KEY_ZERO&&code<=KEY_NINE)||(code>=KEY_A&&code<=KEY_Z)||code==KEY_PERIOD)
            physicalText+=char(code);
    }
}
void type_room(std::string& address){
    // Prefer translated characters. Physical letter/digit keys still work when
    // the keyboard layout or input method produces no ASCII text.
    std::string typed;
    for(int c=GetCharPressed();c;c=GetCharPressed()){
        if(c>='a'&&c<='z') c-=32;
        if((c>='0'&&c<='9')||c=='.'||(c>='A'&&c<='Z'))typed+=char(c);
    }
    if(typed.empty())typed=physicalText;
    if(address.size()<15)address+=typed.substr(0,15-address.size());
}
bool tapped(int code){
    return code>0&&code<int(edges.size())&&(edges[code]||IsKeyPressed(code));
}
namespace {
constexpr const char* modes[]{"1280 x 720","1600 x 900","1920 x 1080","无边框全屏"};
constexpr const char* qualities[]{"低","中","高"};
constexpr const char* caps[]{"不限","60","90","120"};
constexpr const char* controls[]{"前进","后退","向左","向右","快走","互动 / 登艇","辅助操作","放下货物","呼叫标记","打开账本","打开港图"};
constexpr const char* titles[]{"窗口模式","画面质量","帧率上限","鼠标灵敏度","镜头振动","总音量","风雨与海浪","机械与引擎","警报与交互","首单引导"};
bool allowed(int code) {
    // The remaining letters and numbers have fixed shortcuts in station panels.
    return (code>=KEY_A&&code<=KEY_Z&&std::string_view("IKLNPRTVXYZ").find(char(code))==std::string_view::npos)
        ||code==KEY_SPACE||code==KEY_LEFT_SHIFT||code==KEY_LEFT_CONTROL||code==KEY_RIGHT_SHIFT;
}
std::string name(int code){
    switch(code){
        case KEY_LEFT_SHIFT:return "SHIFT";
        case KEY_RIGHT_SHIFT:return "RSHIFT";
        case KEY_LEFT_CONTROL:return "CTRL";
        case KEY_SPACE:return "空格";
        default: return std::string(1,char(code));
    }
}
}
bool Preferences::save(const fs::path& data) const {
    auto temp=data/"settings.tmp";
    std::ofstream out(temp,std::ios::trunc);
    out<<"EK1 "<<window<<' '<<quality<<' '<<fps<<' '<<sensitivity<<' '<<shake<<' '
       <<sound.master<<' '<<sound.environment<<' '<<sound.equipment<<' '<<sound.signals<<' '<<tips<<'\n';
    for(auto code:keys) out<<code<<' ';
    out<<'\n';out.close();
    if(!out) return false;
    std::error_code ec;
    fs::rename(temp,data/"settings.cfg",ec);
    return !ec;
}
bool Preferences::load(const fs::path& data){
    Preferences p;
    std::ifstream in(data/"settings.cfg");
    std::string version;
    auto& s=p.sound;
    if(!(in>>version>>p.window>>p.quality>>p.fps>>p.sensitivity>>p.shake>>
        s.master>>s.environment>>s.equipment>>s.signals>>p.tips)||version!="EK1") return false;
    if(p.window<0||p.window>3||p.quality<0||p.quality>2||p.fps<0||p.fps>3||
        p.sensitivity<20||p.sensitivity>250) return false;
    for(int v:{p.shake,s.master,s.environment,s.equipment,s.signals}) if(v<0||v>100) return false;
    std::set<int> seen;
    for(auto& k:p.keys) if(!(in>>k)||!allowed(k)||!seen.insert(k).second) return false;
    *this=p;
    return true;
}
bool Preferences::bind(int i,int code) {
    if(i<0||i>=BindCount||!allowed(code)) return false;
    auto match=std::find(keys.begin(),keys.end(),code);
    if(match!=keys.end()) std::swap(*match,keys[i]);
    else keys[i]=code;
    return true;
}
std::string Preferences::key(Binding b) const {return name(keys[b]);}
std::string Preferences::hint(std::string_view text) const{
    std::string out;
    static const Preferences original;
    for(size_t i=0;i<text.size();){
        if(text[i]<'A'||text[i]>'Z') {out+=text[i++];continue;}
        auto start=i++;
        while(i<text.size()&&text[i]>='A'&&text[i]<='Z') ++i;
        if(i-start!=1||(i<text.size()&&text[i]>='0'&&text[i]<='9')) {
            out+=text.substr(start,i-start);continue;
        }
        auto it=std::find(original.keys.begin(),original.keys.end(),int(text[start]));
        if(it==original.keys.end()) out+=text[start];
        else out+=name(keys[it-original.keys.begin()]);
    }
    return out;
}
void Preferences::display() const {
    int cap[]={0,60,90,120};
    SetTargetFPS(cap[fps]);
    if(IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)!=(window==3)) ToggleBorderlessWindowed();
    if(window==3) return;
    const int monitor=GetCurrentMonitor();
    int width=GetMonitorWidth(monitor),height=GetMonitorHeight(monitor);
    auto origin=GetMonitorPosition(monitor);
    int w=std::min(1280+window*320,width);
    int h=std::min(720+window*180,height-52);
    SetWindowSize(w,h);
    SetWindowPosition(int(origin.x)+(width-w)/2,int(origin.y)+(height-h)/2);
}
void begin_ui(){
    float sx=GetScreenWidth()/1280.f,sy=GetScreenHeight()/720.f,ratio=std::min(sx,sy);
    BeginMode2D({{640*(sx-ratio),360*(sy-ratio)},{},0,ratio});
}
void Options::show(const Preferences& active){
    *this={};draft=active;open=true;
}
bool Options::input(Preferences& active,const fs::path& data){
    if(listening){
        int key=firstKey;
        if(!key) return false;
        if(key==KEY_ESCAPE||draft.bind(row,key)){ listening=false;error=""; }
        else error="该键是固定快捷键，请换一个字母键、空格、Shift 或左 Ctrl";
        return false;
    }
    if(tapped(KEY_ESCAPE)) {open=false;return false;}
    if(tapped(KEY_TAB)){keyboard=!keyboard;row=0;error="";}
    if(tapped(KEY_HOME)) draft={};
    int count=keyboard?BindCount:10;
    row=(row+count+tapped(KEY_DOWN)-tapped(KEY_UP))%count;
    if(tapped(KEY_F10)){
        if(!draft.save(data)) {error="无法保存设置，请检查游戏所在目录";return false;}
        active=draft;open=false;return true;
    }
    if(keyboard) {
        if(tapped(KEY_ENTER)) listening=true;
        return false;
    }
    int delta=tapped(KEY_RIGHT)-tapped(KEY_LEFT);
    if(!delta) return false;
    auto& s=draft.sound;
    int* values[]={&draft.window,&draft.quality,&draft.fps,&draft.sensitivity,&draft.shake,
        &s.master,&s.environment,&s.equipment,&s.signals};
    if(row==9) draft.tips=!draft.tips;
    else if(row<3){
        int n=row==1?3:4;
        *values[row]=(*values[row]+delta+n)%n;
    } else *values[row]=std::clamp(*values[row]+5*delta,row==3?20:0,row==3?250:100);
    return false;
}
void Options::draw(Font ui) const{
    Color gold{255,183,84,255},muted{172,197,198,255},ink{13,26,31,250};
    auto text=[&](const char* label,int x,int y,int size,Color c){
        DrawTextEx(ui,label,{float(x),float(y)},float(size),1,c);
    };
    DrawRectangle(0,0,1280,720,{6,11,18,165});
    DrawRectangle(173,36,934,647,ink);
    DrawRectangle(173,36,934,4,gold);
    text("七号泊位   /   设置",216,72,29,RAYWHITE);
    text("画面与声音",709,81,19,keyboard?muted:gold);
    text("键位",864,81,19,keyboard?gold:muted);
    text("TAB  切换",966,81,16,muted);
    const auto& s=draft.sound;
    int percent[]={0,0,0,draft.sensitivity,draft.shake,s.master,s.environment,s.equipment,s.signals};
    for(int i=0;i<(keyboard?int(BindCount):10);i++){
        int y=130+i*39;
        bool on=i==row;
        if(on){
            DrawRectangle(207,y,866,37,{46,66,68,255});
            DrawRectangle(207,y,4,37,gold);
        }
        text(keyboard?controls[i]:titles[i],230,y+9,19,on?gold:RAYWHITE);
        std::string value;
        if(keyboard) value=on&&listening?"按下新按键":name(draft.keys[i]);
        else if(i==0) value=modes[draft.window];
        else if(i==1) value=qualities[draft.quality];
        else if(i==2) value=caps[draft.fps];
        else if(i==9) value=draft.tips?"开启":"关闭";
        else {
            value=std::to_string(percent[i])+"%";
            DrawRectangle(479,y+16,304,5,{65,89,92,255});
            DrawRectangle(479,y+16,304*percent[i]/(i==3?250:100),5,on?gold:muted);
        }
        text(value.c_str(),879,y+8,19,on?gold:muted);
        if(on&&!keyboard){text("<",843,y+7,20,gold); text(">",1036,y+7,20,gold);}
    }
    text(error[0]?error:keyboard&&draft.ready_key()==KEY_F6?
        "空格已分配给账本或港图。联机按 F6 准备，再按一次取消。":
        keyboard?"回车改键，重复按键互换。数字、功能键与菜单快捷键固定。":
        "上下选择，左右调整。画质控制阴影与海浪细节。",224,571,17,muted);
    DrawLine(220,607,1056,607,{60,86,89,255});
    text(listening?"ESC  取消改键":"F10  保存并应用         HOME  恢复默认         ESC  放弃修改",222,631,19,gold);
}
int preferences_test(bool read) {
    auto dir=init_storage(true)/"Preferences";
    fs::create_directories(dir);
    std::ofstream log(dir/"check.log",read?std::ios::app:std::ios::trunc);
    Preferences expected;
    expected.sound={60,0,90,25};expected.shake=0;expected.window=2;
    expected.fps=0;expected.sensitivity=135;expected.quality=2;expected.tips=false;
    if(!expected.bind(Ahead,KEY_A)||!expected.bind(Use,KEY_H)||expected.bind(Drop,KEY_R)||
        expected.keys[Left]!=KEY_W) return 101;
    if(!read){
        if(!Preferences{}.save(dir)||!expected.save(dir)) return 102;
        log<<"wrote settings, swapped W/A, E -> H"<<std::endl;
    } else {
        Preferences loaded;
        if(!loaded.load(dir)||loaded!=expected||loaded.hint("E 互动 F1 WASD")!="H 互动 F1 WASD") return 103;
        auto invalid=dir/"Rejected";
        fs::create_directories(invalid);
        std::ofstream(invalid/"settings.cfg")<<"EK1 0 1 2 1";
        if(loaded.load(invalid)||loaded!=expected) return 104;
        log<<"restored 1080p, high, uncapped, 135%, shake=0, 60/0/90/25, all keys; rejected partial file\n";
    }
    return 0;
}
}
