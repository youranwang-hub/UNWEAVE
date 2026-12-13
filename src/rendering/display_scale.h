#pragma once
#include "raylib.h"
#include <algorithm>
#include <cmath>

namespace unweave::view::display {
struct Layout {
    int width=1280,height=800;
    float scale=1;
    static Layout from_window(int width,int height){
        width=std::max(1,width);height=std::max(1,height);
        float scale=std::min(width/1280.0f,height/800.0f);
        return {std::max(1,int(std::round(width/scale))),std::max(1,int(std::round(height/scale))),scale};
    }
    Vector2 logical(Vector2 physical)const{return {physical.x/scale,physical.y/scale};}
    Vector2 physical(Vector2 logical)const{return {logical.x*scale,logical.y*scale};}
};
inline Layout layout;
inline bool active=false;
inline RenderTexture2D* target=nullptr;
inline int width(){return active?layout.width:GetScreenWidth();}
inline int height(){return active?layout.height:GetScreenHeight();}
inline Vector2 mouse(){return active?layout.logical(GetMousePosition()):GetMousePosition();}
inline Vector2 mouse_delta(){return active?layout.logical(GetMouseDelta()):GetMouseDelta();}
inline int mouse_x(){return int(mouse().x);}
inline int mouse_y(){return int(mouse().y);}
inline void scissor(int x,int y,int w,int h){
    float s=active?layout.scale:1;
    BeginScissorMode(int(std::floor(x*s)),int(std::floor(y*s)),int(std::ceil(w*s)),int(std::ceil(h*s)));
}
// Nested 3D viewports must restore the UI framebuffer and its logical projection.
inline void restore_target(){if(target){BeginTextureMode(*target);Camera2D camera{};camera.zoom=layout.scale;BeginMode2D(camera);}}
class Canvas {
    RenderTexture2D texture_{};
public:
    void prepare(){layout=Layout::from_window(GetScreenWidth(),GetScreenHeight());active=true;}
    void begin(){
        int w=GetRenderWidth(),h=GetRenderHeight();
        if(texture_.texture.width!=w||texture_.texture.height!=h){release_texture();texture_=LoadRenderTexture(w,h);SetTextureFilter(texture_.texture,TEXTURE_FILTER_BILINEAR);}
        target=&texture_;restore_target();
    }
    void end(){
        EndMode2D();EndTextureMode();target=nullptr;
        DrawTexturePro(texture_.texture,{0,0,float(texture_.texture.width),-float(texture_.texture.height)},
            {0,0,float(GetScreenWidth()),float(GetScreenHeight())},{0,0},0,WHITE);
    }
    void release_texture(){if(texture_.id){UnloadRenderTexture(texture_);texture_={};}}
    void release(){target=nullptr;active=false;release_texture();}
};
}
