#include "rendering/sandbox_workspace.h"
#include "rendering/editor_coordinates.h"
#include "rendering/lab_presentation.h"
#include <random>
#include <sstream>
#include <iomanip>
#include <limits>

namespace unweave::view {
namespace {
using ui::text;using ui::label;using ui::Button;
std::string number(double value,int digits=1){std::ostringstream s;s<<std::fixed<<std::setprecision(digits)<<value;return s.str();}
std::string point(Point3D p){return "("+std::to_string(p.x)+","+std::to_string(p.y)+","+std::to_string(p.z)+")";}
void title(const std::string& s,float x,float& y){text(s,x,y,26);y+=44;}
void row(const std::string& s,const std::string& value,float x,float& y,float w){float tw=ui_measure(value.c_str(),18).x;label(ui::ellipsis(s,std::max(80.0f,w-tw-20)),x,y+4);text(value,x+w-tw,y,18);y+=34;}
void card(Rectangle r){ui::glass_surface(r,ui::mix(theme.background,theme.panel,.72f));}
bool tool_action(Rectangle r,const std::string& name,const std::string& shortcut,bool enabled=true){
    bool hit=ui::button(r,name,Button::Secondary,enabled,"challenge:"+name);
    if(!shortcut.empty())ui::tooltip(r,"challenge-tip:"+name,name+" · "+shortcut);
    return hit;
}
std::string reason(const SimulationResult& m){if(m.success)return "可完整抽离";switch(m.failure){case SimulationFailure::ExternalCollision:return "被箭头 "+std::to_string(m.blocking_arrow.value_or(0))+" 阻挡";case SimulationFailure::Locked:return "钥匙条件尚未满足";case SimulationFailure::SelfCollision:return "路径与自身相撞";case SimulationFailure::ClosedBoundary:return "当前方向没有合法出口";default:return "共生或运动约束阻挡";}}
}
SandboxWorkspace::SandboxWorkspace(LevelRecord record):session_(record),camera_(record.level.dimensions){
    sync_parameters();
}
void SandboxWorkspace::sync_parameters(){
    const auto& record=session_.record();config_=record.config;config_.max_attempts=5000;
    special_=record.composite.value_or(CompositeConfig{});if(!record.composite){special_.reverse_count=special_.lock_count=special_.symbiosis_pairs=0;special_.restricted_exits=false;special_.reverse_budget=3;}
    seed_=std::to_string(record.seed);
}

bool SandboxWorkspace::start_generation(){
    try{std::size_t used=0;auto n=std::stoull(seed_,&used);if(used!=seed_.size()||n>std::numeric_limits<std::uint32_t>::max())throw std::invalid_argument("seed");
        if(special_.reverse_count>std::size_t(special_.reverse_budget)){notify("反向预算不能少于反向箭头数量");return false;}
        bool ok=session_.generate(config_,special_,std::uint32_t(n));if(ok){message_.clear();confirm_=false;}return ok;
    }catch(...){notify("请输入 0 至 4294967295 的整数种子");return false;}
}
void SandboxWorkspace::configuration(float x,float& y,float w){
    const bool wide=w>=500;
    const float half=(w-20)/2;
    const float spacing=10.f-7.f*ui::ease("sandbox-advanced-fold",advanced_?1.f:0.f);
    auto status=session_.status();
    const char* status_text=status==SpaceStatus::Generating?"正在挑选适合你的空间…":status==SpaceStatus::Failed?"暂未找到合适空间 · 原空间已保留":status==SpaceStatus::Verified?"当前空间 · 已验证可解":status==SpaceStatus::Cancelled?"已取消 · 继续原空间":"示例空间 · 调整参数后生成";
    bool inline_status=ui_measure(status_text,13).x+188<=w;
    ui::badge({x,y,inline_status?w-168:w,38},status_text,status==SpaceStatus::Verified);
    if(!inline_status)y+=44;
    if(ui::button({inline_status?x+w-156:x,y,inline_status?156:w,38},"自定义箭头编辑",Button::Secondary,!session_.generating()&&!session_.lab().busy()))open_editor();
    y+=50+spacing;
    if(status==SpaceStatus::Failed)y+=ui::wrapped(session_.message(),x,y,w,14,theme.muted)+10;
    const char* presets[]={"轻盈","交织","迷阵","混沌"};
    int columns=wide?4:2;
    ui::box({x,y,w,wide?46.f:88.f},theme.background,12);
    for(int i=0;i<4;++i){
        float pitch=(w-4)/columns;
        Rectangle r{x+4+(i%columns)*pitch,y+4+(i/columns)*42,pitch-4,38};
        bool selected=config_.dimensions==Point3D{3+i,3+i,3+i}&&std::abs(config_.target_fill-(i?0.45+0.025*i:0.2))<.001;
        if(ui::segment(r,std::string(presets[i])+" · "+std::to_string(3+i)+"³",selected)){
        config_.dimensions={3+i,3+i,3+i};config_.target_fill=i?0.45+0.025*i:0.2;config_.min_length=i?6:2;config_.max_length=i?14:4;config_.turn_probability=.75;
        special_.reverse_count=i?1:0;special_.lock_count=i>1?1:0;special_.symbiosis_pairs=i>1?1:0;special_.restricted_exits=i>1;
    }}
    y+=(wide?56:98)+spacing;
    text("空间尺寸",x,y,17);ui::toggle({x+w-44,y,44,24},locked_dimensions_);label("等比",x+w-86,y+2);y+=32;
    int* dimensions[]={&config_.dimensions.x,&config_.dimensions.y,&config_.dimensions.z};
    const char* axes[]={"宽","高","深"};
    for(int i=0;i<3;++i){
        const float pitch=(w+10)/3, dx=x+i*pitch, cw=pitch-10;
        const float label_width=wide?38.f:0.f;
        const float by=y+(wide?0:25);
        ui::glass_surface({dx,y,cw,wide?42.f:67.f},ui::mix(theme.background,theme.panel,.28f),13,false);
        if(wide){
            ui::box({dx+5,y+5,32,32},ui::tile_color(i),10);
            text(axes[i],dx+21-ui_measure(axes[i],15).x/2,y+11,15);
        }else label(axes[i],dx+(cw-ui_measure(axes[i],14).x)/2,y+4);
        if(ui::stepper({dx+label_width+5,by+5,cw-label_width-10,32},*dimensions[i],2,8)&&locked_dimensions_){
            int v=*dimensions[i];config_.dimensions={v,v,v};
        }
    }
    y+=(wide?52:77)+spacing;
    auto parameter=[&](float left,const char* name,auto& value,float low,float high,const char* id){
        label(name,left,y);
        auto percent=number(value*100,0)+"%";
        text(percent,left+half-ui_measure(percent,16).x,y,16,theme.accent);
        float v=float(value);
        ui::slider({left+7,y+24,half-14,26},v,low,high,id);value=v;
    };
    parameter(x,"目标填充率",config_.target_fill,.05f,.85f,"fill");
    parameter(x+half+20,"转折倾向",config_.turn_probability,0,1,"turn");
    y+=52;
    if(!advanced_)y+=ui::wrapped("越满越难排布，建议先从 20%–50% 开始",x,y,w,12)+12;
    label("随机种子",x,y+10);
    Rectangle field{x+86,y,w-190,40};ui::box(field,theme.background);ui::outline(field,seed_focus_?theme.accent:theme.border);text(seed_,field.x+10,y+8,15);
    if(ui::over(field)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))seed_focus_=true;
    else if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT))seed_focus_=false;
    if(ui::dock_icon({x+w-92,y,40,40},ui::Icon::Shuffle,"刷新随机种子")){seed_=std::to_string(std::random_device{}());seed_focus_=false;}
    if(ui::dock_icon({x+w-42,y,40,40},ui::Icon::Copy,"复制配置种子"))SetClipboardText(seed_.c_str());
    y+=48;
    if(!advanced_)y+=ui::wrapped("自动挑选可解空间；必要时更新种子，成功后可复制实际种子",x,y,w,12)+10;
    if(ui::button({x,y,w,38},advanced_?"− 高级配置":"+ 高级配置",Button::Secondary))advanced_=!advanced_;
    y+=48;
    if(!advanced_)return;
    const float cell=wide?half:w;
    auto row=[&](int index){
        return Rectangle{x+(wide?index%2*(cell+20):0),y+(wide?index/2:index)*46,cell,34};
    };
    auto quantity=[&](int index,const char* name,int& value,int low,int high){
        auto r=row(index);label(name,r.x,r.y+8);
        ui::stepper({r.x+cell-112,r.y,112,34},value,low,high);
    };
    int low=int(config_.min_length),high=int(config_.max_length);
    quantity(0,"最短箭头长度",low,2,18);
    high=std::max(low,high);quantity(1,"最长箭头长度",high,low,18);
    config_.min_length=low;config_.max_length=high;
    auto mechanism=[&](int index,const char* name,std::size_t& count,int maximum){
        auto r=row(index);bool on=count>0;label(name,r.x,r.y+8);
        if(ui::toggle({r.x+cell-42,r.y+5,42,24},on))count=on?1:0;
        if(on){
            int n=int(count);
            if(ui::stepper({r.x+cell-150,r.y,98,34},n,1,maximum))count=n;
        }
    };
    mechanism(2,"反向箭头",special_.reverse_count,4);
    mechanism(3,"条件锁定",special_.lock_count,8);
    mechanism(4,"共生箭头组",special_.symbiosis_pairs,4);
    auto exit_row=row(5);label("限制出口",exit_row.x,exit_row.y+8);
    ui::toggle({exit_row.x+cell-42,exit_row.y+5,42,24},special_.restricted_exits);
    quantity(6,"反向预算",special_.reverse_budget,0,10);
    y+=(wide?4:7)*46;
}
void SandboxWorkspace::report(float x,float& y,float w){
    std::string key=std::to_string(session_.epoch());
    if(session_.analyzing()){
        key+=":";
        for(auto a:session_.lab().bound_source().arrows())key+=a.removed?'x':a.reversed?'r':'o';
    }
    if(key!=metrics_key_){
        if(session_.analyzing())metrics_=DifficultyEvaluator::evaluate(session_.lab().bound_source());
        else metrics_=DifficultyEvaluator::evaluate(GameState(session_.record().level));
        metrics_key_=std::move(key);
    }
    const auto& m=*metrics_;
    title("解构报告",x,y);label(session_.analyzing()?"本次求解起点指标":"原始空间指标",x,y);y+=28;row("空间填充率",number(m.fill_ratio*100)+"%",x,y,w);row("平均长度 / 转折",number(m.average_length)+" / "+number(m.average_turns),x,y,w);
    row("依赖边",std::to_string(m.dependency_edges),x,y,w);row("当前可抽离",number(m.initially_removable_ratio*100)+"%",x,y,w);
    if(session_.analyzing()&&lab_tab_>0&&!session_.lab().busy()&&session_.lab().analysis()){
        const auto& s=session_.lab().analysis()->solve;
        y+=ui::wrapped(lab_result_summary(*session_.lab().analysis(),session_.lab().bound_source()),x,y,w,15,theme.accent)+12;
        if(!s.used_topology&&s.visited_nodes>0){row("访问 / 展开",std::to_string(s.visited_nodes)+" / "+std::to_string(s.expanded_nodes),x,y,w);row("搜索队列峰值",std::to_string(s.peak_queue),x,y,w);}
        else if(s.status==SolveStatus::SOLVED)row("已验证解操作",std::to_string(s.actions.size()),x,y,w);
        row("耗时",number(s.elapsed_ms,2)+" ms",x,y,w);
        if(s.minimum_reversals)row("最少反向",std::to_string(*s.minimum_reversals),x,y,w);
    }
}
void SandboxWorkspace::challenge(float x,float& y,float w){
    auto& g=session_.challenge();const auto& state=g.state();auto total=state.arrows().size();auto removed=std::count_if(state.arrows().begin(),state.arrows().end(),[](auto s){return s.removed;});
    if(g.complete())title("空间已解构",x,y);
    float progress=ui::ease("sandbox-progress",float(removed)/std::max(std::size_t(1),total));
    ui::box({x,y,w,74},ui::tile_color(4),16);
    Vector2 center{x+42,y+37};
    DrawRing(center,26,31,0,360,80,ui::mix(theme.border,theme.panel,.5f));
    if(progress>.001f)DrawRing(center,26,31,-90,-90+360*progress,80,theme.accent);
    auto percent=std::to_string(int(progress*100+.5f))+"%";
    text(percent,center.x-ui_measure(percent,15).x/2,center.y-ui_font_size(15)/2,15,theme.accent);
    label("解构进度",x+86,y+8);
    text(std::to_string(removed)+" / "+std::to_string(total),x+86,y+30,23);
    auto remaining="剩余 "+std::to_string(total-removed)+" 根";
    label(remaining,x+w-16-ui_measure(remaining,14).x,y+28);
    y+=82;
    const char* resources[]={"反向","提示","撤销"};
    int counts[]={state.reverse_remaining(),state.hint_remaining(),state.undo_remaining()};
    for(int i=0;i<3;++i){
        float cw=(w-16)/3,rx=x+i*(cw+8);
        auto value=std::to_string(counts[i]);
        ui::box({rx,y,cw,40},ui::tile_color(i),12);
        text(resources[i],rx+12,y+10,14);
        text(value,rx+cw-12-ui_measure(value,19).x,y+7,19,counts[i]?theme.ink:theme.muted);
    }
    y+=48;
    if(g.complete()){
        row("星级",std::to_string(g.stars())+" / 3",x,y,w);row("用时",number(g.elapsed(),0)+" 秒",x,y,w);row("失误 / 提示 / 撤销",std::to_string(g.mistakes())+" / "+std::to_string(g.hints_used())+" / "+std::to_string(g.undos_used()),x,y,w);if(ui::button({x,y,w,38},"重新挑战")){session_.restart();}y+=50;report(x,y,w);return;
    }
    const auto& actions=g.actions();
    const bool selected=selected_&&!state.arrow(selected_).removed;
    ui::glass_surface({x,y,w,80},ui::mix(theme.panel,theme.hover,.25f),14,false);
    if(selected){
        const auto& defs=state.level().arrows;
        const auto a=std::find_if(defs.begin(),defs.end(),[&](const auto& a){return a.id==selected_;});
        DrawCircleV({x+16,y+17},6,VisualStyle::identity(selected_));
        text("箭头 "+std::to_string(selected_),x+30,y+6,16);
        label(std::to_string(a->path.size())+" 单元 · "+(a->reversible?"可反向":"固定方向")+(a->symbiosis_group?" · 共生组":""),x+14,y+31);
        text(reason(MovementEngine::simulate(state,selected_)),x+14,y+54,14,theme.accent);
    }else{
        text("当前选中",x+14,y+10,16);
        label("左键点击左侧箭头即可抽离",x+14,y+43);
    }
    y+=88;
    text("操作记录",x,y,16);y+=24;
    if(actions.empty()){label("尚无成功操作",x,y);y+=22;return;}
    // Keep the last five actions visible, even at the minimum panel width.
    const auto first=actions.size()>5?actions.size()-5:0;
    const float column=w/2;
    for(auto i=first;i<actions.size();++i){
        const auto& action=actions[i];
        const float left=x+((i-first)%2)*column;
        const float top=y+((i-first)/2)*22;
        auto item=std::to_string(i+1)+"  "+(action.kind==ActionKind::Reverse?"反向":"抽离")+" · 箭头 "+std::to_string(action.arrow_id);
        label(ui::ellipsis(item,column-5),left,top);
        if(ui_measure(item,14).x>column-5)
            ui::tooltip({left,top,column,22},"history:"+std::to_string(i),item);
    }
    y+=((actions.size()-first+1)/2)*22;
}
void SandboxWorkspace::challenge_actions(float x,float y,float w){
    auto& g=session_.challenge();const auto& state=g.state();
    bool ready=session_.started()&&!g.paused()&&!g.busy()&&!session_.generating()&&!session_.hinting();
    if(!session_.started()){if(ui::action_button({x,y,w,48},ui::Icon::Play,"开始自由挑战"))session_.start();y+=55;}
    else{
        const std::string feedback=g.paused()?"已暂停 · 点击继续":session_.hinting()?"正在计算提示…":g.message();
        if(g.hint_arrow()&&!g.paused()&&!session_.hinting()){
            ui::box({x,y-3,w,27},theme.accent,8);
            const auto message=ui::ellipsis(feedback,w-16,15);
            text(message,x+(w-ui_measure(message,15).x)/2,y,15,WHITE);
        }else text(ui::ellipsis(feedback,w,15),x,y,15,theme.accent);
        y+=29;
        if(g.paused()){
            if(ui::button({x,y,w,48},"继续游戏",Button::Primary))session_.toggle_pause();
        }else if(ui::button({x,y,w,48},"抽离选中",Button::Primary,ready&&selected_>0))g.request_extract(selected_);
        y+=55;
        const float cell=(w-16)/3;
        if(tool_action({x,y,cell,44},"反向","右键单击箭头",ready&&g.can_reverse(selected_)))g.reverse(selected_);
        if(ui::button({x+cell+8,y,cell,44},"提示",Button::Primary,ready&&state.hint_remaining()>0))session_.request_hint();
        if(tool_action({x+2*(cell+8),y,cell,44},"撤销","",ready&&g.can_undo()))g.undo();
        y+=53;
    }
    if(session_.started()&&ui::button({x,y,w,36},"重置当前挑战",Button::Danger,!g.busy()&&!session_.hinting())){reset_confirmation_=true;confirm_=true;}y+=48;
}
void SandboxWorkspace::graph(Rectangle area){
    auto& lab=session_.lab();const auto& state=lab.game().state();std::string key=std::to_string(session_.epoch());for(auto a:state.arrows())key+=a.removed?'x':a.reversed?'r':'o';
    bool changed=key!=graph_key_;
    if(changed){graph_=DependencyGraph::build(state);layout_=layout_graph(*graph_);graph_key_=key;selected_edge_.reset();graph_age_=0;ready_nodes_.clear();for(int id:graph_->ids())if(MovementEngine::simulate(state,id).success)ready_nodes_.insert(id);}
    graph_age_+=ui::delta;graph_hover_=0;
    ui::box(area,theme.background);ui::outline(area,theme.border);
    Rectangle fit{area.x+area.width-48,area.y+10,36,36};bool hover=ui::over(area)&&!CheckCollisionPointRec(display::mouse(),fit);
    if(hover&&(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)||IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)))pointer_owner_=3;
    graph_wheel_=hover;
    const bool grouped=std::any_of(graph_->groups().begin(),graph_->groups().end(),[](const auto& g){return g.size()>1;});
    const float pitch=grouped?64.f:44.f;
    const auto slots=graph_slots(layout_,*graph_,int((area.height-70)/pitch));
    const int lanes=std::max(1,int(slots.counts.size()));
    float world_w=std::max(area.width-40,lanes*64.f);
    float world_h=area.height-70;
    if(changed&&graph_positions_.empty()){graph_zoom_=1;graph_pan_={};}
    const float wheel=hover?GetMouseWheelMove():0;
    if(wheel!=0){
        float ratio=std::clamp(graph_zoom_*std::exp(wheel*.12f),std::min(.55f,(area.width-40)/world_w),2.5f)/graph_zoom_;
        Vector2 anchor{display::mouse().x-area.x-area.width/2,display::mouse().y-area.y-(area.height+64)/2};
        graph_pan_=Vector2Lerp(anchor,graph_pan_,ratio);
        graph_zoom_*=ratio;
    }
    if(pointer_owner_==3&&IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))graph_pan_=Vector2Add(graph_pan_,display::mouse_delta());
    if(ui::icon_button(fit,ui::Icon::Fit,"适配依赖图")){
        graph_zoom_=std::min(1.f,(area.width-40)/world_w);graph_pan_={};
    }
    const float dx=std::max(0.f,(world_w*graph_zoom_-area.width+40)/2);
    const float dy=std::max(0.f,(world_h*graph_zoom_-area.height+70)/2);
    graph_pan_.x=std::clamp(graph_pan_.x,-dx,dx);
    graph_pan_.y=std::clamp(graph_pan_.y,-dy,dy);
    text("当前空间 · 依赖结构",area.x+14,area.y+13,14);
    label("滚轮缩放 · 中键平移",area.x+area.width-213,area.y+22);
    text(std::to_string(graph_->ids().size())+" 节点 · "+std::to_string(graph_->edges().size())+" 边",area.x+14,area.y+39,12,theme.muted);
    DrawLineEx({area.x+1,area.y+65},{area.x+area.width-1,area.y+65},1,theme.border);
    Rectangle plot{area.x+2,area.y+66,area.width-4,area.height-68};
    Rectangle clip=GetCollisionRec(plot,ui::input_clip);display::scissor(int(clip.x),int(clip.y),std::max(1,int(clip.width)),std::max(1,int(clip.height)));
    for(float xx=area.x+14;xx<area.x+area.width;xx+=22)for(float yy=area.y+78;yy<area.y+area.height;yy+=22)DrawCircle(int(xx),int(yy),.7f,Fade(theme.border,.7f));
    if(graph_){const auto& ids=graph_->ids();int n=int(ids.size());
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
                if(distance<nearest){nearest=distance;graph_hover_=ids[i];}
            }
        }
        bool node_hit=graph_hover_!=0;
        if(node_hit&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pointer_owner_==3){
            selected_=graph_hover_;selected_edge_.reset();body_step_=0;
        }
        int focus=graph_hover_?graph_hover_:hover_?hover_:selected_;
        const auto event=lab.event();if(!focus&&!solution_playback_&&event&&event->arrow_id>0)focus=event->arrow_id;
        focus=representative_id(*graph_,focus);
        auto point_on=[](Vector2 a,Vector2 b,Vector2 c,Vector2 d,float t){float u=1-t;return Vector2Add(Vector2Add(Vector2Scale(a,u*u*u),Vector2Scale(b,3*u*u*t)),Vector2Add(Vector2Scale(c,3*u*t*t),Vector2Scale(d,t*t*t)));};
        float closest=7;std::optional<DependencyEdge> edge_hit;
        for(const auto& e:graph_->edges()){
            auto a=positions[index(e.prerequisite)],d=positions[index(e.dependent)];bool same=slots.lane[index(e.prerequisite)]==slots.lane[index(e.dependent)];
            Vector2 b,c;if(same){a.x+=radius;d.x+=radius;b={a.x+45*graph_zoom_,a.y};c={d.x+45*graph_zoom_,d.y};}else{auto dir=Vector2Normalize(Vector2Subtract(d,a));a=Vector2Add(a,Vector2Scale(dir,radius+2));d=Vector2Subtract(d,Vector2Scale(dir,radius+5));b={a.x+(d.x-a.x)*.48f,a.y};c={d.x-(d.x-a.x)*.48f,d.y};}
            bool chosen=selected_edge_&&selected_edge_->prerequisite==e.prerequisite&&selected_edge_->dependent==e.dependent&&selected_edge_->kind==e.kind;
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
        if(edge_hit&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pointer_owner_==3){selected_edge_=edge_hit;selected_=edge_hit->dependent;}
        for(int i=0;i<n;++i){auto p=positions[i];bool picked=std::find(graph_->groups()[i].begin(),graph_->groups()[i].end(),focus)!=graph_->groups()[i].end();
            Color ring=ready_nodes_.count(ids[i])?VisualStyle::ready:layout_.nodes[i].cyclic?VisualStyle::cycle:theme.border;
            float emphasis=ui::ease("node-focus:"+std::to_string(ids[i]),picked?1.0f:0.0f);if(emphasis>.01f)DrawCircleV(p,radius+9+emphasis*3,Fade(theme.accent,emphasis*.15f));
            if(picked)ring=theme.accent;DrawCircleV(p,radius+3,ring);DrawCircleV(p,radius,VisualStyle::identity(ids[i]));if(picked)DrawCircleLines(int(p.x),int(p.y),radius+6,theme.accent);
            std::string id=std::to_string(ids[i]);int font=radius<15?12:16;if(radius>=11||picked)text(id,p.x-ui_measure(id.c_str(),font).x/2,p.y-ui_font_size(font)/2,font,{37,44,64,255});
            if(layout_.nodes[i].cyclic&&!ready_nodes_.count(ids[i]))ui::draw_icon(ui::Icon::Reset,{p.x+radius-2,p.y-radius+1},ring,13);
            if(graph_->groups()[i].size()>1&&graph_zoom_>.85f)text("共生",p.x-20,p.y+radius+6,12,theme.muted);
        }
    }
    EndScissorMode();display::scissor(int(ui::input_clip.x),int(ui::input_clip.y),int(ui::input_clip.width),int(ui::input_clip.height));
}
void SandboxWorkspace::advanced_details(float x,float& y,float w){
    if(ui::button({x,y,w,34},details_?"− 数据结构高级详情":"+ 数据结构高级详情",Button::Text))details_=!details_;y+=44;if(!details_)return;
    const char* tabs[]={"坐标 / deque","占用数组","邻接表"};for(int i=0;i<3;++i)if(ui::segment({x+i*(w+6)/3,y,(w-12)/3,38},tabs[i],detail_tab_==i))detail_tab_=i;y+=51;
    label("当前挑战 · 内部坐标 (X, Y, Z) 对应编辑器 (X, Z, Y)",x,y);y+=30;
    const auto& state=session_.lab().game().state();
    if(detail_tab_==0&&selected_&&!state.arrow(selected_).removed){auto motion=MovementEngine::simulate(state,selected_);
        if(ui::button({x,y,80,32},"前一步",Button::Text))body_step_=std::max(0,body_step_-1);if(ui::button({x+90,y,80,32},"后一步",Button::Text))++body_step_;y+=42;
        label("真实蛇形运动轨迹 · 步 "+std::to_string(body_step_),x,y);y+=26;
        for(const auto& member:motion.member_trajectories)if(!member.frames.empty()){
            body_step_=std::min(body_step_,int(member.frames.size()-1));std::string line="deque "+std::to_string(member.arrow_id)+": ";
            for(auto p:member.frames[body_step_]){if(line.size()>std::size_t(std::max(16.0f,w/8))){label(line,x,y);y+=23;line.clear();}line+=point(p)+" ";}label(line,x,y);y+=25;
        }
    }else if(detail_tab_==1){auto d=state.level().dimensions;z_=std::clamp(z_,0,d.z-1);label("内部 Z 切片 · 深度",x,y+7);ui::stepper({x+w-155,y,155,34},z_,0,d.z-1);y+=46;label("index = x + y × width + z × width × height",x,y);y+=27;for(int yy=0;yy<d.y;++yy){std::string line;for(int xx=0;xx<d.x;++xx)line+=std::to_string(state.grid().occupant({xx,yy,z_}))+"   ";label(line,x,y);y+=24;}}
    else if(detail_tab_==2&&graph_){for(std::size_t i=0;i<graph_->ids().size();++i){std::string line=std::to_string(graph_->ids()[i])+" [入度 "+std::to_string(graph_->indegrees()[i])+"] → ";for(auto j:graph_->adjacency()[i])line+=std::to_string(graph_->ids()[j])+" ";label(line,x,y);y+=25;}}
    else {label("选择三维箭头或图节点查看真实轨迹",x,y);y+=28;}
    if(lab_tab_==2&&!solution_playback_){auto e=session_.lab().event();if(e){y+=14;text("搜索队列快照",x,y,18);y+=34;for(const auto& q:e->queue){std::ostringstream item;item<<"0x"<<std::hex<<q.removed<<" / 0x"<<q.reversed<<" 代价 "<<std::dec<<q.cost;y+=ui::wrapped(item.str(),x,y,w,12)+5;}if(e->queue_size>e->queue.size()){label("记录仅保留前32项，规模取真实队列大小",x,y);y+=27;}}}

}
void SandboxWorkspace::algorithm_mode(int tab){
    auto& lab=session_.lab();if(lab.busy())return;lab.pause();solution_playback_=false;lab_tab_=std::clamp(tab,0,2);timeline_dragging_=false;
    lab.clear_analysis();graph_key_.clear();scroll_=0;
}
void SandboxWorkspace::timeline(float x,float& y,float w){
    auto& lab=session_.lab();const auto& a=lab.analysis();std::size_t count=a?(solution_playback_?a->solve.actions.size():a->trace.events.size()):0;
    std::size_t current=solution_playback_?lab.action_cursor():lab.cursor();
    label(solution_playback_?"解操作时间轴":"算法事件时间轴",x,y);text(std::to_string(current)+" / "+std::to_string(count),x+w-125,y,14,theme.accent);y+=26;
    if(!timeline_dragging_)timeline_target_=float(current);
    bool previous=ui::blocked;ui::blocked=previous||lab.game().paused()||!count||lab.busy()||lab.seeking()||(lab.shared_session()&&solution_playback_);
    if(ui::slider({x,y,w,27},timeline_target_,0,float(std::max(std::size_t(1),count)),"algorithm-timeline")){if(!timeline_dragging_)lab.pause();timeline_dragging_=true;}
    if(timeline_dragging_&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)){lab.seek(std::size_t(std::round(timeline_target_)),solution_playback_);timeline_dragging_=false;}
    ui::blocked=previous;y+=39;
    if(lab.seeking()){label("正在用真实引擎定位步骤…",x,y);y+=27;}
    auto e=solution_playback_?nullptr:lab.event();if(e){std::string step;
        switch(e->kind){case TraceKind::TopologyReady:step="初始化：收集零入度节点";break;case TraceKind::TopologyPop:step="取出节点 "+std::to_string(e->arrow_id)+"，处理后继入度";break;case TraceKind::SearchPop:step="弹出搜索状态，当前反向代价 "+std::to_string(e->cost);break;case TraceKind::SearchRelax:step=std::string(e->action?"反向 +1，入队尾":"抽离 +0，入队首")+" · 箭头 "+std::to_string(e->arrow_id);break;default:step="真实生成事件";break;}
        y+=ui::wrapped(step,x,y,w,14,theme.accent)+7;
    }
}
void SandboxWorkspace::laboratory(float x,float& y,float w,float available){
    auto& lab=session_.lab();text("理解空间的秩序",x,y,24);y+=46;
    const char* tabs[]={"依赖分析","拓扑排序","状态搜索"};ui::box({x-4,y-4,w+8,48},theme.background,8);for(int i=0;i<3;++i)if(ui::segment({x+i*(w+8)/3,y,(w-16)/3,40},tabs[i],lab_tab_==i,!lab.busy())&&!lab.busy()&&lab_tab_!=i){algorithm_mode(i);}y+=56;
    if(lab_tab_==1){
        y+=ui::wrapped("在当前方向下寻找抽离顺序，不使用反向操作。生成顺序后可逐步回放。",x,y,w,14,theme.muted)+14;
    }else if(lab_tab_==2){
        y+=ui::wrapped(lab_search_supported(lab.bound_source())?"考虑抽离与反向，寻找最少反向次数的解法。解操作回放会推进当前空间。":lab_search_limit(lab.bound_source()),x,y,w,14,theme.muted)+14;
    }
    Rectangle canvas{x,y,w,std::clamp(available-222,220.0f,330.0f)};graph_area_=canvas;graph(canvas);y+=canvas.height+14;
    const char* states[]={"就绪","阻塞","方向环","选中"};Color inks[]={VisualStyle::ready,theme.muted,VisualStyle::cycle,theme.accent};
    for(int i=0;i<4;++i){DrawCircle(int(x+i*w/4+5),int(y+10),4,inks[i]);text(states[i],x+i*w/4+17,y,12,theme.muted);}y+=29;
    label("实线：物理 · 虚线：钥匙条件 · 前置 → 被依赖",x,y);y+=28;
    if(lab_tab_>0&&!lab.busy()&&lab.analysis()){
        if(lab.analysis()->solve.actions.empty())solution_playback_=false;
        timeline(x,y,w);
    }
    if(graph_&&!graph_->constraints().empty()){text("独立运动约束："+std::to_string(graph_->constraints().size()),x,y,14,theme.accent);y+=26;}
    if(lab_tab_==0){
        text(selected_edge_?"依赖原因":selected_?"箭头 "+std::to_string(selected_):"节点详情",x,y,19);y+=32;
        if(selected_edge_){auto e=*selected_edge_;y+=ui::wrapped("节点 "+std::to_string(e.prerequisite)+" → "+std::to_string(e.dependent)+(e.kind==DependencyKind::Physical?"：前者形成物理阻挡，必须先移除。":"：钥匙条件依赖，必须先解除锁定。"),x,y,w,14,theme.accent)+10;}
        if(selected_&&!lab.game().state().arrow(selected_).removed){y+=ui::wrapped(reason(MovementEngine::simulate(lab.game().state(),selected_)),x,y,w,15,theme.accent)+8;
            if(graph_)for(const auto& edge:graph_->edges())if(edge.dependent==representative_id(*graph_,selected_)){y+=ui::wrapped("前置 "+std::to_string(edge.prerequisite)+(edge.kind==DependencyKind::Physical?" · 物理路径阻挡":" · 钥匙锁定条件"),x,y,w,13)+4;}
            if(ui::button({x,y,(w-10)/2,36},"抽离箭头",Button::Secondary,!lab.busy()&&!lab.seeking()&&!lab.game().busy()&&!lab.game().paused())){lab.game().request_extract(selected_);}
            if(ui::button({x+(w+10)/2,y,(w-10)/2,36},"反向箭头",Button::Secondary,!lab.busy()&&!lab.seeking()&&lab.game().can_reverse(selected_))){lab.game().reverse(selected_);}y+=47;
        }else{label("点击图节点或左侧箭头进行联动",x,y);y+=32;}
    }else{
        const auto e=solution_playback_?nullptr:lab.event();text(solution_playback_?"解操作 · 当前挑战":lab_tab_==1?"事件快照 · 就绪队列":"事件快照 · 0-1 BFS",x,y,19);y+=32;
        if(e){
            if(lab_tab_==1){
                label("就绪队列（队首 → 队尾）",x,y);y+=29;float cursor=x;
                for(int id:e->ready){std::string item=std::to_string(id);float width=std::max(40.0f,ui_measure(item.c_str(),14).x+20);if(cursor+width>x+w){cursor=x;y+=37;}ui::badge({cursor,y,width,30},item,true);cursor+=width+8;}y+=e->ready.empty()?6:40;
            }else{y+=ui::wrapped("当前代价 "+std::to_string(e->cost)+" · 队列 "+std::to_string(e->queue_size)+" · 已访问 "+std::to_string(e->visited),x,y,w)+5;
                std::ostringstream masks;masks<<"removed 0x"<<std::hex<<e->state.removed<<" / reversed 0x"<<e->state.reversed;y+=ui::wrapped(masks.str(),x,y,w)+5;
                for(std::size_t qi=0;qi<std::min(std::size_t(3),e->queue.size());++qi){const auto& q=e->queue[qi];std::ostringstream item;item<<"0x"<<std::hex<<q.removed<<" / 0x"<<q.reversed<<" 代价 "<<std::dec<<q.cost;y+=ui::wrapped(item.str(),x,y,w,12)+3;}
                if(e->queue_size>3){label("上方为队首3项，高级详情最多显示 32 项",x,y);y+=27;}
            }
        }
        if(!lab.busy()&&lab.analysis()){
        const auto& executed=lab.game().actions();
        std::string sequence="已执行：";for(const auto& action:executed)sequence+=(action.kind==ActionKind::Reverse?"↔":"↑")+std::to_string(action.arrow_id)+" ";
        y+=ui::wrapped(sequence,x,y,w)+6;
        label("事件步骤 "+std::to_string(lab.cursor())+" · 解操作 "+std::to_string(lab.action_cursor()),x,y);y+=27;
        }
        if(!lab.busy()&&lab.analysis()){const auto& r=lab.analysis()->solve;
            y+=ui::wrapped(lab_result_summary(*lab.analysis(),lab.bound_source()),x,y,w,14,theme.accent)+10;
            if(r.used_topology&&r.status==SolveStatus::SOLVED)y+=ui::wrapped("已验证抽离顺序 · "+std::to_string(r.actions.size())+" 步",x,y,w)+6;
            if(!r.used_topology&&r.visited_nodes>0)y+=ui::wrapped("访问 "+std::to_string(r.visited_nodes)+" · 搜索队列峰值 "+std::to_string(r.peak_queue)+" · "+number(r.elapsed_ms,2)+" ms",x,y,w)+6;
            if(lab.analysis()->trace.truncated){label("事件记录已截断；求解结论与解操作保持完整",x,y);y+=26;}
        }else if(!lab.busy()){
            y+=ui::wrapped(lab_tab_==1?"点击下方生成抽离顺序，再播放或单步观察。":lab_search_supported(lab.bound_source())?"点击下方寻找解法，完成后可回放真实解构过程。":"当前空间超出状态搜索规模，请使用依赖分析或拓扑排序。",x,y,w,14)+10;
        }

    }
    if(lab_tab_>0&&!solution_playback_){
        title("步骤与伪代码",x,y);
        const char* topo[]={"Q ← 所有零入度节点","取出 u，加入执行序列","逐个减少后继 v 的入度","入度归零的 v 加入 Q"};
        const char* search[]={"deque ← 初始状态，代价为 0","弹出队首，检查是否完成","真实引擎验证抽离：代价 0 入队首","真实引擎验证反向：代价 1 入队尾","仅保留更低代价，记录前驱"};
        auto e=solution_playback_?nullptr:lab.event();int active=lab_tab_==1?(e&&e->kind==TraceKind::TopologyPop?1:0):(e&&e->kind==TraceKind::SearchRelax?(e->action?3:2):1);
        for(int i=0;i<(lab_tab_==1?4:5);++i){if(e&&i==active)ui::box({x,y-2,w,29},theme.hover,5);text(std::to_string(i+1)+"   "+(lab_tab_==1?topo[i]:search[i]),x+8,y,13,e&&i==active?theme.accent:theme.muted);y+=32;}
        y+=12;
    }
    if(lab_tab_>0){label("算法过程仅观察；解操作会同步到自由挑战",x,y);y+=30;}
    advanced_details(x,y,w);
    if(lab_tab_==0||(!lab.busy()&&lab.analysis())){y+=14;report(x,y,w);}
}
void SandboxWorkspace::edit_panel(float x,float& y,float w){
    title("自定义箭头",x,y);
    label("边长",x,y+8);
    if(ui::stepper({x+w-155,y,155,38},edit_size_,2,8)){
        if(editor_.level().arrows.empty()&&editor_.draft().empty()){editor_.resize({edit_size_,edit_size_,edit_size_});edit_y_=0;camera_=CameraController(editor_.level().dimensions);refresh_editor();}
        else{editor_resize_=true;confirm_=true;}
    }y+=52;
    label("当前高度 Z",x,y+8);ui::stepper({x+w-155,y,155,38},edit_y_,0,editor_.level().dimensions.y-1);y+=52;
    if(ui::button({x,y,w,44},"撤销 · 退格",Button::Secondary,!editor_.draft().empty()||!editor_.level().arrows.empty())){editor_.undo();refresh_editor();}y+=62;
    y+=ui::wrapped("左图操作：点击放头部，点高亮格延伸，再点尾端完成。右键单击箭头删除，拖动旋转。",x,y,w,14)+18;
    label("草稿 "+std::to_string(editor_.draft().size())+" 格 · 已完成 "+std::to_string(editor_.level().arrows.size())+" 支",x,y);y+=34;
    y+=ui::wrapped(editor_notice_,x,y,w,14,theme.accent);

}
bool SandboxWorkspace::draw(float dt,bool dark,float speed){
    ui::GlassScope glass_scope;
    if((notice_time_-=dt)<=0)message_.clear();
    if(auto result=editor_job_.poll()){
        if(result->solve&&result->solve->status==SolveStatus::SOLVED){
            LevelRecord r;r.level=editor_.level();r.config.dimensions=r.level.dimensions;r.generator_version="arrow-editor-v1";r.reference=result->solve->actions;r.reverse_target=result->solve->minimum_reversals.value_or(0);r.target_optimal=result->solve->minimum_reversals.has_value();
            try{if(!replay_solution(GameState(r.level),r.reference))throw std::runtime_error("验证状态已改变，请重新验证");SaveStore::write_level(design_path_,r);edited_record_=r;editor_notice_="设计已验证并保存，可试玩";}catch(const std::exception& e){editor_notice_=e.what();}
        }else if(!result->solve)editor_notice_="验证失败，请重试";
        else if(result->solve->status==SolveStatus::UNSOLVABLE)editor_notice_="当前设计无解，请调整箭头或出口";
        else editor_notice_="验证达到限制，尚未确定解法，请减少箭头后重试";
    }
    ui::blocked=confirm_;if(configuration_||editing_)session_.suspend();
    const bool waiting_hint=session_.hinting();
    session_.update(dt,speed);
    if(waiting_hint&&!session_.hinting()&&session_.challenge().hint_arrow())
        selected_=session_.challenge().hint_arrow();
    appearance_=std::min(1.0f,appearance_+dt*3);
    if(seen_epoch_!=session_.epoch()){bool first=seen_epoch_==0;seen_epoch_=session_.epoch();camera_=CameraController(session_.record().level.dimensions);selected_=hover_=0;graph_key_.clear();graph_positions_.clear();graph_pan_={};graph_zoom_=1;configuration_=first&&!session_.started();message_.clear();solution_playback_=false;if(!first)sync_parameters();scroll_=0;appearance_=0;}
    float width=float(display::width()),height=float(display::height());int layout_mode=editing_?3:configuration_?0:session_.analyzing()?2:1;
    if(layout_mode!=split_mode_||confirm_||!IsWindowFocused()){split_dragging_=split_armed_=false;split_mode_=layout_mode;}
    float target=workspace_layout_.boundary(width,layout_mode)/width;
    if(!split_dragging_)split_+=(target-split_)*(1-std::exp(-9*dt));
    float boundary=WorkspaceLayout::clamp_boundary(width,layout_mode,width*split_);
    Rectangle divider{boundary-7,76,14,height-76};bool split_hover=!confirm_&&CheckCollisionPointRec(display::mouse(),divider);
    if((split_hover||split_armed_)&&!confirm_&&IsWindowFocused()&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)&&!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)){split_dragging_=true;pointer_owner_=4;challenge_press_arrow_=0;ui::active_control.clear();}
    bool split_capture=split_dragging_;
    if(split_dragging_){workspace_layout_.drag(width,layout_mode,float(display::mouse_x()));boundary=workspace_layout_.boundary(width,layout_mode);split_=boundary/width;if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT))split_dragging_=false;}
    split_armed_=!confirm_&&split_hover&&!IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    ui::pointer_captured=split_capture;
    if(split_hover||split_capture)SetMouseCursor(MOUSE_CURSOR_RESIZE_EW);
    DrawRectangle(0,0,int(width),76,theme.panel);DrawLine(0,75,int(width),75,theme.border);
    if(ui::button({22,17,94,40},"← 首页",Button::Text)){if(editing_)close_editor();session_.suspend();return true;}
    text("UNWEAVE",137,18,20);text("SANDBOX",138,48,11,theme.muted);
    if(ui::icon_button({width-62,17,40,40},ui::Icon::Help,"查看场景操作")){notify("左键抽离 · 右键单击反向 · 右键拖动旋转 · 中键平移 · 滚轮缩放");}
    constexpr float outer=14, gutter=10;
    const Rectangle left{outer,90,boundary-gutter-outer,height-90-outer};
    const Rectangle right{boundary+gutter,left.y,width-boundary-gutter-outer,left.height};
    ui::glass_surface(left,theme.panel,22,false);
    ui::glass_surface(right,ui::mix(theme.panel,theme.hover,.18f),22,false);
    const float header_x=left.x+16, header_end=left.x+left.width-16;
    const auto d=editing_?editor_.level().dimensions:session_.record().level.dimensions;
    const auto size_text=std::to_string(d.x)+" × "+std::to_string(d.y)+" × "+std::to_string(d.z);
    const auto space_id="SPACE  "+std::to_string(session_.record().seed);
    const float size_width=ui_measure(size_text,14).x+28;
    const float id_width=ui_measure(space_id,14).x;
    const float meta_y=left.y+54;
    text(editing_?"箭头编辑":configuration_?"创造你的空间":session_.analyzing()?"空间映射":"自由挑战",header_x,left.y+9,26);
    ui::glass_surface({header_end-size_width,left.y+12,size_width,32},theme.hover,16,false);
    text(size_text,header_end-size_width+14,left.y+28-ui_font_size(14)*.5f,14,theme.accent);
    text(space_id,header_x,meta_y,14,theme.accent);
    const float separator=header_x+id_width+14;
    DrawLineEx({separator,meta_y+2},{separator,meta_y+17},1,theme.border);
    const float status_x=separator+14;
    Rectangle scene{left.x+5,left.y+86,left.width-10,height-98-(left.y+86)};
    ui::box({scene.x,scene.y-4,scene.width,scene.height+8},theme.panel,10);
    const Rectangle pause_area{boundary-110,scene.y+4,80,34};
    auto display_camera=camera_.camera();float aspect=scene.width/scene.height;if(aspect<1)display_camera.fovy=2*std::atan(std::tan(display_camera.fovy*DEG2RAD/2)/aspect)*RAD2DEG;
    if(!split_capture&&(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)||IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)))pointer_owner_=CheckCollisionPointRec(display::mouse(),scene)?1:2;
    bool over_pause=session_.analyzing()&&session_.challenge().paused()&&!configuration_&&!editing_&&CheckCollisionPointRec(display::mouse(),pause_area);
    bool scene_input=!over_pause&&ui::over(scene)&&!confirm_&&(pointer_owner_==0||pointer_owner_==1);
    camera_.update(scene_input);
    display_camera.position=camera_.camera().position;display_camera.target=camera_.camera().target;
    auto& visible=editing_?editor_preview_:session_.analyzing()?session_.lab().game():session_.challenge();
    if(selected_&&visible.state().arrow(selected_).removed)selected_=0;
    auto hits=scene_input?MousePicker::hits(SceneViewport::ray(display::mouse(),display_camera,scene),visible.state()):std::vector<int>{};if(!xray_||hits!=pick_hits_)pick_index_=0;
    pick_hits_=std::move(hits);
    if(xray_&&scene_input&&!seed_focus_&&!ui::keyboard_focus&&IsKeyPressed(KEY_TAB)&&!pick_hits_.empty())
        pick_index_=(pick_index_+1)%pick_hits_.size();
    hover_=pick_hits_.empty()?0:pick_hits_[pick_index_];
    editor_hover_.reset();
    if(editing_&&!confirm_&&!editor_job_.running()){
        if(IsKeyPressed(KEY_ENTER)&&editor_.finish())refresh_editor();
        if(IsKeyPressed(KEY_BACKSPACE)&&editor_.undo())refresh_editor();
        if(IsKeyPressed(KEY_PAGE_UP))edit_y_=std::min(d.y-1,edit_y_+1);
        if(IsKeyPressed(KEY_PAGE_DOWN))edit_y_=std::max(0,edit_y_-1);
        if(IsKeyPressed(KEY_F))camera_.reset();
        if(IsKeyPressed(KEY_X))xray_=!xray_;
        if(scene_input){
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT))editor_press_=display::mouse();
            if(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)){editor_right_press_=display::mouse();editor_right_dragged_=false;}
            if(Vector2Distance(editor_right_press_,display::mouse())>=5)editor_right_dragged_=true;
            if(IsMouseButtonReleased(MOUSE_BUTTON_RIGHT)&&pointer_owner_==1&&!editor_right_dragged_&&hover_){
                const auto& arrows=editor_.level().arrows;auto a=std::find_if(arrows.begin(),arrows.end(),[&](const auto& v){return v.id==hover_;});
                if(a!=arrows.end()){editor_.erase(a->path.front());refresh_editor();editor_notice_="箭头已删除";}
            }
            auto ray=SceneViewport::ray(display::mouse(),display_camera,scene);
            if(std::abs(ray.direction.y)>.0001f){float t=(edit_y_-ray.position.y)/ray.direction.y;if(t>0){auto hit=Vector3Add(ray.position,Vector3Scale(ray.direction,t));Point3D p{int(std::round(hit.x)),edit_y_,int(std::round(hit.z))};if(p.x>=0&&p.x<d.x&&p.z>=0&&p.z<d.z)editor_hover_=p;}}
            if(editor_hover_&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pointer_owner_==1&&Vector2Distance(editor_press_,display::mouse())<5)editor_point(*editor_hover_);
        }
    }
    if(editing_)reverse_click_.cancel();
    if(!editing_){
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){challenge_press_=display::mouse();challenge_press_arrow_=scene_input?hover_:0;}
        if(IsMouseButtonDown(MOUSE_BUTTON_RIGHT)||IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)||Vector2Distance(challenge_press_,display::mouse())>=5)challenge_press_arrow_=0;
        if(scene_input&&hover_&&hover_==challenge_press_arrow_&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pointer_owner_==1){
            selected_=hover_;selected_edge_.reset();body_step_=0;
            if(!configuration_&&!session_.analyzing()&&session_.started()&&!session_.generating()&&!session_.hinting()&&!session_.challenge().paused()&&!session_.challenge().busy())session_.challenge().request_extract(selected_);
        }
        if(IsMouseButtonReleased(MOUSE_BUTTON_LEFT))challenge_press_arrow_=0;
        bool can_reverse=scene_input&&pointer_owner_==1&&IsWindowFocused()&&!configuration_&&!session_.analyzing()&&session_.started()&&!session_.generating()&&!session_.hinting()&&!session_.challenge().paused()&&!session_.challenge().busy();
        int reverse_arrow=reverse_click_.update(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT),IsMouseButtonDown(MOUSE_BUTTON_RIGHT),IsMouseButtonReleased(MOUSE_BUTTON_RIGHT),can_reverse,display::mouse(),hover_,IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsMouseButtonDown(MOUSE_BUTTON_MIDDLE));
        if(reverse_arrow){selected_=reverse_arrow;if(session_.challenge().can_reverse(reverse_arrow))session_.challenge().reverse(reverse_arrow);
            else notify("当前箭头不可反向或次数已用完");}

    }
    if(!configuration_)seed_focus_=false;
    if(!editing_&&!confirm_&&!seed_focus_){for(int key=GetKeyPressed();key;key=GetKeyPressed()){
        if(key==KEY_F)camera_.reset();if(key==KEY_X)xray_=!xray_;
        if(key==KEY_ESCAPE&&!session_.generating()){if(configuration_){configuration_=false;session_.resume();scroll_=0;}else if(!session_.hinting()&&!session_.generating())session_.toggle_pause();}
        if(!session_.analyzing()&&!configuration_&&session_.started()&&!session_.generating()&&!session_.hinting()&&!session_.challenge().paused()&&!session_.challenge().busy()){
            if(key==KEY_SPACE&&selected_)session_.challenge().request_extract(selected_);
            if(key==KEY_R&&session_.challenge().can_reverse(selected_))session_.challenge().reverse(selected_);
            if(key==KEY_H)session_.request_hint();if(key==KEY_Z&&(IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL))&&session_.challenge().can_undo())session_.challenge().undo();
        }
    }}else if(seed_focus_&&!confirm_){if(IsKeyPressed(KEY_BACKSPACE)&&!seed_.empty())seed_.pop_back();if(IsKeyPressed(KEY_ENTER))seed_focus_=false;for(int c=GetCharPressed();c;c=GetCharPressed())if(c>='0'&&c<='9'&&seed_.size()<10)seed_+=char(c);}
    int visual_focus=hover_?hover_:session_.analyzing()&&CheckCollisionPointRec(display::mouse(),graph_area_)&&graph_hover_?graph_hover_:selected_;
    if(!visual_focus&&session_.analyzing()&&!solution_playback_&&!configuration_&&!editing_){auto event=session_.lab().event();if(event&&event->arrow_id>0)visual_focus=event->arrow_id;}

    viewport_.draw(renderer_,visible,display_camera,scene,visual_focus,xray_,dark,false,editing_?std::function<void()>([&]{
        const Color cx{210,102,108,255},cy{104,137,219,255},cz{65,158,129,255};Vector3 o{-.55f,-.55f,-.55f};
        DrawLine3D(o,{float(d.x)-.2f,o.y,o.z},cx);DrawLine3D(o,{o.x,float(d.y)-.2f,o.z},cy);DrawLine3D(o,{o.x,o.y,float(d.z)-.2f},cz);
        for(int i=0;i<=d.x;++i)DrawLine3D({i-.5f,float(edit_y_),-.5f},{i-.5f,float(edit_y_),d.z-.5f},Fade(theme.accent,.30f));
        for(int i=0;i<=d.z;++i)DrawLine3D({-.5f,float(edit_y_),i-.5f},{d.x-.5f,float(edit_y_),i-.5f},Fade(theme.accent,.30f));
        if(!editor_.draft().empty()){
            auto tail=editor_.draft().back();
            constexpr Point3D offsets[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
            for(auto delta:offsets){
                Point3D p{tail.x+delta.x,tail.y+delta.y,tail.z+delta.z};
                if(editor_.can_place(p))DrawCubeWiresV(world(p),{.82f,.82f,.82f},Fade(theme.accent,.7f));
            }
        }
        if(!editor_.draft().empty())DrawSphere(world(editor_.draft().front()),.13f,theme.accent);
        if(editor_hover_)DrawCubeWiresV(world(*editor_hover_),{.96f,.96f,.96f},editor_.can_place(*editor_hover_)?theme.accent:ui::danger_ink());
    }):std::function<void()>{},int(width-WorkspaceLayout::minimum_panel(0)),layout_mode==1);
    if(editing_){
        display::scissor(int(scene.x),int(scene.y),int(scene.width),int(scene.height));
        auto annotation=[&](Vector3 v,const std::string& s,Color c,int size){auto p=GetWorldToScreenEx(v,display_camera,int(scene.width),int(scene.height));ui::text(s,scene.x+p.x+4,scene.y+p.y+3,size,c);};
        const Color colors[]={{210,102,108,255},{104,137,219,255},{65,158,129,255}};
        annotation({float(d.x)-.1f,-.55f,-.55f},"X",colors[0],18);annotation({-.55f,float(d.y)-.1f,-.55f},"Z",colors[1],18);annotation({-.55f,-.55f,float(d.z)-.1f},"Y",colors[2],18);
        for(int i=0;i<d.x;++i)annotation({float(i),-.55f,-.55f},std::to_string(i),colors[0],11);
        for(int i=1;i<d.y;++i)annotation({-.55f,float(i),-.55f},std::to_string(i),colors[1],11);
        for(int i=1;i<d.z;++i)annotation({-.55f,-.55f,float(i)},std::to_string(i),colors[2],11);
        EndScissorMode();ui::badge({scene.x+8,scene.y+8,180,30},"当前编辑层 Z = "+std::to_string(edit_y_));
        if(editor_hover_){auto shown=EditorCoordinates::display(*editor_hover_);ui::label("坐标 ("+std::to_string(shown.x)+", "+std::to_string(shown.y)+", "+std::to_string(shown.z)+")",scene.x+8,scene.y+46);}
    }

    if(appearance_<1)DrawRectangleRec(scene,Fade(theme.background,(1-appearance_)*.8f));
    if(session_.analyzing()&&!configuration_&&!editing_&&session_.challenge().paused()){
        ui::badge({30,pause_area.y,90,34},"已暂停");
        if(ui::button(pause_area,"继续"))session_.toggle_pause();
    }
    const float dock_width=(editing_?8:4)*52.f+4;
    const float dock_x=left.x+left.width-12-dock_width;
    ui::glass_surface({dock_x,height-80,dock_width,56},ui::mix(theme.panel,theme.hover,.52f),28);
    auto tool=[&](int index){return Rectangle{dock_x+8+52*index,height-72,40,40};};
    if(ui::dock_icon(tool(0),ui::Icon::Camera,"恢复默认视角"))camera_.reset();
    if(ui::dock_icon(tool(1),ui::Icon::Xray,"空间透视",true,"scene-xray",xray_))xray_=!xray_;
    if(editing_){
        bool ready=!confirm_&&!editor_job_.running();ui::blocked=!ready;
        if(ui::dock_icon(tool(2),ui::Icon::Next,"完成箭头",editor_.draft().size()>=2)){editor_.finish();refresh_editor();}
        if(ui::dock_icon(tool(3),ui::Icon::Analyze,"验证并保存设计",editor_.draft().empty()&&!editor_.level().arrows.empty())){verify_editor();editor_notice_="正在使用真实引擎验证";}
        if(ui::dock_icon(tool(4),ui::Icon::Play,"试玩设计",edited_record_.has_value()))play_design();
        if(ui::dock_icon(tool(5),ui::Icon::Copy,"读取已保存的设计")){try{auto r=SaveStore::read_level(design_path_);if(!editor_.level().arrows.empty()||!editor_.draft().empty())editor_notice_="请先清空草稿，再读取设计";else{editor_.load(r.level);edit_size_=r.level.dimensions.x;edit_y_=0;camera_=CameraController(r.level.dimensions);refresh_editor();editor_notice_="已读取设计";}}catch(const std::exception& e){editor_notice_=e.what();}}
        if(ui::dock_icon(tool(6),ui::Icon::Reset,"清空编辑草稿")){editor_clear_=true;confirm_=true;}
        ui::blocked=confirm_;
        if(ui::dock_icon(tool(7),ui::Icon::Previous,"返回原空间"))close_editor();
    }else if(ui::dock_icon(tool(2),ui::Icon::Copy,"复制当前空间种子"))SetClipboardText(std::to_string(session_.record().seed).c_str());
    if(!editing_)ui::dock_icon(tool(3),ui::Icon::Help,"左键抽离 · 右键单击反向 · 右键拖动旋转 · 中键平移 · 滚轮缩放");
    float x=right.x+14,w=right.width-28;
    bool can_switch=!editing_&&!session_.generating()&&!session_.challenge().busy()&&!session_.hinting();
    ui::blocked=!can_switch||confirm_;
    ui::glass_surface({x,100,w,46},ui::mix(theme.background,theme.hover,.18f),15,false);
    if(ui::segment({x+4,104,(w-12)/2,38},"自由挑战",!session_.analyzing())){session_.enter_challenge();configuration_=false;scroll_=0;}
    if(ui::segment({x+(w+4)/2,104,(w-12)/2,38},"算法实验室",session_.analyzing())){if(session_.enter_analysis()){configuration_=false;scroll_=0;}else notify("请等待当前操作或分析完成");}
    bool lab_panel=session_.analyzing()&&!configuration_&&!editing_;
    bool challenge_panel=!editing_&&!configuration_&&!session_.analyzing()&&!session_.challenge().complete();
    if(challenge_panel)scroll_=0;
    const bool lab_actions=lab_panel&&lab_tab_!=0;
    ui::blocked=confirm_;Rectangle body{x,156,w,height-(lab_actions?314:challenge_panel?427:254)};
    graph_wheel_=false;
    ui::input_clip=body;display::scissor(int(body.x-4),int(body.y),int(body.width+8),int(body.height));float y=body.y-scroll_;
    if(editing_){ui::blocked=confirm_||editor_job_.running();edit_panel(x,y,w);ui::blocked=confirm_;}else if(configuration_){ui::blocked=confirm_||session_.generating();configuration(x,y,w);ui::blocked=confirm_;}else if(session_.analyzing())laboratory(x,y,w,body.height);else challenge(x,y,w);
    content_height_=y-(body.y-scroll_)+12;EndScissorMode();ui::input_clip={0,0,width,height};
    if(ui::over(body)&&!graph_wheel_)scroll_-=GetMouseWheelMove()*36;
    scroll_=std::clamp(scroll_,0.0f,std::max(0.0f,content_height_-body.height));
    if(challenge_panel){
        float action_y=height-261;
        DrawLineEx({x,action_y-10},{x+w,action_y-10},1,theme.border);
        challenge_actions(x,action_y,w);
    }
    if(content_height_>body.height){float thumb=std::max(24.0f,body.height*body.height/content_height_);ui::box({x+w+6,body.y+(body.height-thumb)*scroll_/std::max(1.0f,content_height_-body.height),3,thumb},theme.border,2);}
    if(lab_actions){
        ui::blocked=confirm_||session_.challenge().paused();
        auto& lab=session_.lab();float by=height-134,aw=std::clamp(w*.26f,148.0f,190.0f);
        DrawLineEx({x,by-10},{x+w,by-10},1,theme.border);
        bool search_supported=lab_tab_!=2||lab_search_supported(lab.bound_source());
        const char* action=lab_tab_==1?"生成抽离顺序":"寻找解法";
        if(ui::action_button({x,by,aw,48},ui::Icon::Analyze,lab.busy()?"计算中…":action,search_supported&&!lab.busy()&&!lab.seeking()&&!lab.game().busy())){
            solution_playback_=false;
            if(lab_tab_==1)lab.analyze_topology();else lab.analyze(true);
        }
        ui::tooltip({x,by,aw,48},"lab-run-purpose",lab_tab_==2&&!search_supported?lab_search_limit(lab.bound_source()):lab_tab_==1?"生成无需反向的抽离顺序并验证":"计算不改变进度；回放解操作会同步抽离、反向和资源消耗");
        if(lab.analysis()&&!lab.busy()&&(!lab.analysis()->trace.events.empty()||!lab.analysis()->solve.actions.empty())){
            float px=x+aw+12,mw=std::clamp(w*.21f,130.0f,150.0f);
            if(ui::button({px,by+4,mw,40},solution_playback_?"解操作 · 同步":"算法过程",Button::Secondary,!lab.seeking()&&!lab.analysis()->solve.actions.empty()&&!lab.analysis()->trace.events.empty())){solution_playback_=!solution_playback_;lab.pause();}
            px+=mw+12;ui::box({px-4,by,w-(px-x)+8,48},theme.background,8);
            bool available=lab.analysis().has_value()&&!lab.busy()&&!lab.seeking()&&!lab.game().busy();
            auto current=solution_playback_?lab.action_cursor():lab.cursor();
            std::size_t total=lab.analysis()?(solution_playback_?lab.analysis()->solve.actions.size():lab.analysis()->trace.events.size()):0;
            if(ui::icon_button({px,by+4,40,40},ui::Icon::Previous,"上一步",available&&current>0&&!(solution_playback_&&lab.shared_session()))){lab.pause();lab.seek(current-1,solution_playback_);}px+=46;
            if(ui::icon_button({px,by+4,40,40},lab.playing()?ui::Icon::Pause:ui::Icon::Play,lab.playing()?"暂停回放":"播放回放",lab.analysis().has_value()&&!lab.busy()&&!lab.seeking()&&(lab.playing()||current<total),"lab-play",lab.playing())){if(lab.playing())lab.pause();else if(solution_playback_)lab.play_solution();else lab.play_events();}px+=46;
            if(ui::icon_button({px,by+4,40,40},ui::Icon::Next,"下一步",available&&current<total)){lab.pause();if(solution_playback_)lab.step_solution();else lab.step_event();}px+=46;
            if(ui::icon_button({px,by+4,40,40},ui::Icon::Reset,"清除分析结果 · 保留当前空间进度",available))lab.reset();
        }else{ui::wrapped(lab.busy()?"正在计算，尚未执行解操作…":!search_supported?"超出搜索规模 · 可使用拓扑排序":lab_tab_==1?"只抽离，不反向":"考虑反向，寻找最少次数",x+aw+16,by+8,w-aw-16,13,theme.muted);}

    }
    DrawLineEx({x,height-86},{x+w,height-86},1,theme.border);
    ui::blocked=confirm_;
    bool busy=session_.generating()||session_.hinting()||session_.lab().busy()||session_.challenge().busy();
    if(editing_){}
    else if(configuration_){
        if(ui::action_button({x,height-75,w,50},ui::Icon::Shuffle,session_.generating()?"取消创建":session_.status()==SpaceStatus::Failed?"按当前设置重试":"创建空间",!session_.lab().busy()&&!session_.challenge().busy())){
            if(session_.generating())session_.cancel_generation();else{if(session_.started()&&!session_.challenge().complete()){reset_confirmation_=false;confirm_=true;}else start_generation();}
        }
    }else{
        if(session_.analyzing()){
            if(ui::button({x,height-70,(w-10)/2,42},"空间配置",Button::Secondary,!busy)){configuration_=true;scroll_=0;}
            if(ui::button({x+(w+10)/2,height-70,(w-10)/2,42},"返回挑战",Button::Primary,can_switch)){session_.enter_challenge();scroll_=0;}
        }else{
            float bw=(w-16)/3;
            if(ui::button({x,height-70,bw,42},"配置",Button::Secondary,!busy)){configuration_=true;scroll_=0;}
            if(ui::button({x+bw+8,height-70,bw,42},"重新生成",Button::Secondary,!busy&&!session_.hinting())){seed_=std::to_string(std::random_device{}());reset_confirmation_=false;if(session_.started()&&!session_.challenge().complete())confirm_=true;else start_generation();}
            if(ui::button({x+2*(bw+8),height-70,bw,42},"分析空间",Button::Primary,can_switch)){if(session_.enter_analysis())scroll_=0;else notify("请等待当前操作或分析完成");}
        }
    }
    ui::blocked=false;
    auto status_text=message_.empty()?session_.message():message_;
    if(xray_&&pick_hits_.size()>1)status_text="箭头 · "+std::to_string(pick_index_+1)+" / "+std::to_string(pick_hits_.size());
    const float available=header_end-status_x;
    ui::label(ui::ellipsis(status_text,available,14),status_x,meta_y);
    if(ui_measure(status_text,14).x>available)
        ui::tooltip({status_x,meta_y,available,21},"space-status",status_text);
    float grip=ui::ease("workspace-divider",split_hover||split_capture?1.0f:0.0f);

    ui::box({boundary-3,left.y+left.height*.5f-24,6,48},ui::mix(theme.border,theme.accent,grip),4);
    if(confirm_){
        DrawRectangle(0,0,int(width),int(height),Fade(BLACK,.38f));Rectangle dialog{width/2-240,height/2-110,480,220};ui::box(dialog,theme.panel,16);text(editor_resize_?"修改边长并清空设计？":editor_clear_?"清空当前设计？":reset_confirmation_?"重置当前挑战？":"替换当前空间？",dialog.x+26,dialog.y+26,26);ui::wrapped(editor_resize_||editor_clear_?"当前箭头和草稿将被清空，取消可保留。":reset_confirmation_?"操作历史与资源将恢复为初始状态。":"未完成的挑战将被替换，取消可保留当前进度。",dialog.x+26,dialog.y+75,dialog.width-52);
        if(ui::button({dialog.x+26,dialog.y+140,198,44},"取消")){confirm_=false;editor_apply_=false;editor_resize_=editor_clear_=false;edit_size_=editor_.level().dimensions.x;}
        if(ui::button({dialog.x+240,dialog.y+140,214,44},editor_resize_||editor_clear_?"确认清空":editor_apply_?"确认试玩":reset_confirmation_?"确认重置":"确认生成",Button::Danger)){if(editor_resize_||editor_clear_){if(editor_resize_)editor_.resize({edit_size_,edit_size_,edit_size_});else editor_.clear();edit_y_=0;camera_=CameraController(editor_.level().dimensions);refresh_editor();editor_resize_=editor_clear_=confirm_=false;}else if(editor_apply_){session_.use_design(*edited_record_);editing_=false;configuration_=false;session_.start();editor_apply_=confirm_=false;}else if(reset_confirmation_){session_.restart();confirm_=reset_confirmation_=false;}else start_generation();}
    }
    if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))pointer_owner_=0;
    return false;
}
}
