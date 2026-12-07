#pragma once
#include "raylib.h"
#include <array>
namespace unweave::view {
struct VisualStyle {
 static constexpr float radius=0.16f,turn=0.28f,outline=0.022f,head_base=0.27f,head_tip=0.025f,head_back=0.12f,head_forward=0.38f,particle_life=0.75f;
 static constexpr int sides=24,corner_steps=8,particle_count=14,particle_limit=160,gap=16,body_size=18,title_size=28;
 static constexpr Vector3 key_light{-0.6f,1.0f,0.8f};static constexpr Vector4 lighting{0.46f,0.46f,0.12f,28};
 static constexpr std::array<Color,4> palette{{{113,172,164,255},{219,151,117,255},{142,151,200,255},{200,158,182,255}}};
};
}
