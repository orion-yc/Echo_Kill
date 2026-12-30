#include "render.hpp"

namespace ek {
static const char *world_vs=R"glsl(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 pos;
out vec3 norm;
out vec4 tint;
void main(){
    gl_Position=mvp*vec4(vertexPosition,1.);
    pos=vertexPosition;
    norm=vertexNormal;
    tint=vertexColor;
}
)glsl";

static const char *steel_fs=R"glsl(#version 330
in vec3 pos;
in vec3 norm;
in vec4 tint;
uniform vec3 eye;
out vec4 frag;
float hash(vec2 q){
    vec3 p=fract(q.xyx*vec3(.1031,.1030,.0973));
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float noise(vec2 p){
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
        mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
vec3 tasklight(vec3 n,vec3 light){
    vec3 d=light-pos;
    return (max(dot(n,normalize(d)),0.)+.17)*vec3(3.3,1.55,.54)/(1.+.48*dot(d,d));
}
void main(){
    vec3 n=length(norm)>.01?normalize(norm):vec3(0,1,0);
    vec3 v=normalize(eye-pos);
    vec3 s=normalize(vec3(-.57,.72,-.43));
    vec2 uv=abs(n.y)>.65?pos.xz:vec2(pos.x+pos.z,pos.y);
    float fine=noise(uv*69.);
    float patches=.48*noise(uv*2.)+.24*noise(uv*8.)+.15*noise(uv*24.)+.13*fine;
    float rust=smoothstep(.54,.8,patches*.83+.17*noise(uv*vec2(17.,1.4)));
    vec3 albedo=mix(tint.rgb,vec3(.43,.2,.09),rust*.48)*(.81+.104*fine+.17*patches);
    float outdoor=smoothstep(-1.,1.,max(max(abs(pos.x)-4.7,-pos.z),pos.y-5.25));
    vec3 diffuse=mix(vec3(.29,.34,.39),vec3(.54,.67,.75),outdoor);
    diffuse+=outdoor*max(dot(n,s),0.)*vec3(.99,.91,.72);
    diffuse+=tasklight(n,vec3(0,4.5,4.2))+tasklight(n,vec3(-2.7,3.5,-1.2));
    diffuse+=tasklight(n,vec3(1.6,3.1,-43));
    float metal=smoothstep(.28,.75,patches);
    vec3 shine=vec3(.93,.92,.8)*pow(max(dot(normalize(s+v),n),0.),42.)*outdoor*(1.-rust);
    shine+=vec3(.24,.38,.43)*pow(1.-abs(dot(v,n)),4.)*metal;
    vec3 color=albedo*diffuse+shine;
    if((tint.r>.98 && tint.g>.62)||(tint.b>.98 && tint.g>.83)) color=tint.rgb*1.28;
    float fog=1.-exp(-.017*max(0.,distance(eye,pos)-5.));
    frag=vec4(mix(color,vec3(.56,.65,.68),fog),1.);
}
)glsl";
static const char *water_fs=R"glsl(#version 330
in vec3 pos;
uniform float t;
uniform vec3 eye;
out vec4 frag;
vec2 grad(vec2 p,vec2 d,float f,float speed){
    return d*cos(dot(p,d)*f+t*speed);
}
void main(){
    vec2 p=pos.xz;
    vec2 r=grad(p,vec2(.7,.4),2.,1.5)+grad(p,vec2(-.23,1),3.,1.);
    r+=.67*grad(p,vec2(.21,1),8.,-2.3)+.31*grad(p,vec2(.52,.3),35.,4.);
    r+=.19*grad(p+sin(p.yx),vec2(.98,-.84),19.,-4.);
    vec3 n=normalize(vec3(.155*r.x,1.,.155*r.y));
    vec3 v=normalize(eye-pos);
    float f=pow(1.-max(dot(v,n),0.),3.);
    float sp=pow(max(dot(reflect(-v,n),normalize(vec3(-.56,.58,-.51))),0.),100.);
    vec3 color=mix(vec3(.023,.127,.16),vec3(.51,.67,.72),.12+f*.86)+sp*vec3(1,.82,.61);
    frag=vec4(mix(color,vec3(.58,.69,.72),smoothstep(7.,130.,distance(pos,eye))),1.);
}
)glsl";

void Painter::init(){
    surfaces=LoadShaderFromMemory(world_vs,steel_fs);
    sea=LoadShaderFromMemory(world_vs,water_fs);
}
void Painter::release(){
    UnloadShader(surfaces); UnloadShader(sea);
}
}
