#include "render.hpp"
#include "tailoring.hpp"
#include "rlgl.h"
#include <cmath>
#include <algorithm>

namespace ek {
namespace {
constexpr Color blackiron{36,47,51,255}, zinc{121,132,130,255}, orange{191,78,31,255},
    paint{208,157,63,255}, bulb{255,195,88,255}, blue{45,89,105,255};
bool outfit=false;
void box(float x,float y,float z,float w,float h,float d,Color c) {
    if(outfit&&c.a==255) c.a=250;
    DrawCube({x,y,z},w,h,d,c);
}
void pipe(Vector3 a, Vector3 b,float r,Color c){
    if(outfit&&c.a==255) c.a=250;
    DrawCylinderEx(a,b,r,r,10,c);
}
void frame(Vector3 p,float yaw){
    rlPushMatrix();
    rlTranslatef(p.x,p.y,p.z);
    rlRotatef(-yaw*RAD2DEG,0,1,0);
}
}

void cargo(Vector3 p){
    frame(p,0);
    box(0,0,0,.74f,.55f,.54f,orange);
    for (float y:{-.25f,.25f}) box(0,y,0,.77f,.075f,.57f,blackiron);
    for(float x:{-.23f,.23f}) box(x,0,0,.065f,.61f,.575f,paint);
    for (float z:{-.29f,.29f}){
        box(0,0,z,.25f,.16f,.012f,{212,207,165,255});
        for(int i=0;i<5;i++) box(-.085f+i*.034f,0,z*1.03f,.015f,.09f,.01f,blackiron);
    }
    rlPopMatrix();
}

void boat_model(Vector3 p, float heading, float t) {
    frame(p,heading);
    rlTranslatef(0,.045f*sinf(t*2.7f),0);
    // Cross sections from the stem post to the transom. The lower chine narrows
    // into a keel; the gunwale follows the rising bow.
    struct Hull { float z,width,lip; };
    const Hull ribs[]={{-2.29f,.04f,.54f},{-2.f,.52f,.46f},{-1.58f,.885f,.4f},
        {-1.2f,1,.37f},{-.6f,1.015f,.35f},{.38f,1,.345f},{1.25f,.95f,.33f},{1.8f,.867f,.33f}};
    auto section=[](Hull h,float sign,int i){
        float w=h.width*sign;
        Vector3 line[]={{0,-.87f,h.z},{w*.68f,-.63f,h.z},{w*.96f,-.2f,h.z},
            {w,h.lip-.08f,h.z},{w,h.lip,h.z},{w*.92f,h.lip,h.z},{w*.91f,.039f,h.z},{0,.039f,h.z}};
        return line[i];
    };
    Color materials[]={blackiron,blue,orange,zinc,blackiron,blue,zinc};
    auto face=[](Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color paint){
        auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
        rlBegin(RL_TRIANGLES);
        rlColor4ub(paint.r,paint.g,paint.b,paint.a);
        rlNormal3f(n.x,n.y,n.z);
        for(auto v:{a,b,c,a,c,d}) rlVertex3f(v.x,v.y,v.z);
        rlEnd();
    };
    for(float s:{-1.f,1.f}){
        for(int j=1;j<int(std::size(ribs));j++){
            auto a=ribs[j-1],b=ribs[j];
            if(s<0) std::swap(a,b);
            for(int i=0;i<7;i++)
                face(section(a,s,i),section(a,s,i+1),section(b,s,i+1),section(b,s,i),materials[i]);
            pipe(section(a,s,2),section(b,s,2),.045f,blackiron);
            pipe(section(a,s,4),section(b,s,4),.029f,zinc);
            pipe(section(a,s,5),section(a,s,6),.027f,zinc);
        }
    }
    box(0,-.18f,1.796f,1.74f,.98f,.073f,blue);
    box(0,.31f,1.796f,1.76f,.065f,.095f,zinc);
    for(float side:{-1.f,1.f}){
        for(int i=0;i<3;++i) {
            float z=i-1.f;
            pipe({side*1.06f,-.24f,z},{side*1.07f,.19f,z},.113f,blackiron);
            pipe({side*1.07f,.19f,z},{side*.97f,.37f,z},.019f,{136,126,94,255});
        }
    }
    box(0,.16f,-1.73f,1.8f,.5f,.15f,orange);
    box(0,.4f,-.63f,.93f,.87f,.44f,blackiron);
    box(0,.91f,-.74f,.5f,.12f,.12f,bulb);
    box(0,.25f,1.91f,.57f,.9f,.55f,blackiron);
    for(float s:{1.f,-1.f}){
        pipe({s*.92f,.4f,-1.71f},{0,.48f,-2.22f},.125f,blackiron);
        pipe({s*.91f,.16f,-1.73f},{0,.31f,-2.19f},.17f,orange);
        pipe({s*.87f,.46f,-1.6f},{s*.87f,.72f,-1.6f},.026f,zinc);
        pipe({s*.87f,.73f,-1.6f},{0,.77f,-2.07f},.026f,zinc);
        pipe({s*.76f,.4f,1.36f},{s*.76f,1.09f,1.36f},.027f,zinc);
        box(s*.76f,1.11f,1.36f,.1f,.12f,.1f,s>0?bulb:orange);
    }
    for(int i=0;i<7;++i) box(0,.08f,i*.41f-1.3f,1.7f,.031f,.024f,blackiron);
    for(int i=0;i<6;++i) box(0,.09f+.085f*i,2.195f,.46f,.03f,.027f,zinc);
    pipe({-.31f,.76f,-.46f},{-.31f,1.04f,-.24f},.041f,zinc);
    pipe({-.54f,1.04f,-.24f},{-.08f,1.04f,-.24f},.041f,blackiron);
    rlPopMatrix();
}

void worker(Vector3 p,float yaw,float speed,int seat,bool carrying,int gesture,float phase,bool driving,float cycle) {
    using namespace tailor;
    static constexpr Color coats[]={{153,67,37,255},{49,83,92,255},{170,129,66,255},{78,92,70,255}};
    const Color trousers{49,57,60,255},leather{58,44,35,255},sole{27,29,28,255};
    auto coat=coats[seat%4];
    const auto action=Act(gesture);
    const bool tool=action==Act::Pump||action==Act::Bench||action==Act::Cable;
    const float motion=sinf(PI*phase);
    outfit=true;
    frame(p,yaw);
    if(driving&&carrying) {outfit=false;cargo({0,.38f,.94f});outfit=true;}
    carrying=carrying&&!driving;
    const float widths[]={1.f,.89f,.96f,1.065f};
    const float heights[]={1.f,.94f,1.023f,.975f};
    rlScalef(widths[seat],heights[seat],.94f);
    const bool running=speed>4;
    const float contact=running?.34f:.48f;
    const float rate=running?2.35f:speed>3?2.05f:1.67f;
    const float halfStep=speed*contact/(2*rate*.94f);
    const float walk=speed>0?cosf((cycle+.25f-.5f*contact)*2*PI):0;
    const float bounce=speed>0?(running?.045f:.022f)*sinf(cycle*4*PI):0;
    const float crouch=tool?.17f*motion:action==Act::Collect?.26f*motion:0.f;
    for (float side:{-1.f,1.f}) {
        const float hip=side*.13f;
        const float footCycle=fmodf(cycle+(side>0?0:.5f),1.f);
        const float swing=std::max(0.f,(footCycle-contact)/(1-contact));
        const float lift=speed>0?sinf(swing*PI):0;
        // In stance the boot travels backwards at ground speed. The return
        // stroke lifts the heel and brings the knee forward under the hip.
        const float stride=footCycle<contact?1-2*footCycle/contact:2*swing*swing*(3-2*swing)-1;
        const Vector3 pelvis{hip,.91f-crouch+bounce,0};
        const Vector3 ankle{hip,.14f+lift*(running?.32f:.153f),-halfStep*stride};
        Vector3 knee=Vector3Lerp(pelvis,ankle,.51f);
        const float length=Vector3Distance(pelvis,ankle);
        const float bend=sqrtf(std::max(.0025f,.401f*.401f-.25f*length*length));
        knee.z-=bend;
        knee.y-=bend*ankle.z/std::max(.2f,pelvis.y-ankle.y);
        garment(pelvis,knee,ankle,trousers,false);
        const Vector3 pad=Vector3Lerp(knee,Vector3Lerp(pelvis,ankle,.5f),.2f);
        rlPushMatrix();
        rlTranslatef(hip,pad.y,pad.z);
        rlRotatef(atan2f(pelvis.z-ankle.z,pelvis.y-ankle.y)*RAD2DEG,1,0,0);
        rlTranslatef(0,0,-.072f);
        form(blackiron,{{-.119f,.052f,.028f},{-.086f,.089f,.065f},{-.035f,.102f,.079f},
                        {.047f,.106f,.076f},{.098f,.089f,.055f},{.118f,.057f,.032f}});
        for(float y:{-.048f,-.012f,.024f,.06f})
            pipe({-.058f,y,-.074f},{.058f,y,-.074f},.009f,{78,83,69,255});
        rlPopMatrix();
        // The leather shaft bends with the lower leg. Only the foot and sole
        // pivot off the floor at toe-off; the two parts overlap at the ankle.
        rlPushMatrix();
        rlTranslatef(hip,ankle.y,ankle.z);
        rlRotatef(atan2f(knee.z-ankle.z,knee.y-ankle.y)*RAD2DEG,1,0,0);
        form(leather,{{-.061f,.068f,.079f},{-.007f,.095f,.099f},{.055f,.095f,.097f,0,.005f},
             {.101f,.107f,.108f,0,.004f},{.152f,.113f,.113f},{.167f,.114f,.112f},{.174f,.081f,.08f}});
        form(sole,{{.143f,.114f,.113f},{.158f,.116f,.115f},{.166f,.114f,.113f}});
        for(int i=0;i<3;i++){
            const float z=-.093f-.006f*i,y=i*.036f;
            for(float s:{-1.f,1.f})
                pipe({-.038f*s,y,z},{.038f*s,y+.035f,z-.006f},.0048f,{146,119,85,255});
        }
        rlPopMatrix();
        rlPushMatrix();
        rlTranslatef(hip,ankle.y,ankle.z);
        rlRotatef(-lift*(1-swing)*(running?56.f:25.f),1,0,0);
        rlTranslatef(0,-.14f,0);
        form(sole,{{0,.079f,.148f,-.048f},{.017f,.098f,.169f,-.048f},{.048f,.096f,.168f,-.048f}});
        form(leather,{{.044f,.096f,.168f,-.048f},{.086f,.093f,.16f,-.048f},{.12f,.087f,.147f,-.039f},
             {.159f,.091f,.103f,-.002f},{.20f,.07f,.078f}});
        rlPopMatrix();
    }
    rlTranslatef(0,bounce-crouch,0);
    rlTranslatef(0,.87f,0);
    rlRotatef(-(running?12.f:3.5f)*float(speed>0)-14*crouch,1,0,0);
    if(!carrying&&!tool)rlRotatef(-5*walk,0,1,0);
    rlTranslatef(0,-.87f,0);
    form({coat.r,coat.g,coat.b,242},{{.785f,.12f,.1f},{.8f,.237f,.166f},{.828f,.247f,.175f,0,.012f},
        {.89f,.227f,.154f,0,.015f},{.955f,.193f,.14f},{1.012f,.225f,.168f,0,.013f},
        {1.051f,.208f,.156f,0,.015f},{1.19f,.235f,.175f,-.015f,.012f},
        {1.29f,.25f,.172f,-.009f,.008f},{1.37f,.271f,.148f},{1.414f,.222f,.122f},
        {1.455f,.12f,.096f}},18);
    form(blackiron,{{.9f,.232f,.169f},{.971f,.216f,.161f}});
    form({185,170,128,255},{{1.26f,.26f,.188f,-.014f},{1.295f,.26f,.186f,-.014f}});
    form({67,73,61,255},{{.93f,.098f,.058f,.221f},{.98f,.169f,.119f,.228f},
        {1.08f,.181f,.132f,.229f,.007f},{1.344f,.17f,.125f,.229f,.005f},
        {1.418f,.15f,.104f,.22f},{1.438f,.112f,.04f,.215f}});
    form({99,88,65,255},{{1.21f,.17f,.13f,.241f},{1.31f,.178f,.137f,.241f},
        {1.369f,.173f,.122f,.237f},{1.414f,.148f,.111f,.232f}});
    box(0,1.29f,.39f,.16f,.052f,.015f,paint);
    pipe({0,.934f,-.168f},{0,1.389f,-.207f},.008f,zinc);
    box(0,.939f,-.18f,.078f,.058f,.014f,zinc);
    for(float s:{-1.f,1.f}) {
        const Vector3 a{s*.246f,1.342f,0};
        Vector3 b{s*.34f,1.07f,carrying?-.16f:.125f*walk*s};
        Vector3 c{s*.345f,carrying?1.1f:.80f,carrying?-.49f:.26f*walk*s-.095f};
        if(carrying) {
            c.x=s*.399f;
            c.y-=crouch;
        } else if(driving) {
            b={s*.317f,1.18f,-.18f};
            c={s*.19f,1.01f,-.435f};
        } else if(running&&motion==0) {
            b={s*.313f,1.127f+.07f*walk*s,.22f*walk*s+.033f};
            c={s*.284f,1.14f-.19f*walk*s,.256f*walk*s-.224f};
        } else if(s>0 && motion>0) {
            b.y+=motion*.24f;b.z-=motion*.24f;
            c.y+=motion*(tool?.42f:.58f)+.11f*sinf(phase*PI*4);
            c.z-=motion*.48f;
            if(action==Act::Press || action==Act::Crane) {
                const float aim=action==Act::Press?.85f:1.3f;
                c.y=.80f+motion*(aim-.8f+.13f*(phase-.5f));
                c.z=-.08f-motion*std::clamp((action==Act::Press?p.x+2.72f:3.32f-p.x)/.94f-.10f,.08f,.55f);
                b.y-=.1f*motion;
            }
            if(action==Act::Pump) {
                c.z=-.06f-motion*std::clamp((p.x-10.12f)/.94f-.15f,.05f,.51f);
                b.z=c.z*.48f;
            }
            if(tool) {
                Vector3 top{c.x,c.y+.36f,c.z-.08f};
                pipe(c,top,.031f,zinc);
                pipe({c.x-.09f,top.y,top.z},{c.x+.08f,top.y,top.z},.053f,paint);
            }
        }
        garment(a,b,c,coat,true);
        DrawSphereEx(c,.073f,7,10,{71,53,38,250});
        for(int i=0;i<4;i++){
            auto v=Vector3Add(c,{.01f*s,-.026f,.025f*i-.04f});
            pipe(v,Vector3Add(v,{-.025f*s,-.068f,.005f}),.016f,leather);
        }
        pipe(c,Vector3Add(c,{-.048f*s,-.032f,-.057f}),.024f,leather);
        box(s*.106f,1.12f,.338f,.032f,.245f,.021f,blackiron);
        box(s*.106f,1.148f,.357f,.044f,.039f,.02f,zinc);
        pipe({s*.16f,1.422f,-.085f},{s*.107f,1.22f,-.175f},.025f,blackiron);
        pipe({s*.107f,1.22f,-.175f},{s*.14f,.953f,-.126f},.023f,blackiron);
        box(s*.202f,.914f,.164f,.114f,.16f,.154f,{107,86,58,255});
        box(s*.194f,.953f,.244f,.043f,.049f,.015f,paint);
    }
    form(blackiron,{{1.371f,.16f,.13f},{1.434f,.155f,.134f,0,.008f},{1.495f,.111f,.117f}});
    rlPushMatrix();
    rlTranslatef(0,1.62f,-.025f);
    rlScalef(.72f,.83f,.82f);
    rlTranslatef(0,-1.62f,0);
    form({85,69,53,255},{{1.403f,.068f,.066f,-.078f},{1.48f,.145f,.161f,-.02f},
        {1.613f,.184f,.202f},{1.744f,.158f,.187f},{1.81f,.102f,.125f}});
    const Color hats[]={paint,{49,68,78,255},{153,76,36,255},{110,116,88,255}};
    form(hats[seat],{{1.67f,.221f,.259f,-.04f},{1.693f,.237f,.285f,-.04f},
        {1.71f,.211f,.228f},{1.802f,.192f,.215f},{1.846f,.147f,.19f},
        {1.88f,.102f,.142f},{1.892f,.002f,.002f}},18);
    box(0,1.617f,-.14f,.34f,.105f,.119f,blackiron);
    box(0,1.615f,-.203f,.266f,.066f,.01f,{51,87,103,228});
    box(0,1.759f,-.2f,.135f,.09f,.065f,bulb);
    pipe({0,1.535f,-.12f},{0,1.535f,-.24f},.081f,blackiron);
    for(float s:{-1.f,1.f}){
        pipe({s*.18f,1.61f,0},{s*.225f,1.61f,0},.081f,blackiron);
        pipe({s*.194f,1.36f,.18f},{s*.14f,.932f,.204f},.041f,blackiron);
        box(s*.087f,1.17f,-.198f,.112f,.135f,.041f,coat);
        box(s*.087f,1.211f,-.224f,.114f,.031f,.017f,leather);
    }
    switch(seat) {
    case 0:
        box(-.215f,1.37f,.135f,.134f,.241f,.115f,blackiron);
        pipe({-.232f,1.46f,.15f},{-.28f,1.93f,.18f},.011f,blackiron);
        pipe({.251f,1.327f,-.031f},{.251f,1.351f,-.173f},.075f,blackiron);
        pipe({.251f,1.351f,-.175f},{.251f,1.354f,-.193f},.062f,zinc);
        pipe({.251f,1.354f,-.194f},{.251f,1.355f,-.2f},.045f,bulb);
        for(int i=0;i<3;i++) box(0,1.766f+i*.038f,.165f,.147f-i*.018f,.017f,.068f,blackiron);
        break;
    case 1:
        box(0,1.61f,-.216f,.37f,.33f,.1f,blue);
        box(0,1.63f,-.276f,.31f,.155f,.045f,blackiron);
        box(0,1.631f,-.305f,.245f,.087f,.018f,{38,91,95,228});
        for(int i=0;i<3;i++) pipe({-.146f,1.39f+i*.066f,.373f},{.146f,1.39f+i*.066f,.373f},.03f,i%2?paint:zinc);
        pipe({.225f,.812f,.16f},{.27f,1.216f,.201f},.029f,zinc);
        break;
    case 2:
        for(float s:{-1.f,1.f}) {
            pipe({s*.112f,.868f,.42f},{s*.112f,1.46f,.42f},.101f,blue);
            pipe({s*.112f,1.17f,.42f},{s*.112f,1.234f,.42f},.107f,paint);
            pipe({s*.112f,1.46f,.42f},{s*.112f,1.535f,.42f},.044f,zinc);
            pipe({s*.093f,1.621f,-.187f},{s*.093f,1.621f,-.258f},.078f,blackiron);
            pipe({s*.093f,1.621f,-.258f},{s*.093f,1.621f,-.266f},.064f,{53,120,128,228});
        }
        pipe({.11f,1.5f,.44f},{.262f,1.59f,.12f},.024f,blackiron);
        pipe({.262f,1.59f,.12f},{.052f,1.53f,-.236f},.024f,blackiron);
        break;
    case 3:
        box(0,1.209f,.392f,.47f,.62f,.256f,blackiron);
        for(int i=0;i<4;i++){
            box(0,1.021f+i*.121f,.53f,.416f,.083f,.06f,i%2?paint:orange);
            box(.115f,1.021f+i*.121f,.566f,.071f,.037f,.01f,bulb);
        }
        pipe({-.198f,1.45f,.39f},{-.215f,2.04f,.39f},.021f,zinc);
        DrawSphereEx({-.215f,2.053f,.39f},.062f,8,8,bulb);
        break;
    }
    rlPopMatrix();
    outfit=false;
    if(carrying) cargo({0,1.06f-crouch,-.52f});
    rlPopMatrix();
}

void dock_base() {
    box(0,.32f,2.5f,14,1.64f,14,blackiron);
    box(14,.33f,2.5f,14,1.74f,14,blue);
    for(int i=0;i<20;i++) {
        float z=-1.5f+i*.425f+.2125f;
        for(int j=0;j<2;++j){
            float x=18.f+2*j,y=j?9.2f-(i+1)*.2f:1.2f+(i+1)*.2f;
            box(x,y-.09f,z,2,.18f,.425f,blackiron);
            box(x,y,z+(j?.17f:-.17f),2,.026f,.075f,paint);
        }
    }
    box(19,5.09f,8.25f,4,.22f,2.5f,blue);
    box(19,9.09f,-3,4,.22f,3,blue);
    for(float x:{17.03f,18.97f,20.97f}) {
        pipe({x,2.32f,-1.5f},{x,6.3f,7},.05f,paint);
        pipe({x,10.3f,-1.5f},{x,6.3f,7},.05f,paint);
        for(float z:{-1.4f,1.f,3.5f,6.9f}){
            float h=(z+1.5f)*4/8.5f;
            pipe({x,1.2f+h,z},{x,2.32f+h,z},.035f,zinc);
            pipe({x,9.2f-h,z},{x,10.3f-h,z},.035f,zinc);
        }
    }
    for(float x:{7.1f,16.8f}) for(float z:{-4.39f,9.2f})
        box(x,6.52f,z,.27f,13,.27f,orange);
    for(float h:{1.2f,5.2f,9.2f}){
        for(int i=0;i<4;++i) {
            box(12,h+3.58f,-2+i*3,10,.25f,.18f,blackiron);
            box(12,h+3.41f,-2+i*3,2.25f,.08f,.13f,bulb);
        }
        for(float x:{8.18f,11.22f}){
            box(x,h+1.97f,-4.25f,.1f,4,.1f,orange);
            box(x,h+1.97f,-2.06f,.1f,4,.1f,orange);
        }
        box(11.22f,h+1.31f,-1.92f,.34f,.46f,.2f,paint);
        box(11.22f,h+1.34f,-1.8f,.17f,.15f,.09f,bulb);
    }
    for(int i=0;i<8;++i) {
        float height=(i+1)*.15f, z=1.1f+i*.375f;
        box(6.1f,1.2f+height*.5f,z+.1875f,1.78f,height,.375f,blackiron);
        box(6.1f,1.2f+height,z+.029f,1.78f,.024f,.058f,paint);
    }
    box(6.1f,1.8f,6.7f,1.8f,1.2f,5.2f,blue);
    for(int i=0;i<=8;i++){
        float z=1.2f+i, h=deck({6,0,z});
        pipe({6.95f,h,z},{6.95f,h+1,z},.033f,paint);
    }
    pipe({6.95f,2.3f,1.2f},{6.95f,3.4f,4.2f},.043f,paint);
    pipe({6.95f,3.4f,4.2f},{6.95f,3.4f,9.2f},.043f,paint);
    for(int i=-7;i<7;++i)
        box(i+.5f,1.16f,2.5f,.98f,.08f,14,i%2?zinc:Color{114,122,119,255});
    for(auto b:solids){
        if(b.nearZ<-10) continue;
        box((b.left+b.right)*.5f,(b.top+b.bottom)*.5f,(b.nearZ+b.farZ)*.5f,
            b.right-b.left,b.top-b.bottom,b.farZ-b.nearZ,
            b.top<3.5f?blue:b.bottom>4?blackiron:Color{104,73,58,255});
    }
    for(float sign:{-1.f,1.f}){
        box(1.45f*sign,2.64f,.1f,.14f,2.9f,.52f,paint);
        for(int i=0;i<=9;++i) {
            box(4.86f*sign,3.36f,i,.16f,4.2f,.16f,blackiron);
            if(i%3==0) box(0,5.32f,i,10,.31f,.26f,blackiron);
        }
        for(int i=0;i<3;++i)
            pipe({4.65f*sign,4.12f+.25f*i,0},{4.65f*sign,4.12f+.25f*i,9},
                .098f,i==0?orange:zinc);
        box(3.9f*sign,2.7f,3.5f,1.88f,.14f,3,blackiron);
        box(3.9f*sign,3.4f,3.5f,1.81f,.18f,3,paint);
    }
    for(float x:{-3.3f,0.f,3.3f}) {
        pipe({x,5.3f,4},{x,4.75f,4},.02f,blackiron);
        DrawCylinderEx({x,4.71f,4},{x,4.95f,4},.39f,.12f,16,blackiron);
        pipe({x,4.65f,4},{x,4.71f,4},.33f,bulb);
    }
    box(0,4.16f,.08f,3.2f,.2f,.51f,paint);
    box(0,4.51f,-.13f,2.6f,.12f,.15f,bulb);
    box(0,4.51f,.4f,2.6f,.12f,.15f,bulb);
    box(0,2.28f,6.56f,4.98f,.09f,1.32f,{139,92,56,255});
    box(0,3.32f,9.08f,4.62f,2.37f,.14f,blackiron);
    box(0,3.32f,8.99f,4.47f,2.22f,.05f,blue);
    for(int i=0;i<=8;i++) box(.52f*i-2.08f,3.32f,8.953f,.012f,2.12f,.008f,zinc);
    for(int i=0;i<5;i++) box(0,2.38f+i*.47f,8.953f,4.36f,.012f,.008f,zinc);
    for(int i=0;i<3;i++) {
        pipe({1.45f,3.3f,8.94f},{-.2f-.45f*i,2.64f+i*.65f,8.94f},.018f,paint);
        box(-.2f-.45f*i,2.64f+i*.65f,8.91f,.105f,.105f,.08f,bulb);
    }
    box(-2.91f,2.13f,3.5f,.24f,.71f,1.45f,blackiron);
}
void dock_model(const Voyage& world) {
    const auto& grid=world.grid;
    for(int i=0;i<5;i++)
        box(-2.77f,2.3f,2.99f+i*.25f,.05f,.11f,.19f,
            grid.press>i*Power::pressTime/5.f?bulb:zinc);
    box(-2.72f,2.05f,3.5f,.22f,.15f,.8f,grid.feed==1?bulb:orange);
    for(int i=0;i<3;i++)
        pipe({-3.3f,3.47f,2.45f+i},{-3.3f,3.86f+.28f*sinf(grid.press*6+i),2.45f+i},.132f,zinc);
    for(int i=-2;i<=2;++i) box(i*.48f,1.21f,-3.38f,.28f,.02f,1.92f,paint);
    for(int i=-6;i<=6;++i) {
        if(abs(i)>1) box(i,.83f,-4.53f,.94f,.41f,.1f,(i%2==0)?paint:blackiron);
        if(i%3==0&&i!=0) pipe({float(i),0,-4.45f},{float(i),1.52f,-4.45f},.17f,blackiron);
    }
    box(2.9f,6,-3,5.2f,.32f,.5f,orange);
    pipe({4.28f,4.25f,-3},{1.52f,6,-3},.145f,paint);
    float height=4.f+grid.crane/Power::craneTime;
    for (float x:{1.f,1.2f}) pipe({x,6,-3},{x,height+.19f,-3},.027f,blackiron);
    box(1.1f,height,-3,.46f,.41f,.29f,paint);
    box(3.48f,2.49f,-2.89f,.28f,.59f,.7f,blackiron);
    const bool battery=world.job.battery&&!world.job.ended;
    box(3.32f,2.5f,-2.89f,.08f,.19f,.44f,grid.crane_running(battery)?
        (battery?Color{126,235,255,255}:bulb):orange);
    if(grid.recovered) {
        box(1.1f,3.96f,-3,1.5f,1.4f,1.45f,orange);
        pipe({1.1f,4.5f,-3},{1.1f,height,-3},.04f,blackiron);
    }
    for (float x:{-2.1f,2.1f}) {
        pipe({x,1.2f,-3.67f},{x,2,-3.67f},.064f,blackiron);
        pipe({x,2,-3.67f},{x,2.24f,-3.67f},.11f,bulb);
    }
}

void lift_model(const Lift& l) {
    box(9.7f,l.y-.09f,-3.25f,2.96f,.18f,2.5f,blackiron);
    box(9.7f,l.y+.008f,-2.12f,2.93f,.014f,.2f,paint);
    for(float x:{8.27f,11.13f}) {
        box(x,l.y+1.12f,-3.25f,.07f,.09f,2.26f,paint);
        for(float z:{-4.33f,-2.14f}){
            pipe({x,l.y,z},{x,l.y+1.12f,z},.04f,paint);
            pipe({x,l.y+1.12f,z},{x,13.f,z},.023f,blackiron);
        }
    }
    box(9.7f,l.y+1.12f,-4.33f,2.92f,.1f,.08f,paint);
}

void wreck_model(const Power& grid) {
    box(0,.25f,-44,8,1.84f,10,orange);
    box(0,1.17f,-44,8,.06f,10,zinc);
    for (float x:{-3.88f,3.88f}) {
        for(int i=0;i<7;i++) box(x,1.75f,-40-i*1.4f,.09f,1.2f,.09f,orange);
        box(x,2.3f,-44.1f,.09f,.09f,8.45f,blackiron);
    }
    box(0,2.9f,-47.5f,7.8f,3.4f,3,blue);
    box(0,4.6f,-47.5f,8.1f,.26f,3.2f,blackiron);
    for(int i=-3;i<=3;i++) box(i,3.51f,-45.98f,.8f,.91f,.16f,i==-2?bulb:blackiron);
    pipe({1.6f,1,-45.8f},{1.6f,8.9f,-45.8f},.12f,orange);
    box(1.6f,8.95f,-45.8f,.25f,.44f,.25f,bulb);
    if(grid.recovered) return;
    if(grid.secured) {
        for(float z:{-41.7f,-43.7f}) pipe({-2.9f,3,z},{-2.9f,6,-42.7f},.043f,paint);
    }
    box(-2.9f,2.1f,-42.7f,1.8f,1.8f,2.6f,orange);
    for (int i=0;i<8;i++) box(-2.9f,2.1f,-43.9f+i*.33f,1.85f,1.82f,.088f,blackiron);
}
}
