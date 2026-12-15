#pragma once
#include "rendering/graph_layout.h"
#include "rendering/ui_components.h"
#include "rendering/prototype.h"
#include "raymath.h"
#include <map>
#include <set>

namespace unweave::view {
// One instance per workspace. Reset when replacing the level, even if its arrow IDs match.
class DependencyView {
    GraphLayout layout_;
    std::set<int> ready_nodes_;
    std::map<int,Vector2> graph_positions_;
    std::string graph_key_;
    float graph_zoom_=1;
    Vector2 graph_pan_{};
    bool pressed_=false,panning_=false,auto_fit_=true;
public:
    std::optional<DependencyGraph> data;
    std::optional<DependencyEdge> edge;
    int hovered=0;
    bool changed=false;
    bool ready(int id)const{return ready_nodes_.count(id)!=0;}
    void sync(const GameState& state,bool full){
        std::string key=full?"full":"basic";
        for(const auto& arrow:state.arrows())key+=arrow.removed?'x':arrow.reversed?'r':'o';
        changed=key!=graph_key_;
        if(!changed)return;
        data=DependencyGraph::build(state);
        layout_=layout_graph(*data);
        graph_key_=std::move(key);
        edge.reset();
        ready_nodes_.clear();
        if(full)for(int id:data->ids()){
            if(MovementEngine::simulate(state,id).success)ready_nodes_.insert(id);
        }
    }
    bool draw(Rectangle area,const GameState& state,int& selected,int scene_hover,bool full,int event_focus=0);
};

inline bool DependencyView::draw(Rectangle area,const GameState& state,int& selected,int scene_hover,bool full,int event_focus){
    using ui::text;
    using ui::label;
    sync(state,full);
    if(edge&&edge->dependent!=representative_id(*data,selected))edge.reset();
    hovered=0;
    ui::box(area,theme.background);ui::outline(area,theme.border);
    Rectangle fit{area.x+area.width-48,area.y+10,36,36};bool hover=ui::over(area)&&!CheckCollisionPointRec(display::mouse(),fit);
    if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT))pressed_=hover;
    if(IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE))panning_=hover;
    if(!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))panning_=false;
    const bool grouped=std::any_of(data->groups().begin(),data->groups().end(),[](const auto& g){return g.size()>1;});
    const float pitch=grouped?64.f:44.f;
    const auto slots=graph_slots(layout_,*data,int((area.height-70)/pitch));
    const int lanes=std::max(1,int(slots.counts.size()));
    float world_w=std::max(area.width-40,lanes*64.f);
    float world_h=area.height-70;
    const float fit_zoom=std::min(1.f,(area.width-40)/world_w);
    if(auto_fit_){graph_zoom_=fit_zoom;graph_pan_={};}
    const float wheel=hover?GetMouseWheelMove():0;
    if(wheel!=0){
        auto_fit_=false;
        float ratio=std::clamp(graph_zoom_*std::exp(wheel*.12f),std::min(.55f,(area.width-40)/world_w),2.5f)/graph_zoom_;
        Vector2 anchor{display::mouse().x-area.x-area.width/2,display::mouse().y-area.y-(area.height+64)/2};
        graph_pan_=Vector2Lerp(anchor,graph_pan_,ratio);
        graph_zoom_*=ratio;
    }
    if(panning_)graph_pan_=Vector2Add(graph_pan_,display::mouse_delta());
    if(ui::icon_button(fit,ui::Icon::Fit,"适配依赖图")){
        auto_fit_=true;graph_zoom_=fit_zoom;graph_pan_={};
    }
    const float dx=std::max(0.f,(world_w*graph_zoom_-area.width+40)/2);
    const float dy=std::max(0.f,(world_h*graph_zoom_-area.height+70)/2);
    graph_pan_.x=std::clamp(graph_pan_.x,-dx,dx);
    graph_pan_.y=std::clamp(graph_pan_.y,-dy,dy);
    text("当前空间 · 依赖结构",area.x+14,area.y+13,14);
    if(area.width>=430)label("滚轮缩放 · 中键平移",area.x+area.width-213,area.y+22);
    text(std::to_string(data->ids().size())+" 节点 · "+std::to_string(data->edges().size())+" 边",area.x+14,area.y+39,12,theme.muted);
    DrawLineEx({area.x+1,area.y+65},{area.x+area.width-1,area.y+65},1,theme.border);
    Rectangle plot{area.x+2,area.y+66,area.width-4,area.height-68};
    Rectangle clip=GetCollisionRec(plot,ui::input_clip);display::scissor(int(clip.x),int(clip.y),std::max(1,int(clip.width)),std::max(1,int(clip.height)));
    for(float xx=area.x+14;xx<area.x+area.width;xx+=22)for(float yy=area.y+78;yy<area.y+area.height;yy+=22)DrawCircle(int(xx),int(yy),.7f,Fade(theme.border,.7f));
    if(data){const auto& ids=data->ids();int n=int(ids.size());
        std::vector<Vector2> positions;
        for(int i=0;i<n;++i){
            int lane=slots.lane[i];
            Vector2 target{(lane+.5f)/lanes,(slots.row[i]+.5f)/slots.counts[lane]};
            auto it=graph_positions_.try_emplace(ids[i],target).first;
            it->second=Vector2Lerp(it->second,target,1-std::exp(-10*ui::delta));
            positions.push_back({plot.x+plot.width/2+(it->second.x-.5f)*world_w*graph_zoom_+graph_pan_.x,
                                 plot.y+plot.height/2+(it->second.y-.5f)*world_h*graph_zoom_+graph_pan_.y});
        }
        auto index=[&](int id){return int(std::find(ids.begin(),ids.end(),id)-ids.begin());};
        const float radius=std::min(21.f,(pitch/2-(grouped?13:5))*graph_zoom_);
        float nearest=radius+5;
        if(hover&&CheckCollisionPointRec(display::mouse(),plot)){
            for(int i=0;i<n;++i){
                float distance=Vector2Distance(display::mouse(),positions[i]);
                if(distance<nearest){nearest=distance;hovered=ids[i];}
            }
        }
        bool node_hit=hovered!=0;
        if(node_hit&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pressed_){
            selected=hovered;edge.reset();
        }
        int focus=hovered?hovered:scene_hover?scene_hover:selected;
        if(!focus)focus=event_focus;
        focus=representative_id(*data,focus);
        auto point_on=[](Vector2 a,Vector2 b,Vector2 c,Vector2 d,float t){float u=1-t;return Vector2Add(Vector2Add(Vector2Scale(a,u*u*u),Vector2Scale(b,3*u*u*t)),Vector2Add(Vector2Scale(c,3*u*t*t),Vector2Scale(d,t*t*t)));};
        float closest=7;std::optional<DependencyEdge> edge_hit;
        for(const auto& e:data->edges()){
            auto a=positions[index(e.prerequisite)],d=positions[index(e.dependent)];bool same=slots.lane[index(e.prerequisite)]==slots.lane[index(e.dependent)];
            Vector2 b,c;if(same){a.x+=radius;d.x+=radius;b={a.x+45*graph_zoom_,a.y};c={d.x+45*graph_zoom_,d.y};}else{auto dir=Vector2Normalize(Vector2Subtract(d,a));a=Vector2Add(a,Vector2Scale(dir,radius+2));d=Vector2Subtract(d,Vector2Scale(dir,radius+5));b={a.x+(d.x-a.x)*.48f,a.y};c={d.x-(d.x-a.x)*.48f,d.y};}
            bool chosen=edge&&edge->prerequisite==e.prerequisite&&edge->dependent==e.dependent&&edge->kind==e.kind;
            bool incident=focus&&(e.prerequisite==focus||e.dependent==focus);Color color=chosen||incident?theme.accent:e.kind==DependencyKind::Logical?Color{185,125,92,255}:theme.muted;
            if(focus&&!incident&&!chosen)color=Fade(color,.32f);
            if(chosen||incident){DrawCircleV(a,3,color);DrawCircleV(d,3,color);}
            Vector2 last=a;
            for(int k=1;k<=24;++k){auto next=point_on(a,b,c,d,k/24.0f);if(e.kind==DependencyKind::Physical||k%4<2)DrawLineEx(last,next,chosen||incident?2.5f:1.6f,color);
                if(hover&&!node_hit&&CheckCollisionPointRec(display::mouse(),plot)){auto delta=Vector2Subtract(next,last);float length=Vector2LengthSqr(delta);float t=length?std::clamp(Vector2DotProduct(Vector2Subtract(display::mouse(),last),delta)/length,0.0f,1.0f):0;float dist=Vector2Distance(display::mouse(),Vector2Add(last,Vector2Scale(delta,t)));if(dist<closest){closest=dist;edge_hit=e;}}
                last=next;
            }
            auto tangent=Vector2Normalize(Vector2Subtract(d,point_on(a,b,c,d,.94f)));Vector2 normal{-tangent.y,tangent.x};
            DrawTriangle(d,Vector2Subtract(Vector2Subtract(d,Vector2Scale(tangent,10)),Vector2Scale(normal,4.5f)),Vector2Add(Vector2Subtract(d,Vector2Scale(tangent,10)),Vector2Scale(normal,4.5f)),color);
        }
        if(edge_hit&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pressed_){edge=edge_hit;selected=edge_hit->dependent;}
        for(int i=0;i<n;++i){auto p=positions[i];bool picked=std::find(data->groups()[i].begin(),data->groups()[i].end(),focus)!=data->groups()[i].end();
            Color ring=!full?theme.border:ready(ids[i])?VisualStyle::ready:layout_.nodes[i].cyclic?VisualStyle::cycle:theme.border;
            float emphasis=ui::ease("node-focus:"+std::to_string(ids[i]),picked?1.0f:0.0f);if(emphasis>.01f)DrawCircleV(p,radius+9+emphasis*3,Fade(theme.accent,emphasis*.15f));
            if(picked)ring=theme.accent;DrawCircleV(p,radius+3,ring);DrawCircleV(p,radius,VisualStyle::identity(ids[i]));if(picked)DrawCircleLines(int(p.x),int(p.y),radius+6,theme.accent);
            std::string id=std::to_string(ids[i]);int font=radius<15?12:16;if(radius>=11||picked)text(id,p.x-ui_measure(id.c_str(),font).x/2,p.y-ui_font_size(font)/2,font,{37,44,64,255});
            if(full&&layout_.nodes[i].cyclic&&!ready(ids[i]))ui::draw_icon(ui::Icon::Reset,{p.x+radius-2,p.y-radius+1},ring,13);
            if(data->groups()[i].size()>1&&graph_zoom_>.85f)text("共生",p.x-20,p.y+radius+6,12,theme.muted);
        }
    }
    EndScissorMode();
    if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT))pressed_=false;
    return hover;
}
}
