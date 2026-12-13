#pragma once

#include "raylib.h"
#include "rendering/display_scale.h"
#include "rendering/visual_style.h"

#include <filesystem>

#include <string>

#include <stdexcept>
#include <cstring>
#include <functional>
#include <algorithm>

namespace unweave::view {

struct Theme {Color panel,hover,pressed,disabled,ink,muted,background,border,accent;float roundness=0.22f;};
inline Theme make_theme(bool dark){return dark?Theme{{27,34,49,255},{41,48,73,255},{54,61,94,255},{34,41,57,255},{240,243,250,255},{148,163,186,255},{16,20,31,255},{53,65,86,255},{165,168,250,255}}:Theme{{255,255,255,255},{232,233,250,255},{217,219,245,255},{231,234,242,255},{37,44,64,255},{105,117,141,255},{241,243,249,255},{213,218,230,255},{89,93,206,255}};}
inline Theme theme=make_theme(false);
inline std::function<void()> ui_feedback;
inline void panel(Rectangle r){DrawRectangleRounded(r,theme.roundness*0.35f,8,theme.panel);}
// Logical sizes keep the established 1.35 typography scale. Assets carry real weights.
struct Typography {
    static constexpr int Display=76,Heading=26,Subheading=22,Body=17,Caption=14,Button=17,Label=13,Numeric=18,Code=13;
    static constexpr float tracking=.5f,line_gap=4;
};
enum class TypeRole { Auto, Display, Heading, Subheading, Body, Caption, Button, Label, Numeric, Code };
inline Font ui_font{},heading_font{},brand_font{},brand_small_font{},mono_font{};
inline constexpr float ui_font_scale=1.35f;
inline int ui_font_size(int size){return size>=60?size:int(size*ui_font_scale+0.5f);}
inline bool numeric_text(const char* s){
    bool digit=false;
    for(const unsigned char* p=reinterpret_cast<const unsigned char*>(s);*p;++p){if(*p>=128)return false;digit|=*p>='0'&&*p<='9';}
    return digit;
}
inline Font text_font(const char* s,int size,TypeRole role=TypeRole::Auto){
    if(role==TypeRole::Display||size>=60)return brand_font.texture.id?brand_font:ui_font;
    if(std::strncmp(s,"UNWEAVE",7)==0)return brand_small_font.texture.id?brand_small_font:ui_font;
    if(role==TypeRole::Numeric||role==TypeRole::Code||(role==TypeRole::Auto&&numeric_text(s)))return mono_font.texture.id?mono_font:ui_font;
    if(role==TypeRole::Heading||role==TypeRole::Subheading||role==TypeRole::Button||(role==TypeRole::Auto&&size>=22))return heading_font.texture.id?heading_font:ui_font;
    return ui_font.texture.id?ui_font:GetFontDefault();
}
inline Vector2 ui_measure(const std::string& s,int size,TypeRole role=TypeRole::Auto){return MeasureTextEx(text_font(s.c_str(),size,role),s.c_str(),float(ui_font_size(size)),Typography::tracking);}
inline void ui_text_role(const char* text,int x,int y,int size,Color ink,TypeRole role){DrawTextEx(text_font(text,size,role),text,{float(x),float(y)},float(ui_font_size(size)),Typography::tracking,ink);}
inline void ui_text(const char* text,int x,int y,int size,Color ink){ui_text_role(text,x,y,size,ink,TypeRole::Auto);}
inline void load_ui_font(const std::filesystem::path& root){
    auto dir=root/"data"/"fonts";
    char* text=LoadFileText((dir/"glyphs.txt").string().c_str());int count=0;int* points=LoadCodepoints(text?text:"UNWEAVE",&count);
    auto load=[&](const char* name,int raster,int* glyphs,int n){auto font=LoadFontEx((dir/name).string().c_str(),raster,glyphs,n);if(!font.texture.id||font.texture.id==GetFontDefault().texture.id)throw std::runtime_error(std::string("Required bundled font unavailable: ")+name);SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);return font;};
    try{
        ui_font=load("UnweaveSans-Regular.ttf",72,points,count);
        heading_font=load("UnweaveSans-Semibold.ttf",72,points,count);
        brand_font=load("UnweaveDisplay-Semibold.ttf",160,nullptr,95);
        brand_small_font=load("UnweaveDisplay-Semibold.ttf",64,nullptr,95);
        mono_font=load("UnweaveMono-Regular.ttf",80,nullptr,95);
    }catch(...){UnloadCodepoints(points);if(text)UnloadFileText(text);throw;}
    UnloadCodepoints(points);if(text)UnloadFileText(text);
}
inline void unload_ui_font(){for(auto font:{ui_font,heading_font,brand_font,brand_small_font,mono_font})if(font.texture.id)UnloadFont(font);ui_font=heading_font=brand_font=brand_small_font=mono_font={};}
}

#define DrawText unweave::view::ui_text
