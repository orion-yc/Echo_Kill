#include "render.hpp"
#include <stdexcept>

namespace ek {
static const char *world_vs=R"glsl(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 pos;
out vec3 norm;
out vec4 tint;
out vec2 localUV;
void main(){
    gl_Position=mvp*vec4(vertexPosition,1.);
    pos=vertexPosition;
    norm=vertexNormal;
    tint=vertexColor;
    localUV=vertexTexCoord;
}
)glsl";

static const char *steel_fs=R"glsl(#version 330
in vec3 pos;
in vec3 norm;
in vec4 tint;
in vec2 localUV;
uniform vec3 eye;
uniform sampler2D depthField;
uniform sampler2D coatMap;
uniform sampler2D normalMap;
uniform sampler2D roughMap;
uniform mat4 sunSpace;
uniform vec4 weather;
uniform vec2 story;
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
    bool cloth=abs(tint.a*255.-242.)<.6;
    bool glass=abs(tint.a*255.-228.)<.6;
    if(cloth) uv=localUV;
    float fine=noise(uv*69.);
    float visible=lightVisibility(n);
    float patches=.48*noise(uv*2.)+.24*noise(uv*8.)+.15*noise(uv*24.)+.13*fine;
    float rust=smoothstep(.54,.8,patches*.83+.17*noise(uv*vec2(17.,1.4)));
    vec3 albedo=mix(tint.rgb,vec3(.43,.2,.09),rust*.48)*(.81+.104*fine+.17*patches);
    bool fabric=tint.a<.995;
    bool plate=!fabric&&max(abs(n.x),max(abs(n.y),abs(n.z)))>.998 && tint.r<.97 && tint.b<.83;
    if(fabric) albedo=tint.rgb*(.91+.09*fine);
    if(cloth){
        float aa=max(fwidth(uv.x),fwidth(uv.y));
        float stitch=1.-smoothstep(.002,.006+aa,abs(fract(uv.x*2.+.5)-.5)*.5);
        float thread=sin(uv.x*758.)*cos(uv.y*863.)*(1.-smoothstep(.002,.009,aa));
        float grime=smoothstep(.52,.76,patches+.07*fine);
        albedo=tint.rgb*(.92+.12*fine+.06*thread-.12*stitch);
        albedo=mix(albedo,vec3(.146,.119,.085),.41*grime);
        albedo+=.068*stitch*step(.48,fract(uv.y*61.))*(1.-smoothstep(.006,.017,aa));
    }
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
    float dusk=weather.x, rain=weather.y, blackout=weather.z;
    diffuse*=mix(vec3(1.-.24*rain),vec3(.225,.31,.42),dusk);
    diffuse+=tasklight(n,vec3(0,4.5,4.2))*(1.-.83*blackout)+tasklight(n,vec3(-2.7,3.5,-1.2));
    diffuse+=tasklight(n,vec3(1.6,3.1,-43));
    diffuse+=tasklight(n,vec3(12,7.91,2.9))*(1.-.88*blackout);
    diffuse+=tasklight(n,vec3(13,11.93,5.31))*.86;
    diffuse+=tasklight(n,vec3(19,4.,-33.))*.9;
    diffuse+=tasklight(n,vec3(1.5,2.2,-3.6))*.7;
    if(story.x==1.){
        float localX=mod(pos.x+34.725,7.45)-3.725;
        float group=round((pos.x+31.)/7.45);
        if(group>=0.&&group<5.&&pos.z < -54.&&pos.z > -66.&&story.y>.38+group*.79)
            diffuse+=.82*tasklight(n,vec3(pos.x-localX,4.7,-57.7-1.3*sin(group*1.75)));
    }else if(story.x==2.){
        diffuse+=tasklight(n,vec3(4,3,-12.5))+tasklight(n,vec3(10,3,-12.5));
    }else if(story.x==3.){
        float bow=-8.25-13.*(1.-exp(-story.y*.1));
        diffuse+=.85*tasklight(n,vec3(-4.9,2.4,bow-1.1))+1.32*tasklight(n,vec3(-5.4,3.1,-4.9));
    }
    if(blackout>.01) {
        vec3 red=vec3(1.8,.075,.012)*blackout;
        diffuse+=red*(tasklight(n,vec3(-2.67,3.71,3.55))+tasklight(n,vec3(13.5,7.6,3.9)));
    }
    diffuse+=vec3(.3,.37,.48)*dusk/(.36+.08*dot(eye-pos,eye-pos));
    float metal=smoothstep(.28,.75,patches);
    vec3 shine=vec3(.93,.92,.8)*pow(max(dot(normalize(s+v),n),0.),
        mix(89.,24.,roughness))*outdoor*(1.-rust)*(.19+.67*(1.-roughness)+wet*.22);
    shine+=vec3(.24,.38,.43)*pow(1.-abs(dot(v,n)),4.)*metal;
    if(cloth){
        shine*=.09;
        shine+=vec3(.056,.063,.071)*pow(1.-clamp(dot(v,n),0.,1.),3.);
        albedo*=1.-.12*rain*outdoor;
    }
    vec3 color=albedo*diffuse+shine*(.27+.73*visible)*(1.-.53*dusk);
    if(glass){
        vec3 refl=reflect(-v,n);
        float skyGlow=smoothstep(-.15,.12,refl.y);
        float strip=exp(-abs(refl.y-.23*refl.x-.12)*31.);
        float fresnel=pow(1.-clamp(dot(v,n),0.,1.),3.);
        vec3 skyColor=mix(vec3(.065,.11,.14),vec3(.39,.6,.67),skyGlow);
        color=tint.rgb*.24+skyColor*(.54+.44*fresnel)*(1.-.61*dusk)
              +vec3(.8,.86,.87)*strip*.42+shine*.42;
    }
    color+=wet*vec3(.17,.27,.31)*(.16+.75*pow(1.-max(0.,dot(n,v)),1.8));
    if(n.y>.95 && abs(pos.y-1.2)<.048){
        float contact=exp(-abs(3.-abs(pos.x))*6.)*smoothstep(1.1,2.5,pos.z)*smoothstep(-5.8,-4.9,-pos.z);
        contact+=exp(-abs(6.-pos.z)*8.)*(1.-smoothstep(2.,2.7,abs(pos.x)));
        color*=1.-.46*min(contact,1.);
    }
    if((tint.r>.98 && tint.g>.62)||(tint.b>.98 && tint.g>.83)) color=tint.rgb*1.28;
    if(tint.r>.98&&tint.g<.15) color=vec3(1.,.085,.025);
    float fog=1.-exp(-(.014+.021*rain)*max(0.,distance(eye,pos)-7.));
    if(story.x>0.)fog*=.56;
    if(tint.r>.98) fog*=.51;
    frag=vec4(mix(color,mix(vec3(.56,.65,.68),vec3(.064,.12,.17),dusk),fog),1.);
}
)glsl";
static const char *cloud_fs=R"glsl(#version 330
uniform vec4 weather;
uniform vec2 canvas;
out vec4 frag;
float hash(vec2 p) {
    vec3 q=fract(vec3(p.xyx)*.1031);
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 pos){
    vec2 p=floor(pos), f=fract(pos);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(p),hash(p+vec2(1,0)),f.x),
        mix(hash(p+vec2(0,1)),hash(p+1.),f.x),f.y);
}
void main(){
    vec2 uv=gl_FragCoord.xy/canvas;
    vec2 p=vec2(uv.x*5.+weather.w*.022,uv.y*9.);
    float f=.5*noise(p)+.3*noise(p*2.4)+.14*noise(p*5.)+.06*noise(p*11.);
    float light=clamp(uv.y*.95+.42*f-.41,0.,1.);
    vec3 sky=mix(vec3(.65,.70,.71),vec3(.13,.25,.34),light);
    sky=mix(sky,vec3(.19,.25,.29),weather.y*.48);
    sky+=vec3(.12,.08,.065)*(f-.47);
    sky*=mix(vec3(1.),vec3(.085,.162,.265),weather.x);
    sky+=vec3(.38,.13,.05)*sin(weather.x*3.14159)*pow(1.-uv.y,2.);
    frag=vec4(sky,1.);
}
)glsl";
static const char *wave_vs=R"glsl(#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
uniform vec4 weather;
out vec3 pos;
void main(){
    pos=vertexPosition;
    float a=.06+.19*weather.y;
    pos.y+=a*(sin(pos.x*.63+pos.z*.49+weather.w*1.8)
               +.58*sin(pos.z*1.3+pos.x*.13-weather.w*2.3));
    gl_Position=mvp*vec4(pos,1.);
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
uniform vec4 weather;
uniform vec2 story;
uniform vec4 wake;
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
    color=mix(color,vec3(.58,.69,.72),smoothstep(9.,118.-weather.y*35.,distance(pos,eye)));
    color*=mix(vec3(1.),vec3(.15,.27,.37),weather.x);
    color+=vec3(.49,.55,.56)*smoothstep(.24,.41,pos.y)*(.38+.62*f);
    float reflection=exp(-abs(pos.x+sin(5.*pos.z)*.26)*.93)*exp(-.115*abs(pos.z+4.5));
    color+=reflection*vec3(.92,.45,.13)*(.26+f);
    if(story.x==1.){
        float group=round((p.x+31.)/7.45);
        float distanceZ=p.y+57.+1.3*sin(group*1.75);
        if(group>=0.&&group<5.&&story.y>.38+group*.79&&distanceZ>0.){
            float band=abs(p.x+31.-group*7.45+.58*r.x+.11*r.y);
            float lights=exp(-.27*band*band-.18*distanceZ);
            color+=vec3(1.,.52,.19)*lights*(.38+.36*sin(r.y*7.+p.y));
        }
    }
    if(story.x==2.){
        float side=abs(p.x-7.);
        float along=p.y+13.1;
        float chine=3.75+10.97*(1.-exp(-max(0.,along)*.36));
        float curl=abs(side-chine-.15*sin(3.*along-7.*t)-.23*r.x);
        float bowWave=(1.-smoothstep(.04,1.5,curl))*smoothstep(-.4,.7,along);
        float stern=smoothstep(9.2,11.,p.y)*(1.-smoothstep(19.,39.,p.y))*
                    (1.-smoothstep(9.,15.,side));
        float swell=.56+.21*sin(p.y*6.-t*12.+r.x*3.)+.19*sin(21.*p.x+r.y*5.);
        color=mix(color,vec3(.78,.87,.84),clamp((bowWave+stern)*swell,0.,.9));
    }
    vec2 local=pos.xz-wake.xy;
    vec2 rear=vec2(-sin(wake.z),cos(wake.z))*sign(wake.w);
    float back=dot(local,rear),across=abs(dot(local,vec2(rear.y,-rear.x)));
    float strength=smoothstep(.04,7.5,abs(wake.w));
    float spray=sin(14.*back-11.*t+4.*sin(9.*across+back))+sin(38.*across-15.*t+sin(9.*back));
    float front=abs(across-.88-.32*back+.09*spray);
    float bow=1.-smoothstep(.024,.25+.04*max(back,0.),front);
    float churn=(1.-smoothstep(0.,.58+.15*max(0.,back),across))*smoothstep(1.65,2.2,back);
    float foam=strength*(bow+churn)*smoothstep(-1.7,-.65,back)*(1.-smoothstep(1.9,10.,back));
    color=mix(color,vec3(.65,.78,.79)*(1.-weather.x*.38),clamp(foam*(.62+.23*spray),0.,.95));
    frag=vec4(color,1.);
}
)glsl";

void Painter::init(Font font,int quality){
    signFont=font;
    const char* files[]={"Content/Steel/Diffuse.jpg","Content/Steel/nor_gl.jpg","Content/Steel/Rough.jpg"};
    for(int i=0;i<3;++i){
        steel[i]=LoadTexture(files[i]);
        if(!IsTextureValid(steel[i]))throw std::runtime_error("Missing steel material");
        GenTextureMipmaps(&steel[i]);
        SetTextureFilter(steel[i],TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(steel[i],TEXTURE_WRAP_REPEAT);
    }
    depth=LoadShaderFromMemory(world_vs,depth_fs);
    surfaces=LoadShaderFromMemory(world_vs,steel_fs);
    sky=LoadShaderFromMemory(world_vs,cloud_fs);
    sea=LoadShaderFromMemory(wave_vs,water_fs);
    if(surfaces.id==rlGetShaderIdDefault()||surfaces.locs[SHADER_LOC_VERTEX_TEXCOORD01]<0)
        throw std::runtime_error("Clothing shader or garment UVs unavailable");
    detail(quality);
}
void Painter::detail(int quality) {
    if(shadow.id) UnloadRenderTexture(shadow);
    if(ocean.meshCount) UnloadModel(ocean);
    int resolution=quality==0?1024:quality==1?2048:3072;
    int segments=quality==0?125:quality==1?226:252;
    shadow=LoadRenderTexture(resolution,resolution);
    ocean=LoadModelFromMesh(GenMeshPlane(316,316,segments,segments));
    ocean.materials[0].shader=sea;
}
void Painter::release(){
    structure.release();district.release();actors.release();
    if(dispatch.id)UnloadRenderTexture(dispatch);
    for(auto texture:steel) UnloadTexture(texture);
    UnloadShader(depth); UnloadRenderTexture(shadow);
    UnloadModel(ocean); UnloadShader(sky);
    UnloadShader(surfaces); UnloadShader(sea);
}
}
