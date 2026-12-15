#pragma once
#include "rendering/ui_components.h"
#include "application/game_controller.h"

namespace unweave::view::ui {
inline void progress_card(float x,float& y,float w,std::size_t removed,std::size_t total,float progress){
    // Keep the progress dial legible in both themes.
    const Color indigo=theme.background.r<50?Color{61,64,143,255}:Color{80,82,187,255};
    const Color mint{137,248,218,255};
    box({x,y,w,108},indigo,19);
    Vector2 center{x+54,y+54};
    DrawRing(center,34,39,0,360,90,Fade(WHITE,.2f));
    if(progress>.001f)DrawRing(center,34,39,-90,-90+360*progress,90,mint);
    auto percent=std::to_string(int(progress*100+.5f))+"%";
    text(percent,center.x-ui_measure(percent,17).x/2,center.y-ui_font_size(17)/2,17,WHITE);
    text("解构进度",x+112,y+15,14,Fade(WHITE,.86f));
    text(std::to_string(removed)+" / "+std::to_string(total),x+111,y+36,25,WHITE);
    text("剩余 "+std::to_string(total-removed)+" 根",x+112,y+76,13,Fade(WHITE,.86f));
    // Isometric layers echo the planes of the playable space.
    for(int i=0;i<4;++i){
        float cx=x+w-62,cy=y+73-i*13;
        Vector2 plane[]={{cx-41,cy},{cx,cy-19},{cx+41,cy},{cx,cy+19},{cx-41,cy}};
        DrawTriangle(plane[0],plane[3],plane[1],Fade(WHITE,.08f));
        DrawTriangle(plane[1],plane[3],plane[2],Fade(WHITE,.08f));
        DrawLineStrip(plane,5,Fade(i==3?mint:WHITE,.28f+i*.17f));
    }
    y+=122;
}

inline void action_history(float x,float& y,float w,const std::vector<SolverAction>& actions){
    text("操作记录",x+4,y,17);
    const auto steps=std::to_string(actions.size())+" 步";
    label(steps,x+w-ui_measure(steps,14).x-5,y+3);
    y+=36;
    if(actions.empty()){label("尚无成功操作",x+5,y+8);y+=32;return;}
    // Show the latest five moves, newest first.
    const auto count=std::min<std::size_t>(5,actions.size());
    for(std::size_t i=0;i<count;++i){
        const auto index=actions.size()-i;
        const auto& action=actions[index-1];
        const float cy=y+20;
        if(i==0)box({x,y,w,40},theme.hover,11);
        if(i+1<count)DrawLineEx({x+21,cy+7},{x+21,cy+33},1.5f,theme.border);
        DrawCircleV({x+21,cy},6,VisualStyle::identity(action.arrow_id));
        text("箭头 "+std::to_string(action.arrow_id),x+40,y+9,15,i?theme.muted:theme.ink);
        text(action.kind==ActionKind::Reverse?"反向":"抽离",x+w*.52f,y+10,14,i?theme.muted:theme.accent);
        const auto step=std::to_string(index);
        text(step,x+w-15-ui_measure(step,14).x,y+10,14,theme.muted);
        y+=40;
    }
}

inline bool resource_button(Rectangle r,int index,const char* name,int count,bool enabled){
    const float y=r.y;
    const bool primary=index==1;
    bool hit=button(r,"",primary?Button::Primary:Button::Secondary,enabled,name);
    Color ink=!enabled?theme.muted:primary?theme.background:theme.ink;
    auto value=std::to_string(count);
    float badge=std::max(24.f,ui_measure(value,14).x+10);
    float left=r.x+(r.width-badge-8-ui_measure(name,15).x)/2;
    text(name,left,y+13,15,ink);
    float bx=left+ui_measure(name,15).x+8;
    box({bx,y+11,badge,26},Fade(ink,.12f),10);
    text(value,bx+(badge-ui_measure(value,14).x)/2,y+14,14,ink);
    return hit;
}
}
