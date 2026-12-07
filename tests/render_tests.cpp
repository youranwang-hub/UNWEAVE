#include "rendering/prototype.h"
#include "rendering/scene_viewport.h"
#include "raymath.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace unweave;using namespace unweave::view;
int main(){try{
 auto check=[](bool ok,const char*s){if(!ok)throw std::runtime_error(s);};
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
