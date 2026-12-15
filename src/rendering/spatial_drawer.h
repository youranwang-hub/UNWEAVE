#pragma once
#include "rendering/dependency_view.h"
#include "rendering/scene_click.h"
#include "rendering/workspace_layout.h"

namespace unweave::view {
// The drawer replaces the information panel. It never owns a game or a solver.
class SpatialDrawer {
    DependencyView view_;
    SceneClick press_;
    LabDoubleClick pair_;
    bool open_=false,returning_=false,holding_=false,moved_=false,edge_press_=false;
    float ratio_=.50f,start_=0,offset_=0,split_=0;
    Rectangle handle_{};
public:
    bool captured=false;
    bool open()const{return open_;}
    int hover()const{return open_?view_.hovered:0;}
    void cancel(){holding_=captured=false;press_.cancel();pair_.cancel();view_.hovered=0;}
    void close(){returning_=open_;open_=false;cancel();}
    void toggle(){returning_=open_;open_=!open_;pair_.cancel();press_.cancel();view_.hovered=0;view_.edge.reset();}

    // Pressing the edge tab opens the drawer. Dragging its divider back to the edge docks it.
    float layout(float width,float height,float base,float dt,Vector2 mouse,bool pressed,bool down,bool released){
        handle_={width-30,(height+76)/2-40,30,80};
        const float lo=WorkspaceLayout::minimum_scene,hi=width-420;
        if(!split_||(!open_&&!returning_))split_=base;
        const bool tab=CheckCollisionPointRec(mouse,handle_);
        const bool divider=open_&&mouse.y>90&&mouse.y<height-14&&std::abs(mouse.x-split_)<=9;
        if(pressed&&(tab||divider)){
            holding_=true;edge_press_=tab;moved_=false;start_=mouse.x;
            offset_=divider?mouse.x-split_:0;
            pair_.cancel();press_.cancel();
        }
        captured=holding_||tab||divider;
        if(holding_){
            moved_|=std::abs(mouse.x-start_)>=5;
            if(moved_){
                const float target=mouse.x-offset_;
                if(target<width-90){
                    open_=true;returning_=false;split_=std::clamp(target,lo,hi);
                    ratio_=split_/width;
                }else if(released&&open_)toggle();
            }else if(released&&(edge_press_?tab:divider))toggle();
            if(!down)holding_=false;
        }
        if(!open_&&!returning_)return split_=base;
        const float target=open_?std::clamp(width*ratio_,lo,hi):base;
        if(!holding_)split_+=(target-split_)*(1-std::exp(-18*dt));
        if(std::abs(split_-target)<.5f){split_=target;returning_=false;}
        return split_=std::clamp(split_,lo,width-400);
    }
    float update(float width,float height,float base,float dt,bool enabled){
        if(!enabled||!IsWindowFocused()){
            cancel();
            returning_=false;
            if(!enabled)open_=false;
            split_=open_?std::clamp(width*ratio_,WorkspaceLayout::minimum_scene,width-420):base;
            return split_;
        }
        auto point=display::mouse();
        const float split=layout(width,height,base,dt,point,IsMouseButtonPressed(MOUSE_BUTTON_LEFT),
            IsMouseButtonDown(MOUSE_BUTTON_LEFT),IsMouseButtonReleased(MOUSE_BUTTON_LEFT));
        if(captured){
            if(holding_||IsMouseButtonPressed(MOUSE_BUTTON_LEFT))ui::active_control.clear();
            SetMouseCursor(holding_||!CheckCollisionPointRec(point,handle_)?MOUSE_CURSOR_RESIZE_EW:MOUSE_CURSOR_POINTING_HAND);
        }
        return split;
    }
    bool select(int id,Vector2 point,double now,int& selected){
        selected=id;view_.edge.reset();
        return pair_.click(id,point,now);
    }
    int scene_click(bool inside,int hit,int& selected,bool can_move){
        const bool interrupted=IsMouseButtonDown(MOUSE_BUTTON_RIGHT)||IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)||GetMouseWheelMove()!=0;
        const bool released=IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        const int id=press_.update(IsMouseButtonPressed(MOUSE_BUTTON_LEFT),IsMouseButtonDown(MOUSE_BUTTON_LEFT),
            released,inside&&IsWindowFocused()&&!captured,display::mouse(),hit,interrupted);
        if(!inside||interrupted||!can_move||(released&&!id))pair_.cancel();
        if(!id)return 0;
        const bool twice=select(id,display::mouse(),GetTime(),selected);
        if(!can_move)pair_.cancel();
        return can_move&&twice?id:0;
    }
    void handle(){
        const bool previous=ui::pointer_captured;ui::pointer_captured=false;
        const float x=handle_.x,cy=handle_.y+40;
        if(open_)ui::box({split_-3,cy-28,6,56},captured?theme.accent:theme.border,3);
        ui::box({x-2,cy-40,42,82},Fade(theme.accent,.10f),16);
        ui::glass_surface({x,cy-40,46,80},ui::mix(theme.panel,theme.hover,captured?.95f:.55f),16,false);
        ui::draw_icon(ui::Icon::Analyze,{x+16,cy-10},theme.accent,18);
        const float sign=open_?1.f:-1.f;
        DrawLineEx({x+16-3*sign,cy+8},{x+16+3*sign,cy+14},2,theme.accent);
        DrawLineEx({x+16+3*sign,cy+14},{x+16-3*sign,cy+20},2,theme.accent);
        if(!holding_)ui::tooltip(handle_,"spatial-edge",open_?"收起空间解析":"空间解析");
        ui::pointer_captured=previous;
    }
    void panel(Rectangle r,const GameState& state,int& selected,int scene_hover,bool full){
        using ui::text;
        const float x=r.x,y=r.y,w=r.width,bottom=y+r.height;
        ui::draw_icon(ui::Icon::Analyze,{x+12,y+18},theme.accent,22);
        text("空间解析",x+32,y+4,21);
        if(w>430)ui::label("单击选中 · 双击抽离",x+w-203,y+8);
        const bool collapse=ui::icon_button({x+w-38,y,36,36},ui::Icon::Next,"收起空间解析");
        const float legend=bottom-142;
        view_.draw({x,y+46,w-8,legend-y-58},state,selected,scene_hover,full);
        text("实线 · 物理阻挡     虚线 · 钥匙条件",x+4,legend,13,theme.muted);
        if(full){
            for(int i=0;i<2;++i){
                float px=x+w-152+i*72;
                DrawCircleV({px,legend+9},4,i?VisualStyle::cycle:VisualStyle::ready);
                text(i?"方向环":"就绪",px+10,legend,13,theme.muted);
            }
        }
        ui::glass_surface({x,legend+30,w,110},theme.panel,14,false);
        if(collapse)toggle();
        const auto& graph=*view_.data;
        const int focus=representative_id(graph,selected);
        if(!focus){
            text("选择箭头",x+16,legend+48,17);
            ui::label(w>430?"点击图中节点，查看前置和后继":"单击选中 · 双击抽离 · 右键反向",x+16,legend+87);
            return;
        }
        DrawCircleV({x+21,legend+53},6,VisualStyle::identity(selected));
        std::string title="箭头 "+std::to_string(selected);
        for(const auto& group:graph.groups())if(group.front()==focus&&group.size()>1){
            title+="   共生组";
            for(int id:group)title+=" "+std::to_string(id);
        }
        text(ui::ellipsis(title,w-54,16),x+35,legend+42,16);
        std::string before,after;
        for(const auto& e:graph.edges()){
            auto add=[&](std::string& line,int id){
                if(!line.empty())line+="、";
                line+=std::to_string(id);
                if(e.kind==DependencyKind::Logical)line+=" (钥匙)";
            };
            if(e.dependent==focus)add(before,e.prerequisite);
            if(e.prerequisite==focus)add(after,e.dependent);
        }
        auto relation=[&](float top,const char* name,const std::string& list){
            ui::label(name,x+16,top);
            text(ui::ellipsis(list.empty()?"无":list,w-114,14),x+96,top,14,theme.ink);
            if(ui_measure(list,14).x>w-114)ui::tooltip({x+96,top,w-114,22},name,list);
        };
        relation(legend+75,"前置",before);
        relation(legend+103,"后继",after);
    }
};
}
