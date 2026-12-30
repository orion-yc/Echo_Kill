#pragma once
#include "voyage.hpp"

namespace ek {
struct Painter {
    Shader surfaces{}, sea{};
    void init();
    void release();
    void draw(const Voyage& g, Camera3D camera, float t, int count) const;
};
void worker(Vector3 pos,float yaw,float walk,int seat,bool carrying);
void boat_model(Vector3 pos,float heading,float time);
void cargo(Vector3 center);
void dock_model();
void wreck_model();
}
