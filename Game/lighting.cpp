#include "render.hpp"
#include <stdexcept>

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
uniform sampler2D depthField;
uniform sampler2D coatMap;
uniform sampler2D normalMap;
uniform sampler2D roughMap;
uniform mat4 sunSpace;
out vec4 frag;
float lightVisibility(vec3 n){
    vec4 projected=sunSpace*vec4(pos+n*.024,1.);
    vec3 c=projected.xyz/projected.w*.5+.5;
    if(any(lessThan(c.xy,vec2(.004)))||any(greaterThan(c.xy,vec2(.996)))) return 1.;
    vec2 texel=1./vec2(textureSize(depthField,0));
    float visible=0.;
    for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y){
        vec3 packedDepth=texture(depthField,c.xy+vec2(x,y)*texel).rgb;
        visible+=step(c.z-.000051,dot(packedDepth,vec3(1.,1./255.,1./65025.)));
    }
    return visible/9.;
}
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
    float visible=lightVisibility(n);
    float patches=.48*noise(uv*2.)+.24*noise(uv*8.)+.15*noise(uv*24.)+.13*fine;
    float rust=smoothstep(.54,.8,patches*.83+.17*noise(uv*vec2(17.,1.4)));
    vec3 albedo=mix(tint.rgb,vec3(.43,.2,.09),rust*.48)*(.81+.104*fine+.17*patches);
    bool fabric=tint.a<.995;
    bool plate=!fabric&&max(abs(n.x),max(abs(n.y),abs(n.z)))>.998 && tint.r<.97 && tint.b<.83;
    if(fabric) albedo=tint.rgb*(.8+.22*fine+.1*noise(uv*5.));
    float wet=0., roughness=.77;
    if(plate) {
        vec2 mapped=uv*.33;
        vec3 worn=texture(coatMap,mapped).rgb;
        vec3 normalDetail=texture(normalMap,mapped).xyz*2.-1.;
        roughness=texture(roughMap,mapped).r;
        vec3 tangent=abs(n.x)>.65?vec3(0,0,1):vec3(1,0,0);
        vec3 bitangent=abs(n.y)>.65?vec3(0,0,1):vec3(0,1,0);
        n=normalize(n+.67*(normalDetail.x*tangent+normalDetail.y*bitangent));
        float value=dot(worn,vec3(.3,.55,.15));
        albedo=mix(albedo*(.48+value*1.17),worn,.19+rust*.31);
        vec2 panel=abs(n.y)>.8?vec2(1.0,2.4):vec2(2.79,1.91);
        vec2 cell=mod(uv+vec2(.023,.07),panel);
        vec2 edge=min(cell,panel-cell);
        float mm=clamp(fwidth(uv.x)+fwidth(uv.y),.001,.065);
        float d=min(edge.x,edge.y);
        float seam=.66*(1.-smoothstep(.003,.007+mm,d+.003*fine));
        float bead=1.-smoothstep(.001,.006+mm,abs(d-.012+.002*sin(uv.x*289.+uv.y*308.)));
        float plateTone=hash(floor((uv+vec2(.023,.07))/panel));
        float bolt=length(edge-.052);
        float rivet=1.-smoothstep(.014,.022+mm,bolt);
        float deposit=noise(uv*vec2(17.,.56))*.52+noise(uv*vec2(57.,2.7))*.25+patches*.23;
        float runoff=smoothstep(.64,.83,deposit)*(.28+.72*exp(-d*6.));
        albedo*=.88+plateTone*.2;
        albedo=mix(albedo,vec3(.32,.119,.035),clamp(runoff+.38*exp(-d*23.)*rust,0.,.84));
        albedo*=1.-seam*.8;
        albedo+=vec3(.082)*bead*(.6+fine);
        albedo=mix(albedo,vec3(.14+.14*step(.052,edge.x)),rivet);
        if(n.y>.93) {
            wet=smoothstep(.57,.63,noise(uv*.93)*.62+patches*.38);
            float oil=smoothstep(.63,.74,noise(uv*1.55)*.64+patches*.36);
            albedo*=1.-.42*wet-.22*oil;
            albedo+=oil*.032*cos(vec3(0.,2.,4.)+patches*34.);
        }
        n=normalize(n+vec3(.017,-.007,.02)*(fine-.5));
    }
    float outdoor=smoothstep(-1.,1.,max(max(abs(pos.x)-4.7,-pos.z),pos.y-5.25));
    vec3 diffuse=mix(vec3(.29,.34,.39),vec3(.54,.67,.75),outdoor);
    diffuse*=.84+.16*visible;
    diffuse+=visible*outdoor*max(dot(n,s),0.)*vec3(.91,.84,.68);
    diffuse+=tasklight(n,vec3(0,4.5,4.2))+tasklight(n,vec3(-2.7,3.5,-1.2));
    diffuse+=tasklight(n,vec3(1.6,3.1,-43));
    float metal=smoothstep(.28,.75,patches);
    vec3 shine=vec3(.93,.92,.8)*pow(max(dot(normalize(s+v),n),0.),
        mix(89.,24.,roughness))*outdoor*(1.-rust)*(.19+.67*(1.-roughness)+wet*.22);
    shine+=vec3(.24,.38,.43)*pow(1.-abs(dot(v,n)),4.)*metal;
    vec3 color=albedo*diffuse+shine*(.27+.73*visible);
    color+=wet*vec3(.17,.27,.31)*(.16+.75*pow(1.-max(0.,dot(n,v)),1.8));
    if(n.y>.95 && abs(pos.y-1.2)<.048){
        float contact=exp(-abs(3.-abs(pos.x))*6.)*smoothstep(1.1,2.5,pos.z)*smoothstep(-5.8,-4.9,-pos.z);
        contact+=exp(-abs(6.-pos.z)*8.)*(1.-smoothstep(2.,2.7,abs(pos.x)));
        color*=1.-.46*min(contact,1.);
    }
    if((tint.r>.98 && tint.g>.62)||(tint.b>.98 && tint.g>.83)) color=tint.rgb*1.28;
    float fog=1.-exp(-.020*max(0.,distance(eye,pos)-7.));
    frag=vec4(mix(color,vec3(.56,.65,.68),fog),1.);
}
)glsl";
static const char* depth_fs=R"glsl(#version 330
out vec4 frag;
void main(){
    vec3 d=fract(gl_FragCoord.z*vec3(1.,255.,65025.));
    frag=vec4(d-d.yzz*vec3(1./255.,1./255.,0.),1.);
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
    const char* files[]={"Content/Steel/Diffuse.jpg","Content/Steel/nor_gl.jpg","Content/Steel/Rough.jpg"};
    for(int i=0;i<3;++i){
        steel[i]=LoadTexture(files[i]);
        if(!IsTextureValid(steel[i]))throw std::runtime_error("Missing steel material");
        GenTextureMipmaps(&steel[i]);
        SetTextureFilter(steel[i],TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(steel[i],TEXTURE_WRAP_REPEAT);
    }
    shadow=LoadRenderTexture(2048,2048);
    depth=LoadShaderFromMemory(world_vs,depth_fs);
    surfaces=LoadShaderFromMemory(world_vs,steel_fs);
    sea=LoadShaderFromMemory(world_vs,water_fs);
}
void Painter::release(){
    for(auto texture:steel) UnloadTexture(texture);
    UnloadShader(depth); UnloadRenderTexture(shadow);
    UnloadShader(surfaces); UnloadShader(sea);
}
}
