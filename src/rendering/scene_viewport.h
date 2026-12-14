#pragma once
#include "rendering/prototype.h"
#include "raymath.h"
#include "rendering/theme.h"
#include <algorithm>
#include <cmath>
namespace unweave::view {
// A self-contained framebuffer: projection and picking share its logical dimensions.
class SceneViewport {
    RenderTexture2D texture_{};
public:
    static Color stage(bool dark){
        return dark?Color{39,43,74,255}:Color{222,226,252,255};
    }
    void release(){if(texture_.id){UnloadRenderTexture(texture_);texture_={};}}
    ~SceneViewport(){if(IsWindowReady())release();}
    void draw(const SceneRenderer& renderer,const GameController& game,Camera3D camera,Rectangle area,int selected,bool xray,bool dark,bool fit=false,const std::function<void()>& overlay={}){
        int w=std::max(1,static_cast<int>(area.width))*2,h=std::max(1,static_cast<int>(area.height))*2;
        if(texture_.texture.width!=w||texture_.texture.height!=h){release();texture_=LoadRenderTexture(w,h);SetTextureFilter(texture_.texture,TEXTURE_FILTER_BILINEAR);}
        if(fit)camera=fitted(camera,game.state().level().dimensions,{float(w),float(h)});
        BeginTextureMode(texture_);ClearBackground(fit?stage(dark):make_theme(dark).panel);
        if(fit){
            Vector2 center{w*.5f,h*.5f};
            float unit=float(std::min(w,h));
            for(int i=0;i<3;++i){
                float r=unit*(.32f+i*.08f);
                DrawRing(center,r-2,r,0,360,200,Fade(theme.accent,.17f));
                float angle=float(GetTime())*.08f+i*2.2f;
                DrawCircleV({center.x+r*std::cos(angle),center.y+r*std::sin(angle)},6,theme.accent);
            }
        }
        renderer.draw(game,camera,selected,xray,dark,false);if(overlay){BeginMode3D(camera);overlay();EndMode3D();}EndTextureMode();display::restore_target();
        DrawTexturePro(texture_.texture,{0,0,float(w),-float(h)},area,{0,0},0,WHITE);
    }
    static Camera3D fitted(Camera3D camera,Point3D d,Vector2 size){
        float radius=Vector3Length({float(d.x),float(d.y),float(d.z)})*0.5f+0.45f;
        float half=camera.fovy*DEG2RAD*0.5f;half=std::min(half,std::atan(std::tan(half)*size.x/size.y));
        camera.position=Vector3Add(camera.target,Vector3Scale(Vector3Normalize(Vector3Subtract(camera.position,camera.target)),radius/std::sin(half)*1.08f));return camera;
    }
    static Ray ray(Vector2 mouse,Camera3D camera,Rectangle area){return GetScreenToWorldRayEx({mouse.x-area.x,mouse.y-area.y},camera,int(area.width),int(area.height));}
};
}
