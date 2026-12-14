#include "rendering/sandbox_workspace.h"
#include "rendering/editor_coordinates.h"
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
bool tool_action(Rectangle r,ui::Icon icon,const std::string& name,const std::string& shortcut,bool enabled=true){
    bool hit=ui::button(r,"",Button::Secondary,enabled,"challenge:"+name);
    Color ink=enabled?theme.ink:theme.muted;
    ui::draw_icon(icon,{r.x+23,r.y+r.height/2},ink,18);
    text(name,r.x+44,r.y+(r.height-ui_font_size(16))/2,16,ink);
    if(!shortcut.empty()){
        float sw=ui_measure(shortcut,12).x+14;
        ui::box({r.x+r.width-sw-12,r.y+(r.height-25)/2,sw,25},Fade(theme.border,.32f),6);
        text(shortcut,r.x+r.width-sw-5,r.y+(r.height-ui_font_size(12))/2,12,theme.muted);
    }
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
        if(special_.reverse_count>std::size_t(special_.reverse_budget)){message_="反向预算不能少于反向箭头数量";return false;}
        bool ok=session_.generate(config_,special_,std::uint32_t(n));if(ok){message_.clear();confirm_=false;}return ok;
    }catch(...){message_="请输入 0 至 4294967295 的整数种子";return false;}
}
void SandboxWorkspace::configuration(float x,float& y,float w){
    if(ui::button({x,y,w,40},"自定义箭头编辑",Button::Secondary,!session_.generating()&&!session_.lab().busy()))open_editor();y+=50;
    label("01 / CREATE",x,y);y+=27;title("创造你的空间",x,y);
    auto status=session_.status();
    const char* status_text=status==SpaceStatus::Generating?"正在挑选适合你的空间…":status==SpaceStatus::Failed?"暂未找到合适空间 · 原空间已保留":status==SpaceStatus::Verified?"当前空间 · 已验证可解":status==SpaceStatus::Cancelled?"已取消 · 继续原空间":"示例空间 · 调整参数后生成";
    ui::badge({x,y,w,34},status_text,status==SpaceStatus::Verified);y+=49;
    if(status==SpaceStatus::Failed){y+=ui::wrapped(session_.message(),x,y,w,14,theme.muted)+16;}
    const char* presets[]={"轻盈","交织","迷阵","混沌"};ui::box({x-4,y-4,w+8,104},theme.background,8);
    for(int i=0;i<4;++i){Rectangle r{x+(i%2)*(w+10)/2,y+(i/2)*52,(w-10)/2,42};
        bool selected=config_.dimensions==Point3D{3+i,3+i,3+i}&&std::abs(config_.target_fill-(i?0.45+0.025*i:0.2))<.001;
        if(ui::segment(r,std::string(presets[i])+" · "+std::to_string(3+i)+"³",selected)){
        config_.dimensions={3+i,3+i,3+i};config_.target_fill=i?0.45+0.025*i:0.2;config_.min_length=i?6:2;config_.max_length=i?14:4;config_.turn_probability=.75;
        special_.reverse_count=i?1:0;special_.lock_count=i>1?1:0;special_.symbiosis_pairs=i>1?1:0;special_.restricted_exits=i>1;
    }}y+=114;
    text("空间尺寸",x,y,18);ui::toggle({x+w-44,y-2,44,24},locked_dimensions_);label("等比",x+w-86,y+2);y+=36;
    int* dimensions[]={&config_.dimensions.x,&config_.dimensions.y,&config_.dimensions.z};const char* axes[]={"宽 X","高 Y","深 Z"};
    for(int i=0;i<3;++i){label(axes[i],x,y+9);if(ui::stepper({x+w-155,y,155,34},*dimensions[i],2,8)&&locked_dimensions_){int v=*dimensions[i];config_.dimensions={v,v,v};}y+=43;}
    label("目标填充率",x,y);text(number(config_.target_fill*100,0)+"%",x+w-55,y,17,theme.accent);y+=25;
    float fill=float(config_.target_fill);ui::slider({x,y,w,28},fill,.05f,.85f,"fill");config_.target_fill=fill;y+=34;
    y+=ui::wrapped("越满越难排布，建议先从 20%–50% 开始",x,y,w,12)+12;
    label("转折倾向",x,y);text(number(config_.turn_probability*100,0)+"%",x+w-55,y,17,theme.accent);y+=25;
    float turn=float(config_.turn_probability);ui::slider({x,y,w,28},turn,0,1,"turn");config_.turn_probability=turn;y+=40;
    if(ui::button({x,y,w,38},advanced_?"− 高级配置":"+ 高级配置",Button::Text)){advanced_=!advanced_;}y+=48;
    float fold=ui::ease("sandbox-advanced-fold",advanced_?1.0f:0.0f);
    if(fold>.005f){
        float start=y,full=287+(special_.reverse_count?43:0)+(special_.lock_count?43:0)+(special_.symbiosis_pairs?43:0);
        auto parent=ui::input_clip;auto clip=GetCollisionRec(parent,{x,y,w,full*fold});ui::input_clip=clip;
        display::scissor(int(clip.x),int(clip.y),std::max(1,int(clip.width)),std::max(1,int(clip.height)));
        int low=int(config_.min_length),high=int(config_.max_length);
        label("最短箭头长度",x,y+8);ui::stepper({x+w-155,y,155,34},low,2,18);config_.min_length=low;config_.max_length=std::max(config_.min_length,config_.max_length);y+=43;
        high=int(config_.max_length);label("最长箭头长度",x,y+8);ui::stepper({x+w-155,y,155,34},high,low,18);config_.max_length=high;y+=50;
        auto mechanism=[&](const char* name,std::size_t& count,int maximum){bool on=count>0;label(name,x,y+6);if(ui::toggle({x+w-44,y,44,24},on))count=on?1:0;y+=34;if(on){int n=int(count);if(ui::stepper({x+w-155,y,155,34},n,1,maximum))count=n;label("数量",x,y+8);y+=43;}};
        mechanism("反向箭头",special_.reverse_count,4);mechanism("条件锁定",special_.lock_count,8);mechanism("共生箭头组",special_.symbiosis_pairs,4);
        label("限制出口",x,y+4);ui::toggle({x+w-44,y,44,24},special_.restricted_exits);y+=42;
        label("反向预算",x,y+8);ui::stepper({x+w-155,y,155,34},special_.reverse_budget,0,10);y+=50;
        y=start+(y-start)*fold;EndScissorMode();ui::input_clip=parent;
        display::scissor(int(parent.x),int(parent.y),int(parent.width),int(parent.height));
    }
    label("随机种子",x,y);y+=25;Rectangle field{x,y,w-122,44};ui::box(field,theme.background);ui::outline(field,seed_focus_?theme.accent:theme.border);text(seed_,x+12,y+10);
    if(ui::over(field)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))seed_focus_=true;
    else if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT))seed_focus_=false;
    if(ui::icon_button({x+w-112,y+2,40,40},ui::Icon::Shuffle,"刷新随机种子")){seed_=std::to_string(std::random_device{}());seed_focus_=false;}
    if(ui::icon_button({x+w-48,y+2,40,40},ui::Icon::Copy,"复制配置种子"))SetClipboardText(seed_.c_str());y+=56;
    y+=ui::wrapped("自动挑选可解空间；必要时更新种子，成功后可复制实际种子",x,y,w,12)+12;
}
void SandboxWorkspace::report(float x,float& y,float w){
    auto m=DifficultyEvaluator::evaluate(session_.analyzing()?session_.lab().source_state():GameState(session_.record().level));
    title("解构报告",x,y);label(session_.analyzing()?"分析快照指标":"原始空间指标",x,y);y+=28;row("空间填充率",number(m.fill_ratio*100)+"%",x,y,w);row("平均长度 / 转折",number(m.average_length)+" / "+number(m.average_turns),x,y,w);
    row("依赖边",std::to_string(m.dependency_edges),x,y,w);row("当前可抽离",number(m.initially_removable_ratio*100)+"%",x,y,w);
    if(session_.analyzing()&&session_.lab().analysis()){
        const auto& s=session_.lab().analysis()->solve;
        text(s.status==SolveStatus::SOLVED?"已验证可解":s.status==SolveStatus::UNSOLVABLE?(session_.lab().analysis()->topology_only?"固定方向无法解构，可尝试状态搜索":"当前预算内无解"):"搜索达到限制 · 结论未知",x,y,18,theme.accent);y+=35;
        if(!s.used_topology){row("访问 / 展开",std::to_string(s.visited_nodes)+" / "+std::to_string(s.expanded_nodes),x,y,w);row("搜索队列峰值",std::to_string(s.peak_queue),x,y,w);}
        else row("已验证解操作",std::to_string(s.actions.size()),x,y,w);
        row("耗时",number(s.elapsed_ms,2)+" ms",x,y,w);
        if(s.minimum_reversals)row("最少反向",std::to_string(*s.minimum_reversals),x,y,w);
    }
}
void SandboxWorkspace::challenge(float x,float& y,float w){
    auto& g=session_.challenge();const auto& state=g.state();auto total=state.arrows().size();auto removed=std::count_if(state.arrows().begin(),state.arrows().end(),[](auto s){return s.removed;});
    label(g.complete()?"04 / COMPLETE":"02 / PLAY",x+w-130,y+10);title(g.complete()?"空间已解构":"自由挑战",x,y);
    float progress=ui::ease("sandbox-progress",float(removed)/std::max(std::size_t(1),total));
    card({x,y,w,90});
    Vector2 center{x+57,y+45};DrawRing(center,29,34,0,360,80,ui::mix(theme.border,theme.panel,.5f));
    if(progress>.001f)DrawRing(center,29,34,-90,-90+360*progress,80,theme.accent);
    auto percent=std::to_string(int(progress*100+.5f))+"%";text(percent,center.x-ui_measure(percent,17).x/2,center.y-ui_font_size(17)/2,17,theme.accent);
    label("解构进度",x+112,y+6);
    text(std::to_string(removed)+" / "+std::to_string(total),x+112,y+28,26);
    text("剩余 "+std::to_string(total-removed)+" 根",x+112,y+66,12,theme.muted);
    y+=102;
    const char* resources[]={"反向","提示","撤销"};int counts[]={state.reverse_remaining(),state.hint_remaining(),state.undo_remaining()};
    for(int i=0;i<3;++i){float cw=(w-16)/3,rx=x+i*(cw+8);ui::glass_surface({rx,y,cw,56},ui::mix(theme.background,theme.panel,.4f),12,false);label(resources[i],rx+13,y+4);text(std::to_string(counts[i]),rx+13,y+26,20,counts[i]?theme.ink:theme.muted);}y+=68;
    if(g.complete()){
        row("星级",std::to_string(g.stars())+" / 3",x,y,w);row("用时",number(g.elapsed(),0)+" 秒",x,y,w);row("失误 / 提示 / 撤销",std::to_string(g.mistakes())+" / "+std::to_string(g.hints_used())+" / "+std::to_string(g.undos_used()),x,y,w);if(ui::button({x,y,w,38},"重新挑战")){session_.restart();}y+=50;report(x,y,w);return;
    }
    text("当前选中",x,y,16);y+=31;
    if(selected_&&!state.arrow(selected_).removed){
        const auto& defs=state.level().arrows;const auto a=std::find_if(defs.begin(),defs.end(),[&](const auto& a){return a.id==selected_;});
        card({x,y,w,111});DrawCircleV({x+23,y+27},6,VisualStyle::identity(selected_));text("箭头 "+std::to_string(selected_),x+40,y+12,20);label(std::to_string(a->path.size())+" 单元 · "+(a->reversible?"可反向":"固定方向")+(a->symbiosis_group?" · 共生组":""),x+18,y+44);ui::wrapped(reason(MovementEngine::simulate(state,selected_)),x+18,y+73,w-36,14,theme.accent);y+=127;
    }else{
        ui::glass_surface({x,y,w,58},ui::mix(theme.panel,theme.hover,.25f),14,false);
        ui::draw_icon(ui::Icon::Help,{x+24,y+25},theme.accent,18);
        ui::wrapped("左键点击左侧箭头即可抽离，选中后也可按空格",x+45,y+7,w-62,14,theme.muted);y+=70;
    }
    text("操作记录",x,y,18);y+=30;auto actions=g.snapshot().actions;
    if(actions.empty()){label("尚无成功操作",x,y);y+=27;}
    for(std::size_t i=actions.size()>5?actions.size()-5:0;i<actions.size();++i){label(std::to_string(i+1)+"   "+(actions[i].kind==ActionKind::Reverse?"反向":"抽离")+" · 箭头 "+std::to_string(actions[i].arrow_id),x,y);y+=27;}
    text(session_.hinting()?"正在计算真实提示…":g.message(),x,y,14,theme.accent);y+=36;
}
void SandboxWorkspace::challenge_actions(float x,float y,float w){
    auto& g=session_.challenge();const auto& state=g.state();
    bool ready=session_.started()&&!g.paused()&&!g.busy()&&!session_.generating()&&!session_.hinting();
    if(!session_.started()){if(ui::action_button({x,y,w,48},ui::Icon::Play,"开始自由挑战"))session_.start();y+=55;}
    else{
        if(ui::action_button({x,y,w,48},ui::Icon::Next,"抽离选中 / 空格",ready&&selected_>0))g.request_extract(selected_);y+=60;
        if(tool_action({x,y,(w-10)/2,44},ui::Icon::Shuffle,"反向","R",ready&&selected_>0))g.reverse(selected_);
        if(tool_action({x+(w+10)/2,y,(w-10)/2,44},ui::Icon::Help,"提示","H",ready&&state.hint_remaining()>0))session_.request_hint();y+=54;
        if(tool_action({x,y,(w-10)/2,44},ui::Icon::Previous,"撤销","",ready&&state.undo_remaining()>0))g.undo();
        if(tool_action({x+(w+10)/2,y,(w-10)/2,44},g.paused()?ui::Icon::Play:ui::Icon::Pause,g.paused()?"继续":"暂停","",!g.busy()))session_.toggle_pause();y+=58;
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
    if(hover){graph_zoom_=std::clamp(graph_zoom_*std::exp(GetMouseWheelMove()*.10f),.2f,2.5f);}
    if(pointer_owner_==3&&IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))graph_pan_=Vector2Add(graph_pan_,display::mouse_delta());
    float world_w=std::max(area.width-64,layout_.layers*125.0f),world_h=std::max(area.height-85,layout_.rows*76.0f);
    float fit_zoom=std::min({1.0f,(area.width-64)/world_w,(area.height-85)/world_h});
    if(changed&&graph_positions_.empty())graph_zoom_=fit_zoom;
    if(ui::icon_button(fit,ui::Icon::Fit,"适配依赖图")){graph_zoom_=fit_zoom;graph_pan_={};}
    text("依赖结构",area.x+14,area.y+13,14);
    text(std::to_string(graph_->ids().size())+" 节点 · "+std::to_string(graph_->edges().size())+" 边",area.x+14,area.y+39,12,theme.muted);
    DrawLineEx({area.x+1,area.y+65},{area.x+area.width-1,area.y+65},1,theme.border);
    Rectangle plot{area.x+2,area.y+66,area.width-4,area.height-68};
    Rectangle clip=GetCollisionRec(plot,ui::input_clip);display::scissor(int(clip.x),int(clip.y),std::max(1,int(clip.width)),std::max(1,int(clip.height)));
    for(float xx=area.x+14;xx<area.x+area.width;xx+=22)for(float yy=area.y+78;yy<area.y+area.height;yy+=22)DrawCircle(int(xx),int(yy),.7f,Fade(theme.border,.7f));
    if(graph_){const auto& ids=graph_->ids();int n=int(ids.size());std::vector<int> column_sizes(layout_.layers);for(auto p:layout_.nodes)++column_sizes[p.layer];
        std::vector<Vector2> positions;
        for(const auto& node:layout_.nodes){Vector2 target{(node.layer+.5f)/layout_.layers,(node.row+.5f)/column_sizes[node.layer]};auto it=graph_positions_.find(node.id);if(it==graph_positions_.end())it=graph_positions_.emplace(node.id,target).first;
            it->second=Vector2Lerp(it->second,target,1-std::exp(-10*ui::delta));positions.push_back({plot.x+plot.width/2+(it->second.x-.5f)*(area.width-70)*(graph_zoom_/std::max(.01f,fit_zoom))+graph_pan_.x,plot.y+plot.height/2+(it->second.y-.5f)*world_h*graph_zoom_+graph_pan_.y});}
        auto index=[&](int id){return int(std::find(ids.begin(),ids.end(),id)-ids.begin());};
        float radius=std::clamp(22*std::sqrt(graph_zoom_),layout_.rows<=6?18.0f:7.0f,26.0f);bool node_hit=false;
        for(int i=0;i<n;++i)if(hover&&CheckCollisionPointRec(display::mouse(),plot)&&CheckCollisionPointCircle(display::mouse(),positions[i],radius+5)){node_hit=true;graph_hover_=ids[i];if(IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pointer_owner_==3){selected_=ids[i];selected_edge_.reset();body_step_=0;}}
        int focus=graph_hover_?graph_hover_:hover_?hover_:selected_;
        const auto event=lab.event();if(!focus&&lab.playing()&&event&&event->arrow_id>0)focus=event->arrow_id;
        auto point_on=[](Vector2 a,Vector2 b,Vector2 c,Vector2 d,float t){float u=1-t;return Vector2Add(Vector2Add(Vector2Scale(a,u*u*u),Vector2Scale(b,3*u*u*t)),Vector2Add(Vector2Scale(c,3*u*t*t),Vector2Scale(d,t*t*t)));};
        float closest=7;std::optional<DependencyEdge> edge_hit;
        for(const auto& e:graph_->edges()){
            auto a=positions[index(e.prerequisite)],d=positions[index(e.dependent)];bool same=layout_.nodes[index(e.prerequisite)].layer==layout_.nodes[index(e.dependent)].layer;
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
            std::string id=std::to_string(ids[i]);int font=graph_zoom_<.7f?12:16;text(id,p.x-ui_measure(id.c_str(),font).x/2,p.y-ui_font_size(font)/2,font,{37,44,64,255});
            if(layout_.nodes[i].cyclic&&!ready_nodes_.count(ids[i]))text("↻",p.x+radius-4,p.y-radius-12,12,ring);
            if(graph_->groups()[i].size()>1)text("共生",p.x-20,p.y+radius+6,12,theme.muted);
        }
    }
    EndScissorMode();display::scissor(int(ui::input_clip.x),int(ui::input_clip.y),int(ui::input_clip.width),int(ui::input_clip.height));
}
void SandboxWorkspace::advanced_details(float x,float& y,float w){
    if(ui::button({x,y,w,34},details_?"− 数据结构高级详情":"+ 数据结构高级详情",Button::Text))details_=!details_;y+=44;if(!details_)return;
    const char* tabs[]={"坐标 / deque","占用数组","邻接表"};for(int i=0;i<3;++i)if(ui::segment({x+i*(w+6)/3,y,(w-12)/3,38},tabs[i],detail_tab_==i))detail_tab_=i;y+=51;
    const auto& state=session_.lab().game().state();
    if(detail_tab_==0&&selected_&&!state.arrow(selected_).removed){auto motion=MovementEngine::simulate(state,selected_);
        if(ui::button({x,y,80,32},"前一步",Button::Text))body_step_=std::max(0,body_step_-1);if(ui::button({x+90,y,80,32},"后一步",Button::Text))++body_step_;y+=42;
        label("真实蛇形运动轨迹 · 步 "+std::to_string(body_step_),x,y);y+=26;
        for(const auto& member:motion.member_trajectories)if(!member.frames.empty()){
            body_step_=std::min(body_step_,int(member.frames.size()-1));std::string line="deque "+std::to_string(member.arrow_id)+": ";
            for(auto p:member.frames[body_step_]){if(line.size()>std::size_t(std::max(16.0f,w/8))){label(line,x,y);y+=23;line.clear();}line+=point(p)+" ";}label(line,x,y);y+=25;
        }
    }else if(detail_tab_==1){auto d=state.level().dimensions;z_=std::clamp(z_,0,d.z-1);label("Z 切片",x,y+7);ui::stepper({x+w-155,y,155,34},z_,0,d.z-1);y+=46;label("index = x + y × width + z × width × height",x,y);y+=27;for(int yy=0;yy<d.y;++yy){std::string line;for(int xx=0;xx<d.x;++xx)line+=std::to_string(state.grid().occupant({xx,yy,z_}))+"   ";label(line,x,y);y+=24;}}
    else if(detail_tab_==2&&graph_){for(std::size_t i=0;i<graph_->ids().size();++i){std::string line=std::to_string(graph_->ids()[i])+" [入度 "+std::to_string(graph_->indegrees()[i])+"] → ";for(auto j:graph_->adjacency()[i])line+=std::to_string(graph_->ids()[j])+" ";label(line,x,y);y+=25;}}
    else {label("选择三维箭头或图节点查看真实轨迹",x,y);y+=28;}
    if(lab_tab_==2){auto e=session_.lab().event();if(e){y+=14;text("搜索队列快照",x,y,18);y+=34;for(const auto& q:e->queue){std::ostringstream item;item<<"0x"<<std::hex<<q.removed<<" / 0x"<<q.reversed<<" 代价 "<<std::dec<<q.cost;y+=ui::wrapped(item.str(),x,y,w,12)+5;}if(e->queue_size>e->queue.size()){label("记录仅保留前32项，规模取真实队列大小",x,y);y+=27;}}}

}
void SandboxWorkspace::algorithm_mode(int tab){
    auto& lab=session_.lab();if(lab.busy())return;lab.pause();lab_tab_=std::clamp(tab,0,2);timeline_dragging_=false;
    if(lab_tab_==1)lab.analyze_topology();if(lab_tab_==2)lab.analyze(true);
}
void SandboxWorkspace::timeline(float x,float& y,float w){
    auto& lab=session_.lab();const auto& a=lab.analysis();std::size_t count=a?(solution_playback_?a->solve.actions.size():a->trace.events.size()):0;
    std::size_t current=solution_playback_?lab.action_cursor():lab.cursor();
    label(solution_playback_?"解操作时间轴":"算法事件时间轴",x,y);text(std::to_string(current)+" / "+std::to_string(count),x+w-125,y,14,theme.accent);y+=26;
    if(!timeline_dragging_)timeline_target_=float(current);
    bool previous=ui::blocked;ui::blocked=previous||!count||lab.busy()||lab.seeking();
    if(ui::slider({x,y,w,27},timeline_target_,0,float(std::max(std::size_t(1),count)),"algorithm-timeline")){if(!timeline_dragging_)lab.pause();timeline_dragging_=true;}
    if(timeline_dragging_&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)){lab.seek(std::size_t(std::round(timeline_target_)),solution_playback_);timeline_dragging_=false;}
    ui::blocked=previous;y+=39;
    if(lab.seeking()){label("正在用真实引擎定位步骤…",x,y);y+=27;}
    auto e=lab.event();if(e){std::string step;
        switch(e->kind){case TraceKind::TopologyReady:step="初始化：收集零入度节点";break;case TraceKind::TopologyPop:step="取出节点 "+std::to_string(e->arrow_id)+"，处理后继入度";break;case TraceKind::SearchPop:step="弹出搜索状态，当前反向代价 "+std::to_string(e->cost);break;case TraceKind::SearchRelax:step=std::string(e->action?"反向 +1，入队尾":"抽离 +0，入队首")+" · 箭头 "+std::to_string(e->arrow_id);break;default:step="真实生成事件";break;}
        y+=ui::wrapped(step,x,y,w,14,theme.accent)+7;
    }
}
void SandboxWorkspace::laboratory(float x,float& y,float w,float available){
    auto& lab=session_.lab();text("理解空间的秩序",x,y,24);y+=46;
    const char* tabs[]={"依赖分析","拓扑排序","状态搜索"};ui::box({x-4,y-4,w+8,48},theme.background,8);for(int i=0;i<3;++i)if(ui::segment({x+i*(w+8)/3,y,(w-16)/3,40},tabs[i],lab_tab_==i,!lab.busy())&&!lab.busy()&&lab_tab_!=i){algorithm_mode(i);}y+=56;
    Rectangle canvas{x,y,w,std::clamp(available-222,220.0f,330.0f)};graph_area_=canvas;graph(canvas);y+=canvas.height+14;
    const char* states[]={"就绪","阻塞","方向环","选中"};Color inks[]={VisualStyle::ready,theme.muted,VisualStyle::cycle,theme.accent};
    for(int i=0;i<4;++i){DrawCircle(int(x+i*w/4+5),int(y+10),4,inks[i]);text(states[i],x+i*w/4+17,y,12,theme.muted);}y+=29;
    label("实线：物理 · 虚线：钥匙条件 · 前置 → 被依赖",x,y);y+=28;
    if(lab_tab_>0)timeline(x,y,w);
    if(graph_&&!graph_->constraints().empty()){text("独立运动约束："+std::to_string(graph_->constraints().size()),x,y,14,theme.accent);y+=26;}
    if(lab_tab_==0){
        text(selected_edge_?"依赖原因":selected_?"箭头 "+std::to_string(selected_):"节点详情",x,y,19);y+=32;
        if(selected_edge_){auto e=*selected_edge_;y+=ui::wrapped("节点 "+std::to_string(e.prerequisite)+" → "+std::to_string(e.dependent)+(e.kind==DependencyKind::Physical?"：前者形成物理阻挡，必须先移除。":"：钥匙条件依赖，必须先解除锁定。"),x,y,w,14,theme.accent)+10;}
        if(selected_&&!lab.game().state().arrow(selected_).removed){y+=ui::wrapped(reason(MovementEngine::simulate(lab.game().state(),selected_)),x,y,w,15,theme.accent)+8;
            if(graph_)for(const auto& edge:graph_->edges())if(edge.dependent==selected_){y+=ui::wrapped("前置 "+std::to_string(edge.prerequisite)+(edge.kind==DependencyKind::Physical?" · 物理路径阻挡":" · 钥匙锁定条件"),x,y,w,13)+4;}
            if(ui::button({x,y,(w-10)/2,36},"模拟抽离",Button::Secondary,!lab.busy()&&!lab.seeking()&&!lab.game().busy())){lab.game().pause(false);lab.game().request_extract(selected_);}
            if(ui::button({x+(w+10)/2,y,(w-10)/2,36},"模拟反向",Button::Secondary,!lab.busy()&&!lab.seeking()&&!lab.game().busy())){lab.game().pause(false);lab.game().reverse(selected_);}y+=47;
        }else{label("点击图节点或左侧箭头进行联动",x,y);y+=32;}
    }else{
        const auto e=lab.event();text(lab_tab_==1?"就绪队列与执行过程":"0-1 BFS · 状态搜索",x,y,19);y+=32;
        if(e){
            if(lab_tab_==1){
                label("就绪队列（队首 → 队尾）",x,y);y+=29;float cursor=x;
                for(int id:e->ready){std::string item=std::to_string(id);float width=std::max(40.0f,ui_measure(item.c_str(),14).x+20);if(cursor+width>x+w){cursor=x;y+=37;}ui::badge({cursor,y,width,30},item,true);cursor+=width+8;}y+=e->ready.empty()?6:40;
            }else{y+=ui::wrapped("当前代价 "+std::to_string(e->cost)+" · 队列 "+std::to_string(e->queue_size)+" · 已访问 "+std::to_string(e->visited),x,y,w)+5;
                std::ostringstream masks;masks<<"removed 0x"<<std::hex<<e->state.removed<<" / reversed 0x"<<e->state.reversed;y+=ui::wrapped(masks.str(),x,y,w)+5;
                for(std::size_t qi=0;qi<std::min(std::size_t(3),e->queue.size());++qi){const auto& q=e->queue[qi];std::ostringstream item;item<<"0x"<<std::hex<<q.removed<<" / 0x"<<q.reversed<<" 代价 "<<std::dec<<q.cost;y+=ui::wrapped(item.str(),x,y,w,12)+3;}
                if(e->queue_size>3){label("上方为队首3项，完整快照见高级详情",x,y);y+=27;}
            }
        }
        auto executed=lab.game().snapshot().actions;
        std::string sequence="已执行：";for(const auto& action:executed)sequence+=(action.kind==ActionKind::Reverse?"↔":"↑")+std::to_string(action.arrow_id)+" ";
        y+=ui::wrapped(sequence,x,y,w)+6;
        label("事件步骤 "+std::to_string(lab.cursor())+" · 解操作 "+std::to_string(lab.action_cursor()),x,y);y+=27;
        if(lab.analysis()){const auto& r=lab.analysis()->solve;
            std::string statistics=r.used_topology?"固定方向验证 · "+std::to_string(r.actions.size())+" 步参考操作":"访问 "+std::to_string(r.visited_nodes)+" · 搜索队列峰值 "+std::to_string(r.peak_queue);
            y+=ui::wrapped(statistics+" · "+number(r.elapsed_ms,2)+" ms",x,y,w)+6;
            text(r.status==SolveStatus::SOLVED?"已验证可解":r.status==SolveStatus::UNSOLVABLE?(lab.analysis()->topology_only?"固定方向未完成 · 可尝试状态搜索":"预算内已证明无解"):"达到搜索限制，结论未知",x,y,14,theme.accent);y+=28;
            if(lab.analysis()->trace.truncated){label("事件记录已截断；求解结论与解操作保持完整",x,y);y+=26;}
        }
    }
    if(lab_tab_>0){
        title("步骤与伪代码",x,y);
        const char* topo[]={"Q ← 所有零入度节点","取出 u，加入执行序列","逐个减少后继 v 的入度","入度归零的 v 加入 Q"};
        const char* search[]={"deque ← 初始状态，代价为 0","弹出队首，检查是否完成","真实引擎验证抽离：代价 0 入队首","真实引擎验证反向：代价 1 入队尾","仅保留更低代价，记录前驱"};
        auto e=lab.event();int active=lab_tab_==1?(e&&e->kind==TraceKind::TopologyPop?1:0):(e&&e->kind==TraceKind::SearchRelax?(e->action?3:2):1);
        for(int i=0;i<(lab_tab_==1?4:5);++i){if(e&&i==active)ui::box({x,y-2,w,29},theme.hover,5);text(std::to_string(i+1)+"   "+(lab_tab_==1?topo[i]:search[i]),x+8,y,13,e&&i==active?theme.accent:theme.muted);y+=32;}
        y+=12;
    }
    label("搜索过程为分支观察，解操作为真实合法序列",x,y);y+=30;
    advanced_details(x,y,w);
    if(lab.analysis()){y+=14;report(x,y,w);}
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
    if(auto result=editor_job_.poll()){
        if(result->solve&&result->solve->status==SolveStatus::SOLVED){
            LevelRecord r;r.level=editor_.level();r.config.dimensions=r.level.dimensions;r.generator_version="arrow-editor-v1";r.reference=result->solve->actions;r.reverse_target=result->solve->minimum_reversals.value_or(0);r.target_optimal=result->solve->minimum_reversals.has_value();
            try{if(!replay_solution(GameState(r.level),r.reference))throw std::runtime_error("验证状态已改变，请重新验证");SaveStore::write_level(design_path_,r);edited_record_=r;editor_notice_="设计已验证并保存，可试玩";}catch(const std::exception& e){editor_notice_=e.what();}
        }else editor_notice_="当前设计无解或搜索达到限制，请调整后重试";
    }
    ui::blocked=confirm_;if(configuration_||editing_)session_.suspend();
    session_.update(dt,speed);appearance_=std::min(1.0f,appearance_+dt*3);
    if(seen_epoch_!=session_.epoch()){bool first=seen_epoch_==0;seen_epoch_=session_.epoch();camera_=CameraController(session_.record().level.dimensions);selected_=hover_=0;graph_key_.clear();graph_positions_.clear();graph_pan_={};graph_zoom_=1;configuration_=first;if(!first)sync_parameters();scroll_=0;appearance_=0;}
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
    text("UNWEAVE",137,18,20);text("SANDBOX",138,48,11,theme.muted);ui::badge({width*.40f,23,210,30},"SPACE  "+std::to_string(session_.record().seed));
    if(ui::icon_button({width-62,17,40,40},ui::Icon::Help,"查看场景操作")){message_="右键旋转 · 中键平移 · 滚轮缩放 · 点击抽离 · 空格抽离";}
    // Quiet lavender/blue underlay gives translucent surfaces depth without a blur pass.
    DrawRectangleGradientV(int(boundary),76,int(width-boundary),int(height-76),ui::mix(theme.panel,theme.hover,dark?.20f:.42f),ui::mix(theme.background,theme.panel,.72f));
    DrawLine(int(boundary),76,int(boundary),int(height),theme.border);
    Rectangle scene{20,144,boundary-40,height-242};
    text(editing_?"箭头编辑":configuration_?"创造你的空间":session_.analyzing()?"空间映射":"自由挑战",30,100,26);
    auto d=editing_?editor_.level().dimensions:session_.record().level.dimensions;ui::badge({boundary-158,99,132,29},std::to_string(d.x)+" × "+std::to_string(d.y)+" × "+std::to_string(d.z));
    auto display_camera=camera_.camera();float aspect=scene.width/scene.height;if(aspect<1)display_camera.fovy=2*std::atan(std::tan(display_camera.fovy*DEG2RAD/2)/aspect)*RAD2DEG;
    if(!split_capture&&(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)||IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)))pointer_owner_=CheckCollisionPointRec(display::mouse(),scene)?1:2;
    bool scene_input=ui::over(scene)&&!confirm_&&(pointer_owner_==0||pointer_owner_==1);
    camera_.update(scene_input);
    display_camera.position=camera_.camera().position;display_camera.target=camera_.camera().target;
    auto& visible=editing_?editor_preview_:session_.analyzing()?session_.lab().game():session_.challenge();
    if(selected_&&visible.state().arrow(selected_).removed)selected_=0;
    auto hits=scene_input?MousePicker::hits(SceneViewport::ray(display::mouse(),display_camera,scene),visible.state()):std::vector<int>{};hover_=hits.empty()?0:hits.front();
    editor_hover_.reset();
    if(editing_&&!confirm_&&!editor_job_.running()){
        if(IsKeyPressed(KEY_ENTER)&&editor_.finish())refresh_editor();
        if(IsKeyPressed(KEY_BACKSPACE)&&editor_.undo())refresh_editor();
        if(IsKeyPressed(KEY_PAGE_UP))edit_y_=std::min(d.y-1,edit_y_+1);
        if(IsKeyPressed(KEY_PAGE_DOWN))edit_y_=std::max(0,edit_y_-1);
        if(IsKeyPressed(KEY_F))camera_.reset();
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
    if(!editing_){
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){challenge_press_=display::mouse();challenge_press_arrow_=scene_input?hover_:0;}
        if(IsMouseButtonDown(MOUSE_BUTTON_RIGHT)||IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)||Vector2Distance(challenge_press_,display::mouse())>=5)challenge_press_arrow_=0;
        if(scene_input&&hover_&&hover_==challenge_press_arrow_&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&pointer_owner_==1){
            selected_=hover_;selected_edge_.reset();body_step_=0;
            if(!configuration_&&!session_.analyzing()&&session_.started()&&!session_.generating()&&!session_.hinting()&&!session_.challenge().paused()&&!session_.challenge().busy())session_.challenge().request_extract(selected_);
        }
        if(IsMouseButtonReleased(MOUSE_BUTTON_LEFT))challenge_press_arrow_=0;
    }
    if(!editing_&&!confirm_&&!seed_focus_){for(int key=GetKeyPressed();key;key=GetKeyPressed()){
        if(key==KEY_F)camera_.reset();if(key==KEY_X)xray_=!xray_;
        if(key==KEY_ESCAPE){if(configuration_){configuration_=false;session_.resume();scroll_=0;}else session_.toggle_pause();}
        if(!session_.analyzing()&&!configuration_&&session_.started()&&!session_.generating()){
            if(key==KEY_SPACE&&selected_)session_.challenge().request_extract(selected_);
            if(key==KEY_R&&selected_)session_.challenge().reverse(selected_);
            if(key==KEY_H)session_.request_hint();if(key==KEY_Z&&IsKeyDown(KEY_LEFT_CONTROL))session_.challenge().undo();
        }
    }}else if(seed_focus_&&!confirm_){if(IsKeyPressed(KEY_BACKSPACE)&&!seed_.empty())seed_.pop_back();if(IsKeyPressed(KEY_ENTER))seed_focus_=false;for(int c=GetCharPressed();c;c=GetCharPressed())if(c>='0'&&c<='9'&&seed_.size()<10)seed_+=char(c);}
    int visual_focus=hover_?hover_:session_.analyzing()&&CheckCollisionPointRec(display::mouse(),graph_area_)&&graph_hover_?graph_hover_:selected_;
    if(!visual_focus&&session_.analyzing()&&session_.lab().playing()){auto event=session_.lab().event();if(event&&event->arrow_id>0)visual_focus=event->arrow_id;}
    viewport_.draw(renderer_,visible,display_camera,scene,visual_focus,xray_,dark,false,editing_?std::function<void()>([&]{
        const Color cx{210,102,108,255},cy{104,137,219,255},cz{65,158,129,255};Vector3 o{-.55f,-.55f,-.55f};
        DrawLine3D(o,{float(d.x)-.2f,o.y,o.z},cx);DrawLine3D(o,{o.x,float(d.y)-.2f,o.z},cy);DrawLine3D(o,{o.x,o.y,float(d.z)-.2f},cz);
        for(int i=0;i<=d.x;++i)DrawLine3D({i-.5f,float(edit_y_),-.5f},{i-.5f,float(edit_y_),d.z-.5f},Fade(theme.accent,.30f));
        for(int i=0;i<=d.z;++i)DrawLine3D({-.5f,float(edit_y_),i-.5f},{d.x-.5f,float(edit_y_),i-.5f},Fade(theme.accent,.30f));
        for(int yy=0;yy<d.y;++yy)for(int xx=0;xx<d.x;++xx)for(int zz=0;zz<d.z;++zz){Point3D p{xx,yy,zz};if(!editor_.draft().empty()&&editor_.can_place(p))DrawCubeWiresV(world(p),{.82f,.82f,.82f},Fade(theme.accent,.7f));}
        if(!editor_.draft().empty())DrawSphere(world(editor_.draft().front()),.13f,theme.accent);
        if(editor_hover_)DrawCubeWiresV(world(*editor_hover_),{.96f,.96f,.96f},editor_.can_place(*editor_hover_)?theme.accent:ui::danger_ink());
    }):std::function<void()>{});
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
    ui::outline(scene,ui::mix(theme.border,theme.background,.35f));
    if(appearance_<1)DrawRectangleRec(scene,Fade(theme.background,(1-appearance_)*.8f));
    if(session_.analyzing())ui::badge({30,151,std::min(300.0f,boundary-60),34},"分析副本 · 不消耗挑战资源");
    ui::box({20,height-89,editing_?402.0f:152.0f,48},theme.panel,10);ui::outline({20,height-89,editing_?402.0f:152.0f,48},theme.border);
    if(ui::icon_button({25,height-85,40,40},ui::Icon::Camera,"恢复默认视角 · F"))camera_.reset();
    if(ui::icon_button({75,height-85,40,40},ui::Icon::Xray,"空间透视 · X",true,"scene-xray",xray_))xray_=!xray_;
    if(editing_){
        bool ready=!confirm_&&!editor_job_.running();ui::blocked=!ready;
        if(ui::icon_button({125,height-85,40,40},ui::Icon::Next,"完成箭头 · Enter",editor_.draft().size()>=2)){editor_.finish();refresh_editor();}
        if(ui::icon_button({175,height-85,40,40},ui::Icon::Analyze,"验证并保存设计",editor_.draft().empty()&&!editor_.level().arrows.empty())){verify_editor();editor_notice_="正在使用真实引擎验证";}
        if(ui::icon_button({225,height-85,40,40},ui::Icon::Play,"试玩设计",edited_record_.has_value()))play_design();
        if(ui::icon_button({275,height-85,40,40},ui::Icon::Copy,"读取已保存的设计")){try{auto r=SaveStore::read_level(design_path_);if(!editor_.level().arrows.empty()||!editor_.draft().empty())editor_notice_="请先清空草稿，再读取设计";else{editor_.load(r.level);edit_size_=r.level.dimensions.x;edit_y_=0;camera_=CameraController(r.level.dimensions);refresh_editor();editor_notice_="已读取设计";}}catch(const std::exception& e){editor_notice_=e.what();}}
        if(ui::icon_button({325,height-85,40,40},ui::Icon::Reset,"清空编辑草稿")){editor_clear_=true;confirm_=true;}
        ui::blocked=confirm_;
        if(ui::icon_button({375,height-85,40,40},ui::Icon::Previous,"返回原空间"))close_editor();
    }else if(ui::icon_button({125,height-85,40,40},ui::Icon::Copy,"复制当前空间种子"))SetClipboardText(std::to_string(session_.record().seed).c_str());
    label(!editing_&&!session_.analyzing()&&!configuration_?"左键抽离 · 右键旋转 · 中键平移 · 滚轮缩放":"右键旋转 · 中键平移 · 滚轮缩放",30,height-31);
    float x=boundary+24,w=width-boundary-48;
    bool can_switch=!editing_&&!session_.generating()&&!session_.challenge().busy()&&!session_.hinting();
    ui::blocked=!can_switch||confirm_;
    ui::glass_surface({x-5,87,w+10,52},ui::mix(theme.background,theme.hover,.18f),15,false);
    if(ui::segment({x,92,(w-8)/2,42},"自由挑战",!session_.analyzing())){session_.enter_challenge();configuration_=false;scroll_=0;}
    if(ui::segment({x+(w+8)/2,92,(w-8)/2,42},"算法实验室",session_.analyzing())){if(session_.enter_analysis()){configuration_=false;scroll_=0;}else message_="请等待当前操作或分析完成";}
    bool lab_panel=session_.analyzing()&&!configuration_&&!editing_;
    bool challenge_panel=!editing_&&!configuration_&&!session_.analyzing()&&!session_.challenge().complete();
    ui::blocked=confirm_;Rectangle body{x,156,w,height-(lab_panel?314:challenge_panel?478:254)};
    bool graph_wheel=session_.analyzing()&&!configuration_&&CheckCollisionPointRec(display::mouse(),graph_area_);
    if(ui::over(body)&&!graph_wheel)scroll_=std::clamp(scroll_-GetMouseWheelMove()*36,0.0f,std::max(0.0f,content_height_-body.height));
    ui::input_clip=body;display::scissor(int(body.x-4),int(body.y),int(body.width+8),int(body.height));float y=body.y-scroll_;
    if(editing_){ui::blocked=confirm_||editor_job_.running();edit_panel(x,y,w);ui::blocked=confirm_;}else if(configuration_){ui::blocked=confirm_||session_.generating();configuration(x,y,w);ui::blocked=confirm_;}else if(session_.analyzing())laboratory(x,y,w,body.height);else challenge(x,y,w);
    content_height_=y-(body.y-scroll_)+12;EndScissorMode();ui::input_clip={0,0,width,height};
    scroll_=std::clamp(scroll_,0.0f,std::max(0.0f,content_height_-body.height));
    if(challenge_panel){
        float action_y=height-312;
        DrawLineEx({x,action_y-10},{x+w,action_y-10},1,theme.border);
        challenge_actions(x,action_y,w);
    }
    if(content_height_>body.height){float thumb=std::max(24.0f,body.height*body.height/content_height_);ui::box({width-8,body.y+(body.height-thumb)*scroll_/std::max(1.0f,content_height_-body.height),3,thumb},theme.border,2);}
    if(lab_panel){
        auto& lab=session_.lab();float by=height-134,aw=std::clamp(w*.26f,148.0f,190.0f);
        DrawLine(int(boundary),int(by-10),int(width),int(by-10),theme.border);
        if(ui::action_button({x,by,aw,48},ui::Icon::Analyze,lab.busy()?"计算中…":"运行分析",!lab.busy()&&!lab.seeking()&&!lab.game().busy())){if(lab_tab_==1)lab.analyze_topology();else lab.analyze(lab_tab_==2);}
        if(lab_tab_>0){
            float px=x+aw+12,mw=std::clamp(w*.21f,130.0f,150.0f);
            if(ui::button({px,by+4,mw,40},solution_playback_?"解操作":"算法过程",Button::Secondary,!lab.seeking())){solution_playback_=!solution_playback_;lab.pause();}
            px+=mw+12;ui::box({px-4,by,w-(px-x)+8,48},theme.background,8);
            bool available=lab.analysis().has_value()&&!lab.busy()&&!lab.seeking()&&!lab.game().busy();
            auto current=solution_playback_?lab.action_cursor():lab.cursor();
            std::size_t total=lab.analysis()?(solution_playback_?lab.analysis()->solve.actions.size():lab.analysis()->trace.events.size()):0;
            if(ui::icon_button({px,by+4,40,40},ui::Icon::Previous,"上一步",available&&current>0)){lab.pause();lab.seek(current-1,solution_playback_);}px+=46;
            if(ui::icon_button({px,by+4,40,40},lab.playing()?ui::Icon::Pause:ui::Icon::Play,lab.playing()?"暂停回放":"播放回放",lab.analysis().has_value()&&!lab.busy()&&!lab.seeking()&&(lab.playing()||current<total),"lab-play",lab.playing())){if(lab.playing())lab.pause();else if(solution_playback_)lab.play_solution();else lab.play_events();}px+=46;
            if(ui::icon_button({px,by+4,40,40},ui::Icon::Next,"下一步",available&&current<total)){lab.pause();if(solution_playback_)lab.step_solution();else lab.step_event();}px+=46;
            if(ui::icon_button({px,by+4,40,40},ui::Icon::Reset,"重置分析副本",available))lab.reset();
        }else{text(lab.busy()?"正在验证当前空间…":"点击节点查看依赖与真实运动约束",x+aw+16,by+15,13,theme.muted);}

    }
    DrawLine(int(boundary),int(height-86),int(width),int(height-86),theme.border);
    bool busy=session_.generating()||session_.lab().busy()||session_.challenge().busy();
    if(editing_){}
    else if(configuration_){
        if(ui::action_button({x,height-75,w,50},ui::Icon::Shuffle,session_.generating()?"取消创建":session_.status()==SpaceStatus::Failed?"换个种子再创建":"创建空间",!session_.lab().busy()&&!session_.challenge().busy())){
            if(session_.generating())session_.cancel_generation();else{if(session_.status()==SpaceStatus::Failed)seed_=std::to_string(std::random_device{}());if(session_.started()&&!session_.challenge().complete()){reset_confirmation_=false;confirm_=true;}else start_generation();}
        }
    }else{
        if(session_.analyzing()){
            if(ui::button({x,height-70,(w-10)/2,42},"空间配置",Button::Secondary,!busy)){configuration_=true;scroll_=0;}
            if(ui::button({x+(w+10)/2,height-70,(w-10)/2,42},"返回挑战",Button::Primary,can_switch)){session_.enter_challenge();scroll_=0;}
        }else{
            float bw=(w-16)/3;
            if(ui::button({x,height-70,bw,42},"配置",Button::Secondary,!busy)){configuration_=true;scroll_=0;}
            if(ui::button({x+bw+8,height-70,bw,42},"重新生成",Button::Secondary,!busy&&!session_.hinting())){seed_=std::to_string(std::random_device{}());reset_confirmation_=false;if(session_.started()&&!session_.challenge().complete())confirm_=true;else start_generation();}
            if(ui::button({x+2*(bw+8),height-70,bw,42},"分析空间",Button::Primary,can_switch)){session_.enter_analysis();scroll_=0;}
        }
    }
    ui::blocked=false;
    if(!message_.empty()||session_.message().size()){auto msg=message_.empty()?session_.message():message_;ui::label(ui::ellipsis(msg,boundary-60),30,height-110);}
    float grip=ui::ease("workspace-divider",split_hover||split_capture?1.0f:0.0f);
    DrawRectangle(int(boundary-1),76,2,int(height-76),ui::mix(theme.border,theme.accent,grip*.75f));
    ui::box({boundary-4,height*.5f-24,8,48},ui::mix(theme.border,theme.accent,grip),4);
    if(!confirm_)ui::tooltip({boundary-7,76,14,height-76},"workspace-divider","左右拖动调整场景与面板宽度");
    if(confirm_){
        DrawRectangle(0,0,int(width),int(height),Fade(BLACK,.38f));Rectangle dialog{width/2-240,height/2-110,480,220};ui::box(dialog,theme.panel,16);text(editor_resize_?"修改边长并清空设计？":editor_clear_?"清空当前设计？":reset_confirmation_?"重置当前挑战？":"替换当前空间？",dialog.x+26,dialog.y+26,26);ui::wrapped(editor_resize_||editor_clear_?"当前箭头和草稿将被清空，取消可保留。":reset_confirmation_?"操作历史与资源将恢复为初始状态。":"未完成的挑战将被替换，取消可保留当前进度。",dialog.x+26,dialog.y+75,dialog.width-52);
        if(ui::button({dialog.x+26,dialog.y+140,198,44},"取消")){confirm_=false;editor_apply_=false;editor_resize_=editor_clear_=false;edit_size_=editor_.level().dimensions.x;}
        if(ui::button({dialog.x+240,dialog.y+140,214,44},editor_resize_||editor_clear_?"确认清空":editor_apply_?"确认试玩":reset_confirmation_?"确认重置":"确认生成",Button::Danger)){if(editor_resize_||editor_clear_){if(editor_resize_)editor_.resize({edit_size_,edit_size_,edit_size_});else editor_.clear();edit_y_=0;camera_=CameraController(editor_.level().dimensions);refresh_editor();editor_resize_=editor_clear_=confirm_=false;}else if(editor_apply_){session_.use_design(*edited_record_);editing_=false;configuration_=false;session_.start();editor_apply_=confirm_=false;}else if(reset_confirmation_){session_.restart();confirm_=reset_confirmation_=false;}else start_generation();}
    }
    if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))pointer_owner_=0;
    return false;
}
}
