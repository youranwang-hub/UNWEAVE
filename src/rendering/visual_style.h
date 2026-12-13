#pragma once
#include "raylib.h"
#include <array>
namespace unweave::view {
struct VisualStyle {
 static constexpr Color ready{53,151,123,255},cycle{202,101,111,255};
 static constexpr float radius=0.16f,turn=0.28f,outline=0.018f,head_base=0.27f,head_tip=0.025f,head_back=0.12f,head_forward=0.38f,particle_life=0.75f;
 static constexpr int sides=24,corner_steps=12,particle_count=14,particle_limit=160,gap=16,body_size=18,title_size=28;
 static constexpr Vector3 key_light{-0.6f,1.0f,0.8f};static constexpr Vector4 lighting{0.70f,0.22f,0.018f,14};
 // Opaque identity colors shared by the scene and graph (sRGB base colors).
 static constexpr std::array<Color,8> palette{{{155,175,227,255},{143,205,187,255},{233,179,148,255},{183,165,216,255},{221,166,181,255},{229,211,155,255},{146,197,209,255},{232,166,156,255}}};
 static constexpr float fill_light=0.08f,wrapped_diffuse=0.25f,boundary_light=0.84f,boundary_dark=1.0f;
 static constexpr Color boundary_day{158,170,194,255},boundary_night{99,117,146,255};
 static constexpr Color identity(int id){return palette[static_cast<std::size_t>(id>0?id-1:0)%palette.size()];}
};
}
