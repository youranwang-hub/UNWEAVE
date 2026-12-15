#include "rendering/prototype.h"
#include "application/arrow_editor.h"
#include "rendering/editor_coordinates.h"
#include "rendering/workspace_layout.h"
#include "rendering/spatial_drawer.h"
#include "rendering/lab_presentation.h"
#include "rendering/scene_viewport.h"
#include "rendering/graph_layout.h"
#include "raymath.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace unweave;using namespace unweave::view;
int main(){try{
 auto check=[](bool ok,const char*s){if(!ok)throw std::runtime_error(s);};
 auto large=prototype_level();large.dimensions={20,3,3};large.arrows.clear();
 for(int i=0;i<17;++i){ArrowDefinition a;a.id=i+1;a.path={{i,0,0},{i,1,0}};large.arrows.push_back(a);}
 GameState large_state(large);check(!lab_search_supported(large_state),"Oversized search not disabled");
 large_state.remove_arrow(1);check(!lab_search_supported(large_state),"Search limit incorrectly based only on remaining arrows");
 LabAnalysis limited;limited.solve=StateSearchSolver::solve(large_state);
 check(limited.solve.status==SolveStatus::TIMEOUT&&limited.solve.visited_nodes==0,"Search limit fixture must match real solver");
 check(lab_result_summary(limited,large_state)==lab_search_limit(large_state),"Search limit explanation missing");
 auto topology=TopologicalSolver::solve(large_state);check(topology.status==TopologicalStatus::Solved,"Large topology alternative must remain usable");
 DependencyView live;
 live.sync(large_state,true);
 check(live.ready(2)&&!live.ready(1),"Free play readiness must follow remaining arrows");
 live.sync(large_state,true);
 check(!live.changed,"Idle frames must not rebuild dependencies");
 live.sync(large_state,false);
 check(!live.ready(2),"Campaign must clear free play markers");
 large_state.remove_arrow(2);
 live.sync(large_state,false);
 check(live.changed&&live.data->ids().size()==15&&!representative_id(*live.data,2),"Extracted node still present");
 SpatialDrawer drawer;
 auto drag=[&](float x,bool press,bool down){
     return drawer.layout(1280,800,832,.5f,{x,438},press,down,!down);
 };
 drag(1265,true,true);
 const float boundary=drag(1265,false,false);
 check(drawer.open()&&boundary<832,"Edge click should open the graph");
 drag(boundary,true,true);
 check(drag(200,false,true)==WorkspaceLayout::minimum_scene,"Dragging must preserve scene width");
 drag(1250,false,false);
 check(!drawer.open(),"Dragging back to edge should dock the graph");
 drag(1270,true,true);drag(730,false,false);
 check(drawer.open(),"Pulling the edge should open the graph");
 int selection=0;
 check(!drawer.select(3,{20,20},1,selection)&&selection==3,"Graph mode single click must only inspect");
 check(drawer.select(3,{20,20},1.2,selection),"Graph mode double click must extract");
 drawer.select(3,{20,20},2,selection);drawer.close();drawer.toggle();
 check(!drawer.select(3,{20,20},2.1,selection),"Closing drawer must cancel pending clicks");
 LabDoubleClick lab_click;
 check(!lab_click.click(1,{100,100},1.0),"Single lab click must only select");
 check(lab_click.click(1,{102,101},1.2),"Double lab click must extract");
 check(!lab_click.click(1,{100,100},1.3),"Triple click dispatched twice");
 check(!lab_click.click(2,{100,100},1.4),"Different arrows formed a double click");
 check(!lab_click.click(2,{100,100},2.0),"Slow clicks formed a double click");
 check(!lab_click.click(2,{120,100},2.1),"Distant clicks formed a double click");
 lab_click.cancel();
 check(!lab_click.click(2,{120,100},2.2),"Interrupted clicks formed a double click");
 SceneClick right_click;
 auto press=[&](bool eligible=true){return right_click.update(true,true,false,eligible,{100,100},1);};
 auto release=[&](Vector2 position=Vector2{100,100},int hit=1){return right_click.update(false,false,true,true,position,hit);};
 check(!press()&&release()==1,"Right click must dispatch once on release");check(!release(),"Released gesture dispatched twice");
 press();right_click.update(false,true,false,true,{106,100},1);check(!release(),"Drag returning to origin reversed arrow");
 press(false);check(!release(),"Press outside scene reversed arrow");
 press();check(!release({100,100},2),"Release on another arrow reversed it");
 press();right_click.update(false,true,false,false,{100,100},1);check(!release(),"Interrupted gesture resumed");
 press();right_click.update(false,true,false,true,{100,100},1,true);check(!release(),"Combined mouse gesture reversed arrow");
 auto reversal_level=prototype_level();reversal_level.arrows.front().reversible=true;reversal_level.rules.reverse_budget=3;
 reversal_level.rules.undo_budget=1;
 GameState direction(reversal_level);
 live.sync(direction,true);
 direction.reverse_arrow(1);
 live.sync(direction,true);
 check(live.changed,"Reversal must invalidate the graph");
 direction.undo_reverse();
 live.sync(direction,true);
 check(live.changed,"Undo must invalidate the graph");
 GameController reversal_game(reversal_level);press();auto id=release();check(id==1&&reversal_game.reverse(id)&&reversal_game.state().reverse_remaining()==2&&reversal_game.state().arrow(id).reversed,"Right click did not use real reverse transaction");
 check(EditorCoordinates::display({2,3,4})==Point3D{2,4,3},"Editor Z-up display");check(EditorCoordinates::engine({2,4,3})==Point3D{2,3,4},"Editor coordinate input mapping");check(EditorCoordinates::engine(EditorCoordinates::display({1,6,3}))==Point3D{1,6,3},"Editor coordinates round trip");
 WorkspaceLayout panes;for(float width:{1280.0f,1600.0f,1920.0f})for(int mode=0;mode<4;++mode){panes.drag(width,mode,-100);check(panes.boundary(width,mode)>=460,"Divider scene lower bound");panes.drag(width,mode,10000);check(width-panes.boundary(width,mode)>=WorkspaceLayout::minimum_panel(mode)-.01f,"Divider panel lower bound");}
 panes.drag(1280,0,700);panes.drag(1280,1,800);check(std::abs(panes.boundary(1280,0)-700)<.01f&&std::abs(panes.boundary(1280,1)-800)<.01f,"Per-mode divider retention");check(std::abs(panes.boundary(1600,0)-875)<.01f,"Divider relative window scaling");
 ArrowEditor editor;check(editor.click({0,0,0})&&!editor.click({2,2,2}),"Editor adjacency");check(editor.click({1,0,0})&&editor.finish(),"Editor path commit");check(!editor.click({0,0,0}),"Editor occupancy");check(Solver::solve(GameState(editor.level())).status==SolveStatus::SOLVED,"Editor real solve");check(editor.erase({1,0,0})&&editor.level().arrows.empty(),"Editor erase");
 std::vector<int> dense_ids;
 for(int id=1;id<=27;++id)dense_ids.push_back(id);
 DependencyGraph dense(dense_ids);
 for(int i=1;i<=6;++i)dense.add_edge(i,21+i);
 auto slots=graph_slots(layout_graph(dense),dense,4);
 check(*std::max_element(slots.counts.begin(),slots.counts.end())<=4&&slots.counts.size()>=7,"Tall layer was not split");
 for(int i=0;i<27;++i)for(int j=0;j<i;++j)
    check(slots.lane[i]!=slots.lane[j]||slots.row[i]!=slots.row[j],"Overlapping slot");
 DependencyGraph chain({3,7,11,19});chain.add_edge(3,7);chain.add_edge(7,11);chain.add_edge(3,19);auto layout=layout_graph(chain);
 check(layout.nodes[0].layer<layout.nodes[1].layer&&layout.nodes[1].layer<layout.nodes[2].layer,"Graph prerequisite layering");
 DependencyGraph cycle({1,2,3});cycle.add_edge(1,2);cycle.add_edge(2,1);cycle.add_edge(2,3);auto cyclic=layout_graph(cycle);
 check(cyclic.nodes[0].cyclic&&cyclic.nodes[1].cyclic&&!cyclic.nodes[2].cyclic,"Graph cycle must not mislabel downstream blocked node");
 check(cyclic.nodes[0].layer==cyclic.nodes[1].layer&&cyclic.nodes[2].layer>cyclic.nodes[0].layer,"Graph SCC condensation layering");
 for(Vector2 window:std::vector<Vector2>{{1100,760},{1280,800},{1600,1000},{1920,1080},{2560,1600}}){
  auto layout=display::Layout::from_window(int(window.x),int(window.y));
  check(std::abs(layout.scale-std::min(window.x/1280,window.y/800))<.0001f,"Uniform window scale");
  for(Vector2 point:std::vector<Vector2>{{0,0},{430,275},{window.x,window.y}}){auto back=layout.physical(layout.logical(point));check(Vector2Distance(back,point)<.001f,"Scaled input round trip");}
  Rectangle button{110,240,190,44};auto mouse=layout.logical(layout.physical({180,260}));check(CheckCollisionPointRec(mouse,button),"Scaled button hitbox mismatch");
 }
 GameState state(prototype_level());CameraController camera(state.level().dimensions);
 const auto home=camera.camera();camera.orbit({100,50});check(Vector3Distance(home.position,camera.camera().position)>1,"orbit");
 for(int i=0;i<90;++i)camera.orbit({40,1000});
 check(std::isfinite(camera.camera().position.x)&&camera.camera().up.y==1,"Full orbit and pitch clamp");
 camera.reset();camera.pan({10,20});check(Vector3Distance(home.target,camera.camera().target)>0.01f,"pan");
 const auto distance=Vector3Distance(camera.camera().position,camera.camera().target);camera.zoom(2);
 check(Vector3Distance(camera.camera().position,camera.camera().target)<distance,"zoom");camera.reset();
 check(Vector3Distance(camera.camera().position,home.position)<0.0001f,"reset");
 Ray ray{{3,10,1},{0,-1,0}};auto hits=MousePicker::hits(ray,state);check(!hits.empty() && hits[0]==2,"ray pick head");
 check(MousePicker::hits({{50,50,50},{1,0,0}},state).empty(),"empty pick");
 auto overlap=prototype_level();overlap.arrows.clear();overlap.dimensions={3,3,3};
 for(int z:{0,2}){ArrowDefinition a;a.id=z+1;a.path={{1,1,z},{0,1,z}};overlap.arrows.push_back(a);}
 const GameState layered(overlap);const auto before=layered.grid().cells();
 const auto stacked=MousePicker::hits({{0.5f,1,10},{0,0,-1}},layered);
 check(stacked==std::vector<int>({3,1}),"depth-sorted internal selection candidates");
 check(layered.grid().cells()==before && layered.consistent(),"picking does not change occupancy");
 // Workspace split changes must preserve the exact projection used for picking.
 for(Vector2 window:std::vector<Vector2>{{1100,760},{1280,800},{1600,900}})for(float split:{.40f,.55f,.65f}){
  Rectangle area{20,144,window.x*split-40,window.y-242};CameraController orbit(state.level().dimensions);
  for(int angle=0;angle<8;++angle){orbit.orbit({60,8});auto view=orbit.camera();float aspect=area.width/area.height;
   if(aspect<1)view.fovy=2*std::atan(std::tan(view.fovy*DEG2RAD/2)/aspect)*RAD2DEG;
   for(const auto& arrow:state.level().arrows){auto head=world(arrow.path.front());auto p=GetWorldToScreenEx(head,view,int(area.width),int(area.height));
    auto hits=MousePicker::hits(SceneViewport::ray({area.x+p.x,area.y+p.y},view,area),state);
    check(std::find(hits.begin(),hits.end(),arrow.id)!=hits.end(),"Workspace split/rotation ray projection mismatch");
   }
  }
 }
 const auto motion=MovementEngine::simulate(state,1);
 // A direct successful motion provides path snapshots for interpolation verification.
 state.remove_arrow(2);const auto valid=MovementEngine::simulate(state,1);check(valid.success,"test fixture");
 for(float t:{0.0f,0.25f,0.5f,0.99f,1.0f,2.3f}){
     auto path=animated_path(valid.trajectory,t);float length=0;
     for(std::size_t i=1;i<path.size();++i)length+=Vector3Distance(path[i-1],path[i]);
     check(std::abs(length-3.0f)<0.0001f,"arc length must be preserved at corners");
 }
 const auto left=animated_path(valid.trajectory,0.99999f),right=animated_path(valid.trajectory,1.0f);
 check(Vector3Distance(left.front(),right.front())<0.0001f,"animation continuous across step boundary");
 check(motion.failure==SimulationFailure::ExternalCollision,"renderer uses same rule result");
 for(Vector2 size:std::vector<Vector2>{{586,600},{766,640},{1066,740}}){
  CameraController orbit({5,5,5});
  for(int angle=0;angle<72;++angle){orbit.orbit({11,0});auto fitted=SceneViewport::fitted(orbit.camera(),{5,5,5},size);
   for(float x:{-0.5f,4.5f})for(float y:{-0.5f,4.5f})for(float z:{-0.5f,4.5f}){auto p=GetWorldToScreenEx({x,y,z},fitted,int(size.x),int(size.y));check(p.x>=0&&p.x<=size.x&&p.y>=0&&p.y<=size.y,"Menu bounds clipped during orbit/resize");}
  }
 }
 auto single=prototype_level();single.arrows.resize(1);GameState pick_state(single);CameraController rotated(single.dimensions);
 for(int i=0;i<36;++i){rotated.orbit({22,0});Rectangle area{20,145,580,340};auto p=GetWorldToScreenEx(world(single.arrows[0].path.front()),rotated.camera(),580,340);auto hits=MousePicker::hits(SceneViewport::ray({p.x+20,p.y+145},rotated.camera(),area),pick_state);check(!hits.empty()&&hits[0]==1,"Viewport picking inconsistent after orbit");}
 std::cout<<"render geometry passed\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
