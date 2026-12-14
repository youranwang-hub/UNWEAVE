#pragma once
#include <algorithm>
#include <array>
namespace unweave::view {
// Per-mode preferences use logical coordinates and survive window resizing.
class WorkspaceLayout {
    std::array<float,4> ratios_{.55f,.65f,.40f,.55f};
public:
    static constexpr float minimum_scene=460;
    static float minimum_panel(int mode){return mode==2?560.0f:400.0f;}
    static float clamp_boundary(float width,int mode,float value){return std::clamp(value,minimum_scene,std::max(minimum_scene,width-minimum_panel(mode)));}
    float boundary(float width,int mode)const{return clamp_boundary(width,mode,width*ratios_.at(mode));}
    void drag(float width,int mode,float value){if(width>0)ratios_.at(mode)=clamp_boundary(width,mode,value)/width;}
};
}
