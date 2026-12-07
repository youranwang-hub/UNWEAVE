#pragma once

#include "raylib.h"
#include "rendering/visual_style.h"

#include <filesystem>

#include <string>

#include <stdexcept>
#include <cstring>
#include <functional>
#include <algorithm>

namespace unweave::view {

struct Theme {Color panel,hover,pressed,disabled,ink,muted,background,border,accent;float roundness=0.22f;};
inline Theme make_theme(bool dark){return dark?Theme{{49,60,61,255},{66,86,82,255},{81,108,97,255},{43,50,51,255},{229,235,226,255},{155,174,166,255},{30,39,40,255},{87,108,101,255},{169,193,162,255}}:Theme{{231,235,225,255},{212,224,209,255},{190,210,190,255},{235,235,228,255},{43,62,57,255},{104,125,114,255},{245,243,235,255},{179,193,176,255},{88,125,104,255}};}
inline Theme theme=make_theme(false);
inline std::function<void()> ui_feedback;
inline bool ui_button_surface(Rectangle r,bool enabled=true){
 bool hover=CheckCollisionPointRec(GetMousePosition(),r);Color fill=enabled?(hover?(IsMouseButtonDown(MOUSE_BUTTON_LEFT)?theme.pressed:theme.hover):theme.panel):theme.disabled;
 DrawRectangleRounded(r,theme.roundness,8,fill);if(hover&&enabled)DrawRectangleRoundedLinesEx(r,theme.roundness,8,1,theme.border);
 bool clicked=enabled&&hover&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);if(clicked&&ui_feedback)ui_feedback();

 return clicked;
}
inline void panel(Rectangle r){DrawRectangleRounded(r,theme.roundness*0.35f,8,theme.panel);}
inline Font ui_font{};

inline void load_ui_font(const std::filesystem::path& root){

    auto path=root/"data"/"fonts"/"NotoSansSC.ttf";

    if(!std::filesystem::exists(path))path=std::filesystem::path("C:/Windows/Fonts/msyh.ttc");
    auto glyphpath=root/"data"/"fonts"/"glyphs.txt";

    char* text=LoadFileText(glyphpath.string().c_str());int count=0;int* points=LoadCodepoints(text?text:"UNWEAVE",&count);

    int byteCount=0;unsigned char* bytes=LoadFileData(path.string().c_str(),&byteCount);
    if(!bytes)throw std::runtime_error("Chinese font unavailable");
    if(byteCount>16 && std::memcmp(bytes,"ttcf",4)==0){
        auto big=[&](int i){return (unsigned(bytes[i])<<24)|(unsigned(bytes[i+1])<<16)|(unsigned(bytes[i+2])<<8)|bytes[i+3];};
        unsigned offset=big(12);if(offset+12>unsigned(byteCount))throw std::runtime_error("Invalid font collection");
        unsigned tables=(unsigned(bytes[offset+4])<<8)|bytes[offset+5];unsigned header=12+tables*16;
        if(offset+header>unsigned(byteCount))throw std::runtime_error("Invalid font tables");
        std::memmove(bytes,bytes+offset,header);
    }
    ui_font=LoadFontFromMemory(".ttf",bytes,byteCount,32,points,count);UnloadFileData(bytes);UnloadCodepoints(points);if(text)UnloadFileText(text);

    if(ui_font.texture.id==0)throw std::runtime_error("Cannot load Chinese UI font");SetTextureFilter(ui_font.texture,TEXTURE_FILTER_BILINEAR);

}

inline void unload_ui_font(){UnloadFont(ui_font);}

inline void ui_text(const char* text,int x,int y,int size,Color ink){DrawTextEx(ui_font.texture.id?ui_font:GetFontDefault(),text,{static_cast<float>(x),static_cast<float>(y)},static_cast<float>(size),0.5f,ink);}

inline bool ui_button(Rectangle r,const std::string& label,bool enabled=true,int size=VisualStyle::body_size){bool clicked=ui_button_surface(r,enabled);ui_text(label.c_str(),int(r.x)+14,int(r.y)+(int(r.height)-size)/2,size,enabled?theme.ink:theme.muted);return clicked;}

}

#define DrawText unweave::view::ui_text

