#pragma once
#include "raylib.h"
#include <cmath>

namespace unweave::view::ui {
enum class Icon { Camera, Xray, Copy, Fit, ZoomIn, ZoomOut, Fullscreen, Play, Pause, Next, Previous, Reset, Shuffle, Analyze, Help };
// Shared 20-unit line grid; no font glyph or platform-dependent emoji.
inline void draw_icon(Icon icon,Vector2 center,Color ink,float size=20){
    const float scale=size/20;
    auto p=[&](float x,float y){return Vector2{center.x+(x-10)*scale,center.y+(y-10)*scale};};
    auto line=[&](float x,float y,float x1,float y1){DrawLineEx(p(x,y),p(x1,y1),1.7f*scale,ink);};
    auto circle=[&](float x,float y,float r){DrawRing(p(x,y),(r-.8f)*scale,(r+.8f)*scale,0,360,24,ink);};
    auto rect=[&](float x,float y,float w,float h){line(x,y,x+w,y);line(x+w,y,x+w,y+h);line(x+w,y+h,x,y+h);line(x,y+h,x,y);};
    switch(icon){
    case Icon::Camera:rect(3,6,14,10);line(6,6,8,3);line(8,3,12,3);line(12,3,14,6);circle(10,11,3);break;
    case Icon::Xray:line(2,10,6,5);line(6,5,14,5);line(14,5,18,10);line(18,10,14,15);line(14,15,6,15);line(6,15,2,10);circle(10,10,2.5f);break;
    case Icon::Copy:rect(7,7,10,10);line(3,13,3,3);line(3,3,13,3);break;
    case Icon::Fit:case Icon::Fullscreen:line(3,8,3,3);line(3,3,8,3);line(12,3,17,3);line(17,3,17,8);line(17,12,17,17);line(17,17,12,17);line(8,17,3,17);line(3,17,3,12);if(icon==Icon::Fit)rect(7,7,6,6);break;
    case Icon::ZoomIn:case Icon::ZoomOut:circle(8,8,5);line(12,12,18,18);line(5,8,11,8);if(icon==Icon::ZoomIn)line(8,5,8,11);break;
    case Icon::Play:line(6,3,17,10);line(17,10,6,17);line(6,17,6,3);break;
    case Icon::Pause:line(6,3,6,17);line(14,3,14,17);break;
    case Icon::Next:line(4,4,13,10);line(13,10,4,16);line(4,16,4,4);line(16,4,16,16);break;
    case Icon::Previous:line(16,4,7,10);line(7,10,16,16);line(16,16,16,4);line(4,4,4,16);break;
    case Icon::Reset:DrawRing(p(10,10),6.2f*scale,7.8f*scale,-130,145,28,ink);line(4,3,4,8);line(4,8,9,8);break;
    case Icon::Shuffle:line(2,5,6,5);line(6,5,14,15);line(14,15,18,15);line(14,5,18,5);line(2,15,6,15);line(6,15,9,11);line(11,9,14,5);line(15,2,18,5);line(18,5,15,8);line(15,12,18,15);line(18,15,15,18);break;
    case Icon::Analyze:circle(5,5,2);circle(15,5,2);circle(10,16,2);line(7,5,13,5);line(6,7,9,14);line(14,7,11,14);break;
    case Icon::Help:circle(10,10,8);line(7,7,8,5);line(8,5,12,5);line(12,5,13,7);line(13,7,10,10);line(10,10,10,12);circle(10,15,.7f);break;
    }
}
}
