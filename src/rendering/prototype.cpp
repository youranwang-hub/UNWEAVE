#include "rendering/prototype.h"

#include "raymath.h"

#include "rlgl.h"
#include "rendering/theme.h"

#include <algorithm>

#include <cmath>

#include <iostream>

#include <limits>

#include <string>



namespace unweave::view {

Vector3 world(Point3D p){return {static_cast<float>(p.x),static_cast<float>(p.y),static_cast<float>(p.z)};}

std::vector<Vector3> animated_path(const std::vector<std::deque<Point3D>>& frames,float position){

    if(frames.empty())return {};

    position=std::clamp(position,0.0f,static_cast<float>(frames.size()-1));

    const auto t=static_cast<std::size_t>(position);

    if(t+1==frames.size()){

        std::vector<Vector3> result;for(auto p:frames[t])result.push_back(world(p));return result;

    }

    const float alpha=position-static_cast<float>(t);

    std::vector<Vector3> extended{world(frames[t+1].front())};

    for(auto p:frames[t])extended.push_back(world(p));

    auto sample=[&](float s){auto i=static_cast<std::size_t>(std::floor(s));

        if(i+1>=extended.size())return extended.back();

        return Vector3Lerp(extended[i],extended[i+1],s-static_cast<float>(i));};

    const float head=1-alpha,tail=static_cast<float>(frames[t].size())-alpha;

    std::vector<Vector3> result{sample(head)};

    for(int i=static_cast<int>(std::floor(head))+1;static_cast<float>(i)<tail;++i)result.push_back(extended[i]);

    result.push_back(sample(tail));return result;

}

CameraController::CameraController(Point3D d){

    center_={(d.x-1)*0.5f,(d.y-1)*0.5f,(d.z-1)*0.5f};

    home_distance_=static_cast<float>(std::max({d.x,d.y,d.z}))*2.3f;reset();

}

void CameraController::refresh(){

    camera_.position=Vector3Add(camera_.target,{distance_*std::cos(pitch_)*std::sin(yaw_),

        distance_*std::sin(pitch_),distance_*std::cos(pitch_)*std::cos(yaw_)});

}

void CameraController::reset(){yaw_=0.7f;pitch_=0.48f;distance_=home_distance_;

    zoom_goal_=distance_;tracking_=false;camera_={};camera_.target=center_;camera_.up={0,1,0};camera_.fovy=45;camera_.projection=CAMERA_PERSPECTIVE;refresh();}

void CameraController::orbit(Vector2 d){yaw_-=d.x*0.008f;pitch_=std::clamp(pitch_+d.y*0.008f,-1.42f,1.42f);refresh();}

void CameraController::pan(Vector2 d){

    const auto forward=Vector3Normalize(Vector3Subtract(camera_.target,camera_.position));

    const auto right=Vector3Normalize(Vector3CrossProduct(forward,camera_.up));

    const auto up=Vector3Normalize(Vector3CrossProduct(right,forward));

    camera_.target=Vector3Add(camera_.target,Vector3Scale(Vector3Add(Vector3Scale(right,-d.x),Vector3Scale(up,d.y)),distance_*0.0015f));refresh();

}

void CameraController::zoom(float wheel){distance_=std::clamp(distance_*std::exp(-wheel*0.12f),2.0f,80.0f);zoom_goal_=distance_;refresh();}

void CameraController::update(bool enabled){

    const auto mouse=display::mouse();

    const auto delta=tracking_?Vector2Subtract(mouse,previous_mouse_):Vector2{};

    previous_mouse_=mouse;tracking_=true;

    if(enabled && IsWindowFocused()){

        // The movement that brings the pointer to an arrow is not a drag yet.
        if(IsMouseButtonDown(MOUSE_BUTTON_RIGHT)&&!IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))orbit(delta);

        if(IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))pan(delta);

        zoom_goal_=std::clamp(zoom_goal_*std::exp(-GetMouseWheelMove()*0.12f),2.0f,80.0f);

    }

    distance_+=(zoom_goal_-distance_)*(1-std::exp(-12*std::min(GetFrameTime(),0.1f)));refresh();

}



namespace {

float capsule(Ray ray,Vector3 a,Vector3 b,float radius){

    float best=std::numeric_limits<float>::infinity();

    for(auto p:{a,b}){auto hit=GetRayCollisionSphere(ray,p,radius);if(hit.hit)best=std::min(best,hit.distance);}

    const auto axis=Vector3Subtract(b,a);const float length=Vector3Length(axis);

    if(length<0.00001f)return best;

    const auto unit=Vector3Scale(axis,1/length),relative=Vector3Subtract(ray.position,a);

    const float axial=Vector3DotProduct(ray.direction,unit),offset=Vector3DotProduct(relative,unit);

    const auto rd=Vector3Subtract(ray.direction,Vector3Scale(unit,axial));

    const auto ro=Vector3Subtract(relative,Vector3Scale(unit,offset));

    const float aa=Vector3DotProduct(rd,rd),bb=2*Vector3DotProduct(rd,ro),cc=Vector3DotProduct(ro,ro)-radius*radius;

    const float disc=bb*bb-4*aa*cc;

    if(aa>0.000001f && disc>=0){

        for(float t:{(-bb-std::sqrt(disc))/(2*aa),(-bb+std::sqrt(disc))/(2*aa)})

            if(t>=0 && offset+t*axial>=0 && offset+t*axial<=length)best=std::min(best,t);

    }

    return best;

}

std::vector<Vector3> original(const GameState& s,const ArrowDefinition& a){

    std::vector<Vector3> path;

    if(s.arrow(a.id).reversed)for(auto it=a.path.rbegin();it!=a.path.rend();++it)path.push_back(world(*it));

    else for(auto p:a.path)path.push_back(world(p));return path;

}

Color arrow_color(int id){return VisualStyle::identity(id);}
std::pair<Vector3,Vector3> cone(const std::vector<Vector3>& path){

    const auto direction=Vector3Normalize(Vector3Subtract(path[0],path[1]));

    return {Vector3Subtract(path[0],Vector3Scale(direction,VisualStyle::head_back)),Vector3Add(path[0],Vector3Scale(direction,VisualStyle::head_forward))};

}

float cone_hit(Ray ray,const std::vector<Vector3>& path){

    const auto ends=cone(path);const auto axis=Vector3Normalize(Vector3Subtract(ends.second,ends.first));

    const auto reference=std::abs(axis.y)<0.9f?Vector3{0,1,0}:Vector3{1,0,0};

    const auto right=Vector3Normalize(Vector3CrossProduct(axis,reference));const auto up=Vector3CrossProduct(axis,right);

    float distance=std::numeric_limits<float>::infinity();

    for(int i=0;i<16;++i){

        auto point=[&](int k){float angle=static_cast<float>(k)*2*PI/16;

            return Vector3Add(ends.first,Vector3Scale(Vector3Add(Vector3Scale(right,std::cos(angle)),Vector3Scale(up,std::sin(angle))),VisualStyle::head_base));};

        const auto p=point(i),q=point(i+1);

        for(auto hit:{GetRayCollisionTriangle(ray,p,q,ends.second),GetRayCollisionTriangle(ray,q,p,ends.first)})

            if(hit.hit)distance=std::min(distance,hit.distance);

    }return distance;

}

}

std::vector<int> MousePicker::hits(Ray ray,const GameState& state){

    std::vector<std::pair<float,int>> candidates;

    for(const auto& a:state.level().arrows){if(state.arrow(a.id).removed)continue;

        const auto path=original(state,a);float distance=cone_hit(ray,path);

        for(std::size_t i=1;i<path.size();++i)distance=std::min(distance,capsule(ray,path[i-1],path[i],pipe_radius));

        if(std::isfinite(distance))candidates.push_back({distance,a.id});

    }

    std::sort(candidates.begin(),candidates.end());std::vector<int> result;for(auto p:candidates)result.push_back(p.second);return result;

}

namespace {
void tube_segment(Vector3 a,Vector3 b,float r0,float r1,Color color){
 const auto axis=Vector3Normalize(Vector3Subtract(b,a));if(Vector3Distance(a,b)<0.00001f)return;
 const auto u=Vector3Normalize(Vector3CrossProduct(axis,std::abs(axis.y)<0.9f?Vector3{0,1,0}:Vector3{1,0,0}));const auto v=Vector3CrossProduct(axis,u);
 auto radial=[&](float angle){return Vector3Add(Vector3Scale(u,std::cos(angle)),Vector3Scale(v,std::sin(angle)));};
 auto vertex=[&](Vector3 p,Vector3 n){rlNormal3f(n.x,n.y,n.z);rlVertex3f(p.x,p.y,p.z);};
 rlBegin(RL_TRIANGLES);rlColor4ub(color.r,color.g,color.b,color.a);
 for(int i=0;i<24;++i){auto n0=radial(i*2*PI/24),n1=radial((i+1)*2*PI/24);auto p0=Vector3Add(a,Vector3Scale(n0,r0)),p1=Vector3Add(a,Vector3Scale(n1,r0)),q0=Vector3Add(b,Vector3Scale(n0,r1)),q1=Vector3Add(b,Vector3Scale(n1,r1));
 vertex(p0,n0);vertex(p1,n1);vertex(q0,n0);vertex(p1,n1);vertex(q1,n1);vertex(q0,n0);
 }
 for(int i=0;i<24;++i){auto n0=radial(i*2*PI/24),n1=radial((i+1)*2*PI/24);auto normal=Vector3Negate(axis);vertex(a,normal);vertex(Vector3Add(a,Vector3Scale(n1,r0)),normal);vertex(Vector3Add(a,Vector3Scale(n0,r0)),normal);}
 rlEnd();
}
void smooth_sphere(Vector3 p,float radius,Color color){
 auto n=[](float t,float f){return Vector3{std::cos(t)*std::cos(f),std::sin(t),std::cos(t)*std::sin(f)};};
 auto vertex=[&](Vector3 normal){rlNormal3f(normal.x,normal.y,normal.z);auto q=Vector3Add(p,Vector3Scale(normal,radius));rlVertex3f(q.x,q.y,q.z);};
 rlBegin(RL_TRIANGLES);rlColor4ub(color.r,color.g,color.b,color.a);
 for(int j=0;j<12;++j)for(int i=0;i<24;++i){float a=-PI/2+j*PI/12,b=a+PI/12,c=i*2*PI/24,d=c+2*PI/24;vertex(n(a,c));vertex(n(b,c));vertex(n(a,d));vertex(n(a,d));vertex(n(b,c));vertex(n(b,d));}rlEnd();
}
}
void ArrowRenderer::draw(const std::vector<Vector3>& path,Color color,bool highlight,float expansion){

    if(path.size()<2)return;

    const float radius=pipe_radius+expansion;

    if(highlight)color=ColorBrightness(color,0.25f);

    std::vector<Vector3> smooth{path.front()};

    for(std::size_t i=1;i+1<path.size();++i){

        const auto incoming=Vector3Normalize(Vector3Subtract(path[i-1],path[i]));

        const auto outgoing=Vector3Normalize(Vector3Subtract(path[i+1],path[i]));

        const float trim=std::min(VisualStyle::turn,std::min(Vector3Distance(path[i-1],path[i]),Vector3Distance(path[i+1],path[i]))*0.4f);

        const auto a=Vector3Add(path[i],Vector3Scale(incoming,trim)),b=Vector3Add(path[i],Vector3Scale(outgoing,trim));

        smooth.push_back(a);

        for(int k=1;k<=VisualStyle::corner_steps;++k){float t=float(k)/VisualStyle::corner_steps;smooth.push_back(Vector3Add(Vector3Scale(a,(1-t)*(1-t)),Vector3Add(Vector3Scale(path[i],2*t*(1-t)),Vector3Scale(b,t*t))));}

    }

    smooth.push_back(path.back());

    struct Ring{Vector3 center,u,v;};std::vector<Ring> rings;Vector3 old_u{0,1,0};
    for(std::size_t i=0;i<smooth.size();++i){auto tangent=Vector3Normalize(Vector3Subtract(smooth[std::min(i+1,smooth.size()-1)],smooth[i==0?0:i-1]));
        auto u=Vector3Subtract(old_u,Vector3Scale(tangent,Vector3DotProduct(old_u,tangent)));
        if(Vector3Length(u)<0.01f)u=Vector3CrossProduct(tangent,std::abs(tangent.y)<0.9f?Vector3{0,1,0}:Vector3{1,0,0});
        u=Vector3Normalize(u);old_u=u;rings.push_back({smooth[i],u,Vector3CrossProduct(tangent,u)});
    }
    auto normal=[](const Ring& r,int k){float t=k*2*PI/24;return Vector3Add(Vector3Scale(r.u,std::cos(t)),Vector3Scale(r.v,std::sin(t)));};
    auto vertex=[&](const Ring& r,int k){auto n=normal(r,k);auto p=Vector3Add(r.center,Vector3Scale(n,radius));rlNormal3f(n.x,n.y,n.z);rlVertex3f(p.x,p.y,p.z);};
    rlBegin(RL_TRIANGLES);rlColor4ub(color.r,color.g,color.b,color.a);
    for(std::size_t i=1;i<rings.size();++i)for(int k=0;k<24;++k){vertex(rings[i-1],k);vertex(rings[i-1],k+1);vertex(rings[i],k);vertex(rings[i-1],k+1);vertex(rings[i],k+1);vertex(rings[i],k);}rlEnd();
    smooth_sphere(smooth.back(),radius,color);
    const auto ends=cone(path);tube_segment(ends.first,ends.second,VisualStyle::head_base+expansion,VisualStyle::head_tip+expansion,color);



}

struct SceneEffects {
 struct Particle {Vector3 position,velocity;float age=0;};
 const GameController* owner=nullptr;std::vector<bool> removed;std::vector<Particle> particles;
 void update(const GameController& game){
  if(owner!=&game||removed.size()!=game.state().arrows().size()){owner=&game;removed.clear();for(auto a:game.state().arrows())removed.push_back(a.removed);particles.clear();return;}
  for(std::size_t i=0;i<removed.size();++i){if(!removed[i]&&game.state().arrows()[i].removed&&game.animation().result().success){auto p=world(game.state().level().arrows[i].path.front());for(const auto& trace:game.animation().result().member_trajectories)if(trace.arrow_id==game.state().level().arrows[i].id&&!trace.frames.empty())p=world(trace.frames.back().back());for(int k=0;k<VisualStyle::particle_count&&particles.size()<VisualStyle::particle_limit;++k){float angle=k*2.399963f;particles.push_back({p,{0.4f*std::cos(angle),0.15f+0.025f*k,0.4f*std::sin(angle)},0});}}removed[i]=game.state().arrows()[i].removed;}
  float dt=game.paused()?0:std::min(GetFrameTime(),0.05f);for(auto& p:particles){p.age+=dt;p.position=Vector3Add(p.position,Vector3Scale(p.velocity,dt));}particles.erase(std::remove_if(particles.begin(),particles.end(),[](const auto& p){return p.age>VisualStyle::particle_life;}),particles.end());
 }
 void draw()const{rlDisableDepthMask();for(const auto& p:particles)DrawSphere(p.position,0.035f*(1-p.age/VisualStyle::particle_life),Fade(theme.accent,1-p.age/VisualStyle::particle_life));rlEnableDepthMask();}
};
namespace {
void mechanism_markers(const GameState& state,const ArrowDefinition& arrow,const std::vector<Vector3>& path){
 if(arrow.reversible){auto end=path.back();auto axis=Vector3Normalize(Vector3Subtract(path.back(),path[path.size()-2]));tube_segment(end,Vector3Add(end,Vector3Scale(axis,0.18f)),0.12f,0.01f,theme.accent);}
 if(arrow.symbiosis_group){auto p=path[path.size()/2];DrawCircle3D(p,0.235f,{1,0,0},90,theme.accent);DrawCircle3D(Vector3Add(p,{0,0.08f,0}),0.235f,{1,0,0},90,theme.accent);}
 if(!arrow.key_ids.empty()){bool locked=false;for(int key:arrow.key_ids)locked|=!state.arrow(key).removed;auto p=path.front();Color c=locked?Color{199,153,101,255}:theme.accent;DrawCubeWiresV(Vector3Add(p,{0,0.32f,0}),{0.22f,0.19f,0.12f},c);DrawCircle3D(Vector3Add(p,{0,0.46f,0}),0.095f,{1,0,0},90,c);}
}
}
void SceneRenderer::release_shader(){
    if(sculpture.id&&sculpture.id!=rlGetShaderIdDefault())UnloadShader(sculpture);
    sculpture={};
}
void SceneRenderer::draw(const GameController& game,const Camera3D& camera,int hover,bool xray,bool dark,bool labels)const{

    const auto& state=game.state();const auto& animation=game.animation();

    theme=make_theme(dark);if(!effects_)effects_=std::make_shared<SceneEffects>();effects_->update(game);
    BeginMode3D(camera);

    const auto d=state.level().dimensions;

    DrawCubeWiresV({(d.x-1)*0.5f,(d.y-1)*0.5f,(d.z-1)*0.5f},{static_cast<float>(d.x),static_cast<float>(d.y),static_cast<float>(d.z)},Fade(dark?VisualStyle::boundary_night:VisualStyle::boundary_day,dark?VisualStyle::boundary_dark:VisualStyle::boundary_light));

    if(state.level().rules.restricted_exits)for(const auto& exit:state.level().exits){

        const auto normal=world(direction_vector(exit.outward));

        const auto position=Vector3Add(world(exit.cell),Vector3Scale(normal,0.5f));

        DrawCubeWiresV(position,{normal.x!=0?0.02f:0.85f,normal.y!=0?0.02f:0.85f,normal.z!=0?0.02f:0.85f},{66,166,177,255});

    }

    for(int x=0;x<d.x;++x)for(int z=0;z<d.z;++z)DrawSphere({static_cast<float>(x),-0.5f,static_cast<float>(z)},0.025f,Color{183,190,186,255});

    struct Item{int id;std::vector<Vector3> path;Color color;float distance;bool selected;};

    std::vector<Item> opaque,transparent;

    for(const auto& a:state.level().arrows){if(state.arrow(a.id).removed)continue;

        auto path=original(state,a);bool active=false;

        if(game.busy())for(const auto& trace:animation.result().member_trajectories)if(trace.arrow_id==a.id){

            active=true;

            if(animation.result().success)path=animated_path(trace.frames,animation.step_position());

            else {const auto delta=Vector3Normalize(Vector3Subtract(path[0],path[1]));

                for(auto& p:path)p=Vector3Add(p,Vector3Scale(delta,animation.rebound()));}

        }

        auto color=arrow_color(a.id);

        if(game.busy() && animation.result().blocking_arrow==a.id)color={224,93,87,255};

        Item item{a.id,path,color,Vector3Distance(camera.position,path[0]),a.id==hover||active};

        if(xray && !item.selected){item.color.a=55;transparent.push_back(std::move(item));}else opaque.push_back(std::move(item));

    }


    if(!sculpture.id){
        const char* vertex=R"(#version 330
in vec3 vertexPosition;in vec2 vertexTexCoord;in vec3 vertexNormal;in vec4 vertexColor;
uniform mat4 mvp;uniform mat4 matModel;uniform mat4 matNormal;
out vec3 normal;out vec3 position;out vec4 tint;
void main(){normal=vertexNormal;position=vertexPosition;tint=vertexColor;gl_Position=mvp*vec4(vertexPosition,1);})";
        const char* fragment=R"(#version 330
in vec3 normal;in vec3 position;in vec4 tint;uniform vec3 eye;uniform vec3 keyLight;uniform vec4 lighting;uniform vec2 softLight;uniform vec4 colDiffuse;out vec4 finalColor;
void main(){vec3 n=normalize(normal);vec3 l=normalize(keyLight);vec3 v=normalize(eye-position);float diffuse=max((dot(n,l)+softLight.y)/(1.0+softLight.y),0.0);float spec=pow(max(dot(n,normalize(l+v)),0.0),lighting.w)*lighting.z;float fill=max(dot(n,normalize(vec3(0.7,0.3,-0.8))),0.0);vec3 color=tint.rgb*colDiffuse.rgb*(lighting.x+lighting.y*diffuse+softLight.x*fill)+vec3(spec);finalColor=vec4(color,tint.a*colDiffuse.a);})";
        sculpture=LoadShaderFromMemory(vertex,fragment);
        eye_loc=GetShaderLocation(sculpture,"eye");
        key_loc=GetShaderLocation(sculpture,"keyLight");
        lighting_loc=GetShaderLocation(sculpture,"lighting");
        soft_loc=GetShaderLocation(sculpture,"softLight");
    }
    SetShaderValue(sculpture,eye_loc,&camera.position,SHADER_UNIFORM_VEC3);
    SetShaderValue(sculpture,key_loc,&VisualStyle::key_light,SHADER_UNIFORM_VEC3);
    SetShaderValue(sculpture,lighting_loc,&VisualStyle::lighting,SHADER_UNIFORM_VEC4);
    const Vector2 soft{VisualStyle::fill_light,VisualStyle::wrapped_diffuse};SetShaderValue(sculpture,soft_loc,&soft,SHADER_UNIFORM_VEC2);
    BeginShaderMode(sculpture);
    for(const auto& item:opaque){if(item.selected){rlDrawRenderBatchActive();rlSetCullFace(RL_CULL_FACE_FRONT);ArrowRenderer::draw(item.path,theme.accent,false,VisualStyle::outline);rlDrawRenderBatchActive();rlSetCullFace(RL_CULL_FACE_BACK);}ArrowRenderer::draw(item.path,item.color,item.selected);}

    std::sort(transparent.begin(),transparent.end(),[](const auto&a,const auto&b){return a.distance>b.distance;});

    rlDisableDepthMask();for(const auto& item:transparent)ArrowRenderer::draw(item.path,item.color,false);rlEnableDepthMask();

    EndShaderMode();
    for(const auto& item:opaque){auto a=std::find_if(state.level().arrows.begin(),state.level().arrows.end(),[&](const auto& a){return a.id==item.id;});mechanism_markers(state,*a,item.path);}
    if(state.level().rules.restricted_exits){rlDisableDepthMask();for(int axis=0;axis<3;++axis)for(int face=0;face<2;++face){float edge=face?(axis==0?d.x:axis==1?d.y:d.z)-0.5f:-0.5f;float eye=axis==0?camera.position.x:axis==1?camera.position.y:camera.position.z;if((face&&eye>edge)||(!face&&eye<edge))continue;int u=(axis+1)%3,v=(axis+2)%3;int dims[]={d.x,d.y,d.z};for(int k=0;k<=dims[u];++k){float a[3]={},b[3]={};a[axis]=b[axis]=edge;a[u]=b[u]=k-0.5f;a[v]=-0.5f;b[v]=dims[v]-0.5f;DrawLine3D({a[0],a[1],a[2]},{b[0],b[1],b[2]},Fade(theme.border,0.45f));}for(int k=0;k<=dims[v];++k){float a[3]={},b[3]={};a[axis]=b[axis]=edge;a[v]=b[v]=k-0.5f;a[u]=-0.5f;b[u]=dims[u]-0.5f;DrawLine3D({a[0],a[1],a[2]},{b[0],b[1],b[2]},Fade(theme.border,0.45f));}}rlEnableDepthMask();}
    effects_->draw();
    EndMode3D();

    if(!labels)return;
    // Labels use the same world coordinates as picking and geometry.

    for(const auto& a:state.level().arrows)if(!state.arrow(a.id).removed && a.id==hover){

        const auto head=world(state.arrow(a.id).reversed?a.path.back():a.path.front());
        const auto p=GetWorldToScreen(head,camera);

        if(Vector3DotProduct(Vector3Subtract(head,camera.position),Vector3Subtract(camera.target,camera.position))<=0)continue;

        auto label=std::to_string(a.id)+(a.symbiosis_group?" [G"+std::to_string(*a.symbiosis_group)+"]":"");

        if(a.reversible)label+=state.arrow(a.id).reversed?" [R*]":" [R]";

        if(!a.key_ids.empty()){label+=" [K";for(int key:a.key_ids)label+=std::to_string(key)+",";label.back()=']';}

        DrawText(label.c_str(),static_cast<int>(p.x)+12,static_cast<int>(p.y)-22,16,dark?Color{221,230,224,255}:Color{74,85,86,255});

    }

}

int run_prototype(int argc,char** argv){

    const bool smoke=argc>1 && std::string(argv[1])=="--smoke";

    SetConfigFlags(FLAG_MSAA_4X_HINT|FLAG_WINDOW_RESIZABLE|FLAG_WINDOW_HIGHDPI|(smoke?FLAG_WINDOW_HIDDEN:0));

    InitWindow(1280,800,"UNWEAVE - 3D Prototype");

    if(!IsWindowReady())return 1;

    SetWindowMinSize(960,600);SetExitKey(KEY_NULL);SetTargetFPS(smoke?0:60);

    GameController game;CameraController camera(game.state().level().dimensions);SceneRenderer scene;

    bool xray=false;std::size_t cycle=0;Vector2 last_mouse{};int frame=0;bool smoke_ok=true;

    while(!WindowShouldClose()){

        const float dt=smoke?1.0f/60:std::min(GetFrameTime(),0.05f);

        camera.update();bool exit_requested=false;

        // The key queue also preserves a press+release delivered within one frame.

        for(int key=GetKeyPressed();key!=0;key=GetKeyPressed()) {

            if(key==KEY_X)xray=!xray;

            if(key==KEY_N)game.reset();

            if(key==KEY_F)camera.reset();

            if(key==KEY_ESCAPE)exit_requested=true;

            if(key==KEY_TAB && xray)++cycle;

        }

        if(exit_requested)break;

        const auto mouse=display::mouse();if(Vector2Distance(mouse,last_mouse)>2)cycle=0;last_mouse=mouse;

        const auto hits=MousePicker::hits(GetScreenToWorldRay(mouse,camera.camera()),game.state());

        const int hover=hits.empty()?0:hits[xray?cycle%hits.size():0];

        if(!game.busy() && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && mouse.y>100 && mouse.y<display::height()-85 && hover)

            game.request_extract(hover);

        if(smoke){

            if(frame==2){smoke_ok&=game.request_extract(1);smoke_ok&=!game.animation().result().success;}

            if(frame==45)smoke_ok&=game.request_extract(2);

            if(frame==95)smoke_ok&=game.request_extract(1);

            if(frame==170)smoke_ok&=game.request_extract(3);

            if(frame==1){auto p=GetWorldToScreen(world({3,2,1}),camera.camera());

                auto ids=MousePicker::hits(GetScreenToWorldRay(p,camera.camera()),game.state());

                smoke_ok&=std::find(ids.begin(),ids.end(),2)!=ids.end();}

        }

        game.update(dt);

        BeginDrawing();ClearBackground({243,241,234,255});

        scene.draw(game,camera.camera(),hover,xray);

        DrawRectangle(0,0,display::width(),92,{243,241,234,245});

        DrawText("UNWEAVE",30,21,30,{48,65,65,255});DrawText("3D PROTOTYPE / PHASE 06",232,31,16,{115,127,123,255});

        DrawText(game.message().c_str(),30,64,19,{68,85,82,255});

        DrawRectangle(0,display::height()-78,display::width(),78,{243,241,234,245});

        DrawText("LMB extract   RMB drag orbit   MMB drag pan   Wheel zoom   F reset camera",30,display::height()-61,18,{68,85,82,255});

        DrawText(xray?"X-ray ON / TAB cycles arrows under cursor   N restart   Esc exit":"X toggle X-ray   N restart   Esc exit   [G] synchronized pair",30,display::height()-32,18,{105,119,114,255});

        if(hover)DrawText(TextFormat("Arrow %i",hover),display::width()-145,30,20,{68,85,82,255});

        EndDrawing();

        if(smoke && frame==240){smoke_ok&=game.complete()&&game.state().consistent();

            std::cout<<"graphics_smoke complete="<<game.complete()<<" consistent="<<game.state().consistent()<<" passed="<<smoke_ok<<'\n';break;}

        ++frame;

    }

    if(smoke && frame<240)smoke_ok=false;

    SceneRenderer::release_shader();CloseWindow();return smoke&&!smoke_ok?1:0;

}

}

