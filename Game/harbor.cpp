#include "render.hpp"
#include "raymath.h"
#include "rlgl.h"
#include "trace.hpp"
#include <cmath>
#include <stdexcept>

namespace ek {
// The first pass both renders and uploads a single triangle batch. Subsequent
// passes reuse its vertex array with the new camera and material uniforms.
void GeometryCache::begin() {
    rlSetRenderBatchActive(&batch);
}
void GeometryCache::end(int key) {
    count=batch.draws[0].vertexCount;
    bool valid=batch.drawCounter==1&&batch.draws[0].mode==RL_TRIANGLES&&
        count>0&&count%3==0&&count<batch.vertexBuffer->elementCount*4;
    rlSetRenderBatchActive(nullptr);
    if(!valid) throw std::runtime_error("unexpected mesh layout");
    variant=key;
}
void GeometryCache::draw(Shader program) const {
    rlDrawRenderBatchActive();
    rlEnableShader(program.id);
    rlSetUniformMatrix(program.locs[SHADER_LOC_MATRIX_MVP],
        MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection()));
    if(!rlEnableVertexArray(batch.vertexBuffer->vaoId)) throw std::runtime_error("vertex array");
    rlDrawVertexArray(0,count);
    rlDisableVertexArray();
    rlDisableShader();
}
void GeometryCache::release(){
    if(batch.vertexBuffer) rlUnloadRenderBatch(batch);
    *this={};
}
static void geometry(const Voyage& g,Camera3D cam,float t,int mask) {
    indicators(g,t);
    buoys(t);
    instruments(g,t);
    const int ending=g.book.stage==3?g.book.route:0;
    if(ending==2) {
        DrawCube({5,-.28f,2},34,1.3f,14,{40,54,61,255});
        for(float x:{-6.f,4.f,14.f}) {
            DrawCylinderEx({x,.05f,9.4f},{x,.05f,12.55f},.64f,.86f,16,{44,58,60,255});
            for(int i=0;i<12;i++) {
                float z=fmodf(t*6.f+i*1.3f,16.f);
                DrawSphereEx({x+sinf(i*3.f),.03f,12.f+z},.14f+z*.037f,5,8,{154,194,204,255});
            }
        }
    }
    dock_model(g.grid);
    if(g.book.sign){
        const Color styles[]={{197,142,69,255},{84,203,169,255},{228,138,63,255},{123,111,191,255}};
        DrawCube({0,5,-.07f},3.3f,.62f,.18f,styles[g.book.sign]);
        for(int i=0;i<g.book.sign;++i) DrawCube({-.45f+i*.45f,5,-.185f},.18f,.36f,.08f,WHITE);
    }
    lift_model(g.lift);
    shop_model(g,t);
    if(g.book.route==3 && ((g.book.stage==1)||(g.book.stage>=2&&!g.book.witness)))
        worker({2.7f,1.2f,5.3f},PI,0,3,false);
    market_model(g.book);
    wreck_model(g.grid);
    if(g.online!=1&&!g.book.rescued&&!g.book.worked)
        worker({2.75f,1.2f,-45.25f},PI,0,3,false);
    if (ending==3) {
        boat_model({-5,.62f,-12},0,t);
        worker({-5,.62f,-12},0,0,0,false);
        if(g.book.witness) worker({-5,.62f,-10.94f},0,0,3,false);
    } else boat_model(g.boat,g.course,t);
    if(g.tow) {
        auto wake=Vector3Add(g.boat,{-3.85f*sinf(g.course),-.18f,3.85f*cosf(g.course)});
        DrawCylinderEx(g.boat,wake,.048f,.048f,8,{155,129,71,255});
        DrawCube(wake,1.62f,.6f,1.44f,{43,55,66,255});
        DrawCube(Vector3Add(wake,{0,.64f,0}),1.27f,.69f,1.26f,{181,72,34,255});
    }
    if(g.owner==-1) cargo({g.parcel.x,g.parcel.y+.3f,g.parcel.z});
    if(g.delivered) cargo({-.6f,2.64f,6.5f});
    for(int i=0;i<4;++i) if(mask&(1<<i)){
        if(ending==3 && (i==0||i==3)) continue;
        const auto& p=g.crew[i];
        float phase=Clamp(p.actionTime/.64f,0,1);
        Vector3 foot=p.pos;
        auto event=Act(p.gesture);
        if(event==Act::Land||event==Act::Board||event==Act::Dock||event==Act::Market||event==Act::OldPier) {
            foot=Vector3Lerp(foot,p.lastStep,phase*phase*(3-2*phase));
            foot.y+=sinf(PI*phase)*.52f;
        }
        if(p.driving) foot.y+=.05f+.045f*sinf(t*2.7f);
        if(Vector3Distance(cam.position,Vector3Add(foot,{0,1.48f,0}))>.6f) {
            float speed=p.carrying?2.6f:p.running?5.4f:3.8f;
            if(!(g.online&(1<<i)))speed*=.74f;
            float cycle=t*(speed>4?2.35f:speed>3?2.05f:1.67f)+i*.23f;
            worker(foot,p.heading,p.walking?speed:0,i,p.carrying,p.gesture,phase,p.driving,cycle);
        }
    }
}
void Painter::draw(const Voyage& g,Camera3D cam,float t,int mask) const {
    // rlLoadRenderBatch binds the current shader's attribute indices. The depth
    // shader only consumes position; create all arrays under the full layout.
    if(!structure.batch.vertexBuffer){
        BeginShaderMode(surfaces);
        structure.batch=rlLoadRenderBatch(1,196608);
        actors.batch=rlLoadRenderBatch(1,98304);
        district.batch=rlLoadRenderBatch(1,131072);
        EndShaderMode();
    }
    Camera3D sun{{-40,59,-50},{5,2,-16},{0,1,0},76,CAMERA_ORTHOGRAPHIC};
    BeginTextureMode(shadow);
    ClearBackground(WHITE);
    BeginMode3D(sun);
    Matrix vp=MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
    BeginShaderMode(depth);
    int key=g.book.warehouse*4+g.book.bench.symbol;
    if(structure.variant!=key){
        structure.begin();
        dock_base();
        fittings(g);
        industry(g);
        structure.end(key);
    } else structure.draw(depth);
    actors.begin();
    geometry(g,cam,t,mask);
    actors.end(0);
    EndShaderMode();
    EndMode3D();
    EndTextureMode();
    Vector4 weather{g.darkness(),g.rainfall(),g.outage()?(.78f+.22f*sinf(t*5)):0.f,t};
    Vector2 pixels{float(GetRenderWidth()),float(GetRenderHeight())};
    for(auto program:{surfaces,sky,sea})
        SetShaderValue(program,GetShaderLocation(program,"weather"),&weather,SHADER_UNIFORM_VEC4);
    SetShaderValue(sky,GetShaderLocation(sky,"canvas"),&pixels,SHADER_UNIFORM_VEC2);
    ClearBackground({21,32,43,255});
    BeginShaderMode(sky);
    DrawRectangle(0,0,int(pixels.x),int(pixels.y),WHITE);
    EndShaderMode();
    for(auto shader:{surfaces,sea})
        SetShaderValue(shader,GetShaderLocation(shader,"eye"),&cam.position,SHADER_UNIFORM_VEC3);
    SetShaderValue(sea,GetShaderLocation(sea,"t"),&t,SHADER_UNIFORM_FLOAT);
    Vector4 wake{g.boat.x,g.boat.z,g.course,g.speed};
    SetShaderValue(sea,GetShaderLocation(sea,"wake"),&wake,SHADER_UNIFORM_VEC4);
    SetShaderValueMatrix(surfaces,GetShaderLocation(surfaces,"sunSpace"),vp);
    const char* maps[]={"coatMap","normalMap","roughMap"};
    for(int i=0;i<3;i++){
        int unit=4+i;
        rlActiveTextureSlot(unit);rlEnableTexture(steel[i].id);
        SetShaderValue(surfaces,GetShaderLocation(surfaces,maps[i]),&unit,SHADER_UNIFORM_INT);
    }
    int slot=7;
    rlActiveTextureSlot(slot);rlEnableTexture(shadow.texture.id);rlActiveTextureSlot(0);
    SetShaderValue(surfaces,GetShaderLocation(surfaces,"depthField"),&slot,SHADER_UNIFORM_INT);
    BeginMode3D(cam);
    DrawModel(ocean,{0,0,0},1.f,WHITE);
    BeginShaderMode(surfaces);
    structure.draw(surfaces);
    actors.draw(surfaces);
    const int lit=g.book.route==1&&g.book.stage==3;
    if(district.variant!=lit) {
        district.begin();
        skyline(t,lit,false);
        district.end(lit);
    } else district.draw(surfaces);
    skyline(t,lit,true);
    EndShaderMode();
    EndMode3D();
    for(int i=4;i<=7;i++) {rlActiveTextureSlot(i);rlDisableTexture();}
    rlActiveTextureSlot(0);
    weather_fx(g,cam,t);
    if(g.online!=1&&!g.book.rescued&&!g.book.worked&&!g.job.ended&&cam.position.z<-29.f){
        const Vector3 signal{2.75f,3.38f,-45.25f};
        const auto front=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
        if(Vector3DotProduct(Vector3Subtract(signal,cam.position),front)>.1f) {
            auto point=GetWorldToScreen(signal,cam);
            DrawCircleV(point,14,{12,37,42,243});
            DrawRing(point,15,16+1.5f*sinf(t*4.f),0,360,32,{104,229,184,255});
            DrawRectangle(int(point.x)-2,int(point.y)-8,4,16,RAYWHITE);
            DrawRectangle(int(point.x)-8,int(point.y)-2,16,4,RAYWHITE);
        }
    }
    int last=returned_on(g.book,g.book.day);
    if(!last) last=next_record(g.book,0,-1);
    if(last && cam.position.z>0 && cam.position.z<6.48f &&
       cam.target.z>cam.position.z && fabsf(cam.position.x)<3.5f) {
        auto shown=trace(g.book,last);
        Vector2 marker=GetWorldToScreen({-.2f-.45f*shown.buyer,2.64f+shown.buyer*.65f,8.91f},cam);
        DrawRing(marker,11,14,0,360,28,ORANGE);
        auto tag=GetWorldToScreen({-1.1f,2.48f,5.92f},cam);
        DrawRectangle(int(tag.x)-67,int(tag.y)-17,134,34,{230,212,172,255});
        DrawText(TextFormat("M   # %05d",shown.code),int(tag.x)-55,int(tag.y)-10,20,{37,37,31,255});
    }
    for(int i=0;i<4;++i) if(mask&(1<<i)) {
        const auto& p=g.crew[i];
        if (p.markTime<=0) continue;
        const auto to=Vector3Subtract(p.mark,cam.position);
        const auto front=Vector3Normalize(Vector3Subtract(cam.target,cam.position));
        auto pt=GetWorldToScreen(p.mark,cam);
        if(Vector3DotProduct(to,front)<=.08f)
            pt={Vector3DotProduct(to,Vector3CrossProduct(front,{0,1,0}))>0 ? pixels.x-32:32.f,pixels.y*.42f+58*i};
        pt.x=Clamp(pt.x,32,pixels.x-32); pt.y=Clamp(pt.y,100,pixels.y-105);
        DrawRing(pt,10,14,0,360,24,{255,175,62,255});
        DrawCircleV(pt,4,RAYWHITE);
        DrawText(TextFormat("P%d",i+1),int(pt.x)-9,int(pt.y)-32,18,RAYWHITE);
    }
}
}
