#include "rendering/algorithm_lab_view.h"
#include "rendering/ui_components.h"
#include "rendering/theme.h"
#include <sstream>
#include <iomanip>
namespace unweave::view {
namespace {
bool control(float x,float y,float w,const std::string& label,bool enabled=true,ui::Button style=ui::Button::Secondary){return ui::button({x,y,w,40},label,style,enabled);}
std::string point(Point3D p){return "("+std::to_string(p.x)+","+std::to_string(p.y)+","+std::to_string(p.z)+")";}
template<class Range> void coordinates(std::vector<std::string>& lines,const std::string& title,const Range& points){lines.push_back(title);std::string row;int count=0;for(auto p:points){row+=point(p)+" ";if(++count%6==0){lines.push_back(row);row.clear();}}if(!row.empty())lines.push_back(row);}
std::string bits(std::uint64_t n){std::ostringstream s;s<<std::hex<<n;return s.str();}
const char* kind(TraceKind k){switch(k){case TraceKind::TopologyReady:return "拓扑：入度零队列初始化";case TraceKind::TopologyPop:return "拓扑：出队并递减后继入度";case TraceKind::SearchPop:return "搜索：弹出状态";case TraceKind::SearchRelax:return "搜索：松弛并插入双端队列";case TraceKind::GenerationAttempt:return "生成：尝试候选路径";case TraceKind::GenerationAccepted:return "生成：运动验证通过并插入";}return "";}
}
void AlgorithmLabView::refresh_graph(){std::string f;for(auto a:lab_.game().state().arrows())f+=a.removed?'x':(a.reversed?'r':'o');for(const auto& a:lab_.game().state().level().arrows){f+=std::to_string(a.id);for(auto p:a.path)f+=point(p);}if(f!=fingerprint_){graph_=DependencyGraph::build(lab_.game().state());fingerprint_=f;}}
bool AlgorithmLabView::draw(float dt,bool dark){
 lab_.update(dt);auto dimensions=lab_.initial().dimensions;if(dimensions!=camera_dimensions_){camera_=CameraController(dimensions);camera_dimensions_=dimensions;}refresh_graph();int width=display::width(),height=display::height();const auto ink=theme.ink;
 DrawText("解构实验室 · 算法分析工作台",20,75,22,ink);
 if(control(width-230.0f,67,200,xray_?"透视：开":"透视：关"))xray_=!xray_;
 refresh_graph();
 Rectangle area{20,145,float(width)*0.48f-25,float(height)*0.43f};bool inScene=CheckCollisionPointRec(display::mouse(),area);
 camera_.update(inScene);for(int key=GetKeyPressed();key;key=GetKeyPressed()){if(key==KEY_F)camera_.reset();if(key==KEY_X)xray_=!xray_;if(key==KEY_ESCAPE){lab_.pause();return true;}}
 if(inScene){auto hits=MousePicker::hits(SceneViewport::ray(display::mouse(),camera_.camera(),area),lab_.game().state());if(!hits.empty()){selected_=hits.front();body_step_=0;}}
 // Graph hit testing precedes rendering, so both representations highlight the same frame.
 std::vector<Vector2> positions;if(graph_){page_=std::clamp(page_,0,(graph_->ids().empty()?0:int((graph_->ids().size()-1)/18)));for(std::size_t i=0;i<graph_->ids().size();++i)positions.push_back({width*0.52f+45+float((i%18)%6)*(width*0.43f/6),185+float((i%18)/6)*85});
  for(std::size_t i=0;i<positions.size();++i)if(int(i/18)==page_&&CheckCollisionPointCircle(display::mouse(),positions[i],22)){selected_=graph_->ids()[i];body_step_=0;}}
 viewport_.draw(renderer_,lab_.game(),camera_.camera(),area,selected_,xray_,dark);
 // Explicit viewport-local labels avoid full-window projection inside a render texture.
 const auto& state=lab_.game().state();
 for(const auto& a:state.level().arrows)if(!state.arrow(a.id).removed){auto head=state.arrow(a.id).reversed?a.path.back():a.path.front();auto p=GetWorldToScreenEx(world(head),camera_.camera(),int(area.width),int(area.height));if(p.x>=0&&p.y>=0&&p.x<area.width&&p.y<area.height)DrawText(std::to_string(a.id).c_str(),int(area.x+p.x),int(area.y+p.y),a.id==selected_?22:16,a.id==selected_?Color{199,130,78,255}:ink);}
 // Highlight selection using the shared renderer without changing its collision geometry.
 // The selected graph node and the head label share an amber accent.
 DrawText("三维场景 · 右键旋转 / 中键平移 / 滚轮缩放 / F复位",20,120,16,ink);
 DrawText("依赖图：先决节点 → 被依赖节点",int(width*0.52f),120,18,ink);
 if(graph_){auto index=[&](int id){return std::size_t(std::find(graph_->ids().begin(),graph_->ids().end(),id)-graph_->ids().begin());};
  for(const auto& e:graph_->edges()){if(int(index(e.prerequisite)/18)!=page_||int(index(e.dependent)/18)!=page_)continue;auto a=positions[index(e.prerequisite)],b=positions[index(e.dependent)];if(e.kind==DependencyKind::Logical){auto edge=Vector2Normalize(Vector2Subtract(b,a));Vector2 offset{-edge.y*4,edge.x*4};a=Vector2Add(a,offset);b=Vector2Add(b,offset);}Color c=e.kind==DependencyKind::Physical?Color{94,156,149,255}:Color{190,137,96,255};DrawLineEx(a,b,2,c);auto dir=Vector2Normalize(Vector2Subtract(b,a));auto tip=Vector2Subtract(b,Vector2Scale(dir,22));auto side=Vector2{-dir.y,dir.x};DrawTriangle(tip,Vector2Subtract(Vector2Subtract(tip,Vector2Scale(dir,10)),Vector2Scale(side,5)),Vector2Add(Vector2Subtract(tip,Vector2Scale(dir,10)),Vector2Scale(side,5)),c);}
  for(std::size_t i=0;i<positions.size();++i){if(int(i/18)!=page_)continue;bool selected=std::find(graph_->groups()[i].begin(),graph_->groups()[i].end(),selected_)!=graph_->groups()[i].end();DrawCircleV(positions[i],22,VisualStyle::identity(graph_->ids()[i]));if(selected)DrawCircleLines(int(positions[i].x),int(positions[i].y),25,theme.accent);DrawText(std::to_string(graph_->ids()[i]).c_str(),int(positions[i].x)-7,int(positions[i].y)-9,18,ink);if(graph_->groups()[i].size()>1)DrawText("共生",int(positions[i].x)-16,int(positions[i].y)+26,14,ink);}
  if(graph_->ids().size()>18){if(control(width*0.52f,height*0.54f,120,"图上一页"))page_=std::max(0,page_-1);if(control(width*0.52f+130,height*0.54f,120,"图下一页"))page_=std::min(int((graph_->ids().size()-1)/18),page_+1);DrawText("跨页边请查看完整邻接表",int(width*0.52f+270),int(height*0.54f)+10,14,ink);}
  DrawText(("绿色：物理  棕色：逻辑  独立约束："+std::to_string(graph_->constraints().size())).c_str(),int(width*0.52f),int(height*0.51f),15,ink);
 }
 float top=height*0.61f;const char* tabs[]={"坐标 / 双端队列","占用数组","邻接表 / 入度","搜索队列","解构报告"};
 for(int i=0;i<5;++i)if(control(20+i*(width-40)/5.0f,top,(width-50)/5.0f,tabs[i])){tab_=i;scroll_=0;}
 float dataTop=top+43;int dataBottom=height-120;std::vector<std::string> lines;
 const auto event=lab_.event();
 if(tab_==0){
  if(control(width-260.0f,dataTop,110,"轨迹前一步")){body_step_=std::max(0,body_step_-1);}if(control(width-140.0f,dataTop,120,"轨迹后一步"))++body_step_;
  for(const auto& a:state.level().arrows)if(a.id==selected_){auto path=a.path;if(state.arrow(a.id).reversed)std::reverse(path.begin(),path.end());coordinates(lines,"箭头 "+std::to_string(a.id)+" 坐标（头→尾）：",path);
   auto motion=MovementEngine::simulate(state,a.id);std::size_t steps=0;for(const auto& member:motion.member_trajectories)steps=std::max(steps,member.frames.size());if(steps)body_step_=std::min(body_step_,int(steps-1));
   lines.push_back("真实运动模拟 · "+std::string(motion.success?"可完整抽离":"被约束阻挡")+" · 步 "+std::to_string(body_step_)+" / "+std::to_string(steps?steps-1:0));
   for(const auto& member:motion.member_trajectories)if(!member.frames.empty())coordinates(lines,"deque 箭头 "+std::to_string(member.arrow_id)+" [前端/头 → 尾/后端]",member.frames[std::min(std::size_t(body_step_),member.frames.size()-1)]);

  }if(lines.empty())lines.push_back("悬停三维箭头或图节点，查看坐标与真实双端队列轨迹。");
 }else if(tab_==1){auto d=state.level().dimensions;z_=std::clamp(z_,0,d.z-1);if(control(width-260.0f,dataTop,110,"上一层"))z_=std::max(0,z_-1);if(control(width-140.0f,dataTop,120,"下一层"))z_=std::min(d.z-1,z_+1);lines.push_back("占用数组：index=x+y*width+z*width*height；当前z="+std::to_string(z_));for(int y=0;y<d.y;++y){std::string row="y="+std::to_string(y)+": ";for(int x=0;x<d.x;++x){auto id=state.grid().occupant({x,y,z_});row+=std::to_string(id)+"  ";}lines.push_back(row);}
 }else if(tab_==2&&graph_){
  if(event&&!event->indegrees.empty()){std::string row="记录中的剩余入度：";for(std::size_t i=0;i<event->indegrees.size();++i)row+=std::to_string(event->node_ids[i])+":"+std::to_string(event->indegrees[i])+" ";lines.push_back(row);row="Kahn就绪队列（前→后）：";for(int id:event->ready)row+=std::to_string(id)+" ";lines.push_back(row);}
  for(std::size_t i=0;i<graph_->ids().size();++i){std::string row=std::to_string(graph_->ids()[i])+" [组成员 ";for(int id:graph_->groups()[i])row+=std::to_string(id)+" ";row+="] 入度="+std::to_string(graph_->indegrees()[i])+" → ";for(auto j:graph_->adjacency()[i])row+=std::to_string(graph_->ids()[j])+" ";lines.push_back(row);}
 }else if(tab_==3){if(lab_.analysis()&&!lab_.analysis()->generation){const auto& solved=lab_.analysis()->solve;lines.push_back("最终统计：已访问="+std::to_string(solved.visited_nodes)+" 展开="+std::to_string(solved.expanded_nodes)+" 队列峰值="+std::to_string(solved.peak_queue));}if(event){lines.push_back(std::string(kind(event->kind))+" · 代价="+std::to_string(event->cost)+" · 已访问="+std::to_string(event->visited)+" · 队列规模="+std::to_string(event->queue_size));if(event->kind==TraceKind::SearchRelax)lines.push_back("箭头 "+std::to_string(event->arrow_id)+(event->action==0?" 抽离 / 代价0 / 入队前端":" 反向 / 代价1 / 入队后端"));lines.push_back("当前 removed=0x"+bits(event->state.removed)+" reversed=0x"+bits(event->state.reversed));for(const auto& q:event->queue)lines.push_back("队首→ removed=0x"+bits(q.removed)+" reversed=0x"+bits(q.reversed)+" 代价="+std::to_string(q.cost));if(event->queue_size>event->queue.size())lines.push_back("队列仅展示前32项，真实总规模见上方。");}else lines.push_back("选择0-1 BFS分析，然后单步回放真实搜索事件。");
 }else if(tab_==4){
 const auto source=lab_.source_state();const auto m=DifficultyEvaluator::evaluate(source);
 lines.push_back("分析对象：进入工作台时的真实剩余空间（回放不改变自由挑战）");
 lines.push_back("剩余箭头="+std::to_string(m.arrow_count)+" 填充率="+std::to_string(m.fill_ratio)+" 依赖边="+std::to_string(m.dependency_edges));
 lines.push_back("平均长度="+std::to_string(m.average_length)+" 平均转折="+std::to_string(m.average_turns)+" 可抽离比例="+std::to_string(m.initially_removable_ratio));
 if(lab_.analysis()&&!lab_.analysis()->generation){const auto& r=lab_.analysis()->solve;lines.push_back(r.status==SolveStatus::SOLVED?"真实引擎验证可解":r.status==SolveStatus::UNSOLVABLE?"当前预算内已证明无解":"搜索达到限制，结论未知");lines.push_back("操作数="+std::to_string(r.actions.size())+" 访问节点="+std::to_string(r.visited_nodes)+" 队列峰值="+std::to_string(r.peak_queue)+" 耗时(ms)="+std::to_string(r.elapsed_ms));}
 const auto& a=lab_.analysis();if(a&&a->generation){auto& g=*a->generation;lines.push_back("种子="+std::to_string(g.seed)+" 尝试="+std::to_string(g.attempts)+" 路径拒绝="+std::to_string(g.path_rejections)+" 运动拒绝="+std::to_string(g.motion_rejections));lines.push_back("回溯="+std::to_string(g.backtracks)+" 耗时(ms)="+std::to_string(g.elapsed_ms));lines.push_back(g.status==GenerationStatus::Success?"参考解已经真实引擎完整回放验证":"生成失败，未发布部分关卡");if(event)lines.push_back(std::string(kind(event->kind))+" 尝试="+std::to_string(event->attempt));}else lines.push_back("随机生成后可逐步观察候选尝试和通过验证的插入事件。");}
 if(CheckCollisionPointRec(display::mouse(),{20,dataTop,float(width-40),float(dataBottom-dataTop)}))scroll_=std::max(0,scroll_-int(GetMouseWheelMove()));scroll_=std::min(scroll_,std::max(0,int(lines.size())-3));
 display::scissor(20,int(dataTop),width-290,std::max(1,dataBottom-int(dataTop)));for(int i=scroll_;i<int(lines.size());++i)DrawText(lines[i].c_str(),25,int(dataTop)+5+(i-scroll_)*24,16,ink);EndScissorMode();
 const auto& a=lab_.analysis();std::string status=lab_.busy()?"后台计算中…":"就绪";if(a){status="事件 "+std::to_string(lab_.cursor())+"/"+std::to_string(a->trace.events.size());if(a->trace.truncated)status+="（记录达到上限，算法结果仍完整）";status+="  耗时(ms) "+std::to_string(a->generation?a->generation->elapsed_ms:a->solve.elapsed_ms);if(!a->generation)status+=a->solve.status==SolveStatus::SOLVED?" · 已验证可解":a->solve.status==SolveStatus::UNSOLVABLE?" · 已证明无解":" · 达到限制，结论未知";}DrawText(status.c_str(),20,height-112,15,ink);
 float y=height-83.0f;
 if(control(20,y,110,force_search_?"0-1 BFS":"拓扑/统一")){force_search_=!force_search_;}
 if(control(140,y,110,"重新分析",!lab_.busy(),ui::Button::Primary))lab_.analyze(force_search_);
 if(control(260,y,110,"过程单步",!lab_.busy()&&!lab_.game().busy()&&a.has_value())){lab_.pause();lab_.step_event();}
 if(control(380,y,110,lab_.playing()?"暂停":"自动过程",!lab_.busy()&&a.has_value())){if(lab_.playing())lab_.pause();else lab_.play_events();}
 if(control(500,y,110,"解操作单步",!lab_.busy()&&!lab_.game().busy()&&a.has_value())){lab_.pause();lab_.step_solution();}
 if(control(620,y,110,"自动求解",!lab_.busy()&&a.has_value()))lab_.play_solution();
 if(control(740,y,95,"重置",!lab_.busy()))lab_.reset();
 if(control(845,y,110,"解构报告")){tab_=4;scroll_=0;}
 if(control(965,y,110,"返回",true,ui::Button::Ghost)){lab_.pause();return true;}
 DrawText("回放使用当前空间副本；返回继续挑战。数据区滚轮滚动。X切换透视。",20,height-28,14,ink);
 return false;
}
}
