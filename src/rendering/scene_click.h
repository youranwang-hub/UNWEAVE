#pragma once
#include "raylib.h"

namespace unweave::view {
// Release on the same arrow, without ever crossing the drag threshold.
class SceneClick {
    Vector2 origin_{};
    int arrow_=0;
public:
    void cancel(){arrow_=0;}
    int update(bool pressed,bool down,bool released,bool eligible,Vector2 point,int hit,bool interrupted=false){
        if(pressed){origin_=point;arrow_=eligible&&!interrupted?hit:0;}
        float dx=point.x-origin_.x,dy=point.y-origin_.y;
        if(!eligible||interrupted||dx*dx+dy*dy>=25)cancel();
        int result=released&&arrow_==hit?arrow_:0;
        if(released||(!down&&!pressed))cancel();
        return result;
    }
};

// Count only completed scene clicks, never a selection from the graph.
class LabDoubleClick {
    int arrow_=0;
    double time_=0;
    Vector2 point_{};
public:
    void cancel(){arrow_=0;}
    bool click(int arrow,Vector2 point,double now){
        const float dx=point.x-point_.x,dy=point.y-point_.y;
        if(arrow&&arrow==arrow_&&now-time_<=0.4&&dx*dx+dy*dy<=36){
            cancel();
            return true;
        }
        arrow_=arrow;
        point_=point;
        time_=now;
        return false;
    }
};
}
