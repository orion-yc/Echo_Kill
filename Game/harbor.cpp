#include "raylib.h"
#include <cmath>

namespace ek {
void draw_harbor(float t) {
    ClearBackground({68,94,105,255});
    DrawRectangleGradientV(0,0,1280,460,{27,49,65,255},{185,185,156,255});
    Camera3D camera{{8,3.7f,8},{-2,2,0},{0,1,0},45,CAMERA_PERSPECTIVE};
    camera.position.y += .06f*std::sin(t);
    BeginMode3D(camera);
    DrawPlane({0,0,0},{240,240},{32,63,73,255});
    const Color metal{33,47,49,255}, rust{133,58,31,255}, lamp{255,174,63,255};
    for(int i=0; i<45; ++i) {
        float x=float(i*5-135), y=4+6*std::sin(32.f*i);
        DrawCube({x,0,-41},4,10+y,5,{86,108,111,255});
        DrawCube({x,6+y*.5f,-41},.3f,4,.3f,{67,79,83,255});
    }
    DrawCube({0,.25f,-3},11,1,6,metal);
    DrawCube({0,2.4f,-3},9,3.4f,4.5f,rust);
    DrawCube({0,4.2f,-3},10,.32f,5.2f,metal);
    for (float x=-4; x<=4; x+=.5f) {
        DrawCube({x,2.3f,-.7f},.08f,3.2f,.1f,metal);
        DrawCube({x,3,-.62f},.39f,.7f,.12f,lamp);
    }
    EndMode3D();
}
}
