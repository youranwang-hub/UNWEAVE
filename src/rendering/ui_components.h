#pragma once
#include "rendering/theme.h"
#include <unordered_map>
#include <cmath>
#include "rendering/line_icons.h"
#include <vector>

namespace unweave::view::ui {
struct Tokens {
    static constexpr float radius=8, large_radius=11, border=1, transition=18;
    static constexpr int tiny=12, caption=14, body=17, heading=26, brand=76;
    static constexpr float space=8, inset=24, header=76, control=40;
};
enum class Button { Primary, Secondary, Ghost, Text=Ghost, Icon, Danger };
inline Rectangle input_clip{0,0,100000,100000};
inline bool blocked=false;
inline bool pointer_captured=false;
// Opt-in treatment for the Sandbox. Other screens retain their established style.
inline bool glass_style=false;
struct GlassScope { bool previous=glass_style; GlassScope(){glass_style=true;} ~GlassScope(){glass_style=previous;} };
inline std::string active_control;
inline float delta=1.0f/60;
struct FocusItem{std::string key;Rectangle area;};
inline std::vector<FocusItem> focus_items;
inline std::string focused_control,tip_key,tip_text,previous_tip;
inline bool keyboard_focus=false;
inline float tip_age=0;
inline Rectangle tip_area{};
inline bool inside_clip(Rectangle r){constexpr float epsilon=.5f;return r.x>=input_clip.x-epsilon&&r.y>=input_clip.y-epsilon&&r.x+r.width<=input_clip.x+input_clip.width+epsilon&&r.y+r.height<=input_clip.y+input_clip.height+epsilon;}
inline void focus_item(const std::string& key,Rectangle r,bool enabled){if(enabled&&!blocked&&inside_clip(r))focus_items.push_back({key,r});}
inline bool focus_activate(const std::string& key){return !blocked&&!pointer_captured&&keyboard_focus&&focused_control==key&&IsKeyPressed(KEY_ENTER);}
inline void focus_ring(const std::string& key,Rectangle r,Color color=theme.accent){if(!blocked&&keyboard_focus&&focused_control==key){Rectangle ring{r.x+2,r.y+2,r.width-4,r.height-4};DrawRectangleRoundedLinesEx(ring,std::min(1.0f,12/std::max(1.0f,r.height)),12,1.5f,color);}}
inline void tooltip(Rectangle r,const std::string& key,const std::string& message){if(!blocked&&!pointer_captured&&inside_clip(r)&&CheckCollisionPointRec(display::mouse(),r)){tip_key=key;tip_text=message;tip_area=r;}}

inline std::unordered_map<std::string,float> motions;
inline void frame(float dt){
    pointer_captured=false;SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    delta=std::clamp(dt,0.0f,0.1f);input_clip={0,0,100000,100000};blocked=false;
    bool pointer_on_controls=false;for(const auto& item:focus_items)pointer_on_controls|=CheckCollisionPointRec(display::mouse(),item.area);
    if(IsKeyPressed(KEY_TAB)&&!focus_items.empty()&&(pointer_on_controls||keyboard_focus)){
        int index=-1;for(int i=0;i<int(focus_items.size());++i)if(focus_items[i].key==focused_control)index=i;
        int direction=IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT)?-1:1;
        index=index<0?(direction>0?0:int(focus_items.size())-1):(index+direction+int(focus_items.size()))%int(focus_items.size());
        focused_control=focus_items[index].key;keyboard_focus=true;
    }
    if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT))keyboard_focus=false;
    focus_items.clear();tip_key.clear();tip_text.clear();
    if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&!IsMouseButtonReleased(MOUSE_BUTTON_LEFT))active_control.clear();
}
inline bool over(Rectangle r){return !blocked&&!pointer_captured&&CheckCollisionPointRec(display::mouse(),r)&&CheckCollisionPointRec(display::mouse(),input_clip);}
inline float ease(const std::string& id,float target){auto& v=motions[id];v+=(target-v)*(1-std::exp(-Tokens::transition*delta));return v;}
inline Color mix(Color a,Color b,float t){return {static_cast<unsigned char>(a.r+(b.r-a.r)*t),static_cast<unsigned char>(a.g+(b.g-a.g)*t),static_cast<unsigned char>(a.b+(b.b-a.b)*t),255};}
inline void box(Rectangle r,Color fill,float radius=Tokens::radius){DrawRectangleRounded(r,std::min(1.0f,2*radius/std::max(1.0f,std::min(r.width,r.height))),12,fill);}
inline void outline(Rectangle r,Color c){DrawRectangleRoundedLinesEx(r,std::min(1.0f,2*Tokens::radius/std::max(1.0f,std::min(r.width,r.height))),12,1,c);}
inline void glass_surface(Rectangle r,Color tint,float radius=14,bool raised=true){
    bool dark=theme.background.r<50;
    if(raised){box({r.x,r.y+3,r.width,r.height},Fade(theme.ink,dark?.09f:.035f),radius);box({r.x,r.y+1,r.width,r.height},Fade(theme.accent,.035f),radius);}
    box(r,Fade(tint,dark?.87f:.88f),radius);
    float rounding=std::min(1.0f,2*radius/std::max(1.0f,std::min(r.width,r.height)));
    DrawRectangleRoundedLinesEx(r,rounding,20,1, mix(theme.border,theme.panel,dark?.22f:.50f));
    Rectangle inner{r.x+1,r.y+1,r.width-2,r.height-2};
    DrawRectangleRoundedLinesEx(inner,rounding,20,1,Fade(WHITE,dark?.025f:.62f));
}
inline void text(const std::string& s,float x,float y,int size=Tokens::body,Color c=theme.ink){if(y<input_clip.y||y+ui_font_size(size)>input_clip.y+input_clip.height)return;ui_text(s.c_str(),int(x),int(y),size,c);}
inline void label(const std::string& s,float x,float y){text(s,x,y,Tokens::caption,theme.muted);}
inline Color danger_ink(){return theme.background.r<50?Color{239,157,164,255}:Color{163,49,69,255};}
inline Color danger_fill(){return mix(theme.panel,danger_ink(),.08f);}
inline bool button(Rectangle r,const std::string& s,Button style=Button::Secondary,bool enabled=true,const std::string& id="",bool selected=false){
    std::string key=id.empty()?s+std::to_string(int(r.x))+":"+std::to_string(int(r.y)):id;
    focus_item(key,r,enabled);bool hover=enabled&&inside_clip(r)&&over(r);
    if(hover&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){active_control=key;focused_control=key;}
    float h=ease(key+":hover",hover?1.0f:0.0f),press=ease(key+":press",hover&&IsMouseButtonDown(MOUSE_BUTTON_LEFT)?1.0f:0.0f);
    bool ghost=style==Button::Ghost||style==Button::Icon;
    Color ink=style==Button::Primary?theme.background:style==Button::Danger?danger_ink():theme.ink;
    Color fill=style==Button::Primary?theme.accent:style==Button::Danger?danger_fill():selected?theme.hover:theme.panel;
    if(!enabled){fill=theme.disabled;ink=theme.muted;}
    else{fill=mix(fill,style==Button::Primary?mix(theme.accent,theme.ink,.12f):style==Button::Danger?mix(danger_fill(),danger_ink(),.12f):theme.hover,h);fill=mix(fill,style==Button::Primary?mix(theme.accent,theme.ink,.2f):theme.pressed,press*.65f);}
    if(ghost){if(h>.01f||selected)box(r,Fade(theme.hover,selected?1:h),12);ink=enabled?(selected||hover?theme.accent:theme.muted):theme.muted;}
    else if(glass_style){
        if(style==Button::Primary){box({r.x,r.y+2,r.width,r.height},Fade(theme.accent,enabled?.16f:.03f),14);box(r,fill,14);DrawLineEx({r.x+15,r.y+1},{r.x+r.width-15,r.y+1},1,Fade(WHITE,enabled?.20f:.08f));}
        else glass_surface(r,enabled?mix(fill,theme.panel,.15f):mix(theme.background,theme.panel,.48f),12,enabled);
    }else box(r,fill,style==Button::Primary?Tokens::large_radius:Tokens::radius);
    if((style==Button::Secondary||style==Button::Danger)&&(!glass_style||hover||selected||style==Button::Danger))outline(r,style==Button::Danger?mix(theme.border,danger_ink(),.4f):mix(theme.border,theme.accent,std::max(h*.6f,selected?.7f:0.0f)));
    int size=Tokens::body;while(size>12&&ui_measure(s,size,TypeRole::Button).x>r.width-32)--size;
    auto measured=ui_measure(s,size,TypeRole::Button);if(r.y>=input_clip.y&&r.y+r.height<=input_clip.y+input_clip.height)ui_text_role(s.c_str(),int(r.x+(r.width-measured.x)/2),int(r.y+(r.height-ui_font_size(size))/2),size,ink,TypeRole::Button);
    if(enabled)focus_ring(key,r,style==Button::Primary?theme.background:theme.accent);
    bool clicked=hover&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&active_control==key;
    clicked=clicked||(enabled&&inside_clip(r)&&focus_activate(key));if(clicked&&ui_feedback)ui_feedback();return clicked;
}
inline bool icon_button(Rectangle r,Icon icon,const std::string& hint,bool enabled=true,const std::string& id="",bool selected=false){
    std::string key=id.empty()?"icon:"+hint:id;bool hit=button(r,"",Button::Icon,enabled,key,selected);
    draw_icon(icon,{r.x+r.width/2,r.y+r.height/2},enabled&&(selected||over(r))?theme.accent:theme.muted);
    tooltip(r,key,hint);return hit;
}
// Compact glass dock controls share the same hit regions and keyboard handling as icons.
inline bool dock_icon(Rectangle r,Icon icon,const std::string& hint,bool enabled=true,const std::string& id="",bool selected=false){
    auto key=id.empty()?"icon:"+hint:id;
    float h=ease(key+":dock",enabled&&over(r)?1.f:0.f);
    Color fill=mix(theme.panel,theme.accent,selected?.26f:.025f+.13f*h);
    glass_surface(r,enabled?fill:theme.disabled,r.height/2,false);
    return icon_button(r,icon,hint,enabled,key,selected);
}
inline bool action_button(Rectangle r,Icon icon,const std::string& label,bool enabled=true,const std::string& id=""){
    auto key=id.empty()?"action:"+label:id;bool hit=button(r,"",Button::Primary,enabled,key);
    int size=Tokens::body;while(size>12&&ui_measure(label,size,TypeRole::Button).x+28>r.width-32)--size;
    auto width=ui_measure(label,size,TypeRole::Button).x;float start=r.x+(r.width-width-28)/2;
    draw_icon(icon,{start+10,r.y+r.height/2},enabled?theme.background:theme.muted);
    if(inside_clip(r))ui_text_role(label.c_str(),int(start+28),int(r.y+(r.height-ui_font_size(size))/2),size,enabled?theme.background:theme.muted,TypeRole::Button);return hit;
}
inline void end_frame(){
    if(!tip_key.empty()){if(previous_tip==tip_key)tip_age+=delta;else{previous_tip=tip_key;tip_age=0;}}
    else{previous_tip.clear();tip_age=0;}
    if(tip_age>.35f&&!tip_text.empty()){
        auto measured=ui_measure(tip_text,13);float w=std::min(float(display::width()-24),measured.x+24),h=float(ui_font_size(13)+20);
        float x=std::clamp(tip_area.x+tip_area.width/2-w/2,12.0f,float(display::width())-w-12),y=tip_area.y-h-8;if(y<8)y=tip_area.y+tip_area.height+8;
        Rectangle r{x,y,w,h};box(r,theme.ink,6);ui_text(tip_text.c_str(),int(x+12),int(y+10),13,theme.panel);
    }
    bool found=false;for(const auto& item:focus_items)found|=item.key==focused_control;if(!found){focused_control.clear();keyboard_focus=false;}
}
// Mode entries are navigation rows, rather than generic form buttons.
inline Color tile_color(int index){
    constexpr Color colors[]={{118,110,249,255},{37,192,158,255},{255,161,83,255},{229,113,160,255},{83,169,248,255}};
    return mix(theme.panel,colors[index%5],theme.background.r<50?.26f:.21f);
}
inline void cube(Vector2 p,float radius,Color ink){
    Vector2 v[6];
    for(int i=0;i<6;++i){
        float a=PI*i/3-PI/2;
        v[i]={p.x+radius*std::cos(a),p.y+radius*std::sin(a)};
        if(i%2)DrawLineEx(p,v[i],2.5f,ink);
    }
    for(int i=0;i<6;++i)DrawLineEx(v[i],v[(i+1)%6],2.5f,ink);
}
inline bool entry(Rectangle r,const std::string& id,const std::string& title,const std::string& subtitle,bool primary,bool enabled=true){
    bool hit=button(r,"",primary?Button::Primary:Button::Secondary,enabled,id);
    float hover=ease(id+":entry",enabled&&over(r)?1.0f:0.0f);
    Color ink=!enabled?theme.muted:primary?theme.background:theme.ink;
    Vector2 center{r.x+56,r.y+r.height/2};
    DrawCircleV(center,32,primary?Fade(ink,.14f):tile_color(1));
    if(primary)cube(center,19,ink);
    else draw_icon(Icon::Analyze,center,ink,29);
    text(title,r.x+108,center.y-31,24,ink);
    text(subtitle,r.x+109,center.y+10,13,primary?ink:theme.muted);
    Vector2 p{r.x+r.width-44+hover*5,center.y};
    DrawLineEx({p.x-12,p.y},{p.x+10,p.y},2.5f,ink);
    for(float dy:{-9.f,9.f})DrawLineEx({p.x+1,p.y+dy},{p.x+11,p.y},2.5f,ink);
    return hit;
}
inline bool choice(Rectangle r,const std::string& label,bool selected){
    bool hit=button(r,"",Button::Secondary,true,"choice:"+label);
    if(selected){box(r,theme.hover);outline(r,theme.accent);DrawCircle(int(r.x+16),int(r.y+r.height/2),3,theme.accent);}
    float width=ui_measure(label,16).x;text(label,r.x+(r.width-width)/2,r.y+(r.height-ui_font_size(16))/2,16,selected?theme.accent:theme.ink);return hit;
}
inline bool segment(Rectangle r,const std::string& s,bool active,bool enabled=true){
    enabled=enabled&&!blocked&&inside_clip(r);
    std::string key="tab:"+s+std::to_string(int(r.x));focus_item(key,r,enabled);
    float t=ease("segment:"+s,active?1.0f:0.0f),h=ease(key+":hover",enabled&&over(r)?1.0f:0.0f);
    if(glass_style){if(t>.01f)glass_surface(r,mix(theme.background,theme.panel,.82f),11);else if(h>.01f)box(r,Fade(theme.panel,h*.45f),11);}
    else if(t>.01f||h>.01f)box(r,Fade(theme.hover,std::max(t,h*.5f)),6);
    if(enabled&&over(r)&&IsMouseButtonDown(MOUSE_BUTTON_LEFT))box(r,theme.pressed,5);
    if(t>.01f&&!glass_style){float inset=14+(1-t)*r.width*.22f;DrawRectangle(int(r.x+inset),int(r.y+r.height-3),std::max(1,int(r.width-2*inset)),2,Fade(theme.accent,t));}
    float w=ui_measure(s,17,active?TypeRole::Button:TypeRole::Body).x;
    if(inside_clip(r))ui_text_role(s.c_str(),int(r.x+(r.width-w)/2),int(r.y+(r.height-ui_font_size(17))/2),17,active&&enabled?theme.accent:theme.muted,active?TypeRole::Button:TypeRole::Body);
    if(enabled&&over(r)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))active_control=key;
    if(enabled)focus_ring(key,r);bool hit=enabled&&((over(r)&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&active_control==key)||focus_activate(key));if(hit&&ui_feedback)ui_feedback();return hit;
}
inline void badge(Rectangle r,const std::string& s,bool good=false){box(r,theme.hover,6);text(s,r.x+10,r.y+(r.height-ui_font_size(13))/2,13,good?mix(theme.accent,theme.ink,.25f):theme.accent);}
inline bool toggle(Rectangle r,bool& value){
    const auto key="toggle:"+std::to_string(int(r.x))+":"+std::to_string(int(r.y));bool hover=over(r);
    focus_item(key,r,true);if(hover&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))active_control=key;
    float t=ease(key+":value",value?1.0f:0.0f);box(r,mix(theme.border,theme.accent,t),r.height/2);DrawCircleV({r.x+r.height/2+(r.width-r.height)*t,r.y+r.height/2},r.height/2-3,theme.panel);
    focus_ring(key,r);if((hover&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&active_control==key)||focus_activate(key)){value=!value;if(ui_feedback)ui_feedback();return true;}return false;
}
inline bool stepper(Rectangle r,int& value,int low,int high){
    bool changed=false;float w=32;
    if(button({r.x,r.y,w,r.height},"−",Button::Secondary,value>low)){--value;changed=true;}
    if(button({r.x+r.width-w,r.y,w,r.height},"+",Button::Secondary,value<high)){++value;changed=true;}
    auto number=std::to_string(value);float tw=ui_measure(number,Tokens::body,TypeRole::Numeric).x;
    if(inside_clip(r))ui_text_role(number.c_str(),int(r.x+(r.width-tw)/2),int(r.y+(r.height-ui_font_size(Tokens::body))/2),Tokens::body,theme.ink,TypeRole::Numeric);
    return changed;
}
inline bool slider(Rectangle r,float& value,float low,float high,const std::string& id){
    focus_item(id,r,true);focus_ring(id,r);if(!blocked&&keyboard_focus&&focused_control==id){float step=(high-low)/100;if(IsKeyPressed(KEY_LEFT)){value=std::max(low,value-step);return true;}if(IsKeyPressed(KEY_RIGHT)){value=std::min(high,value+step);return true;}}
    float fraction=std::clamp((value-low)/(high-low),0.0f,1.0f);box({r.x,r.y+r.height/2-3,r.width,6},theme.disabled,3);box({r.x,r.y+r.height/2-3,std::max(1.0f,r.width*fraction),6},blocked?theme.border:theme.accent,3);DrawCircleV({r.x+r.width*fraction,r.y+r.height/2},7,theme.panel);DrawCircleLines(int(r.x+r.width*fraction),int(r.y+r.height/2),7,theme.accent);
    float glow=ease(id+":hover",over(r)?1.0f:0.0f);if(glow>.01f)DrawCircleV({r.x+r.width*fraction,r.y+r.height/2},12,Fade(theme.accent,glow*.14f));
    static std::string dragging;if(over(r)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))dragging=id;
    if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT)){if(dragging==id)dragging.clear();return false;}
    if(!blocked&&dragging==id){value=low+std::clamp((display::mouse_x()-r.x)/r.width,0.0f,1.0f)*(high-low);return true;}return false;
}
inline float wrapped(const std::string& s,float x,float y,float width,int size=Tokens::caption,Color ink=theme.muted){
    std::string line;float start=y;for(std::size_t i=0;i<s.size();){int bytes=0;GetCodepointNext(s.c_str()+i,&bytes);if(bytes<=0)break;
        auto next=s.substr(i,std::size_t(bytes));if(!line.empty()&&ui_measure((line+next).c_str(),size).x>width){text(line,x,y,size,ink);y+=ui_font_size(size)+4;line.clear();}line+=next;i+=std::size_t(bytes);
    }if(!line.empty()){text(line,x,y,size,ink);y+=ui_font_size(size)+4;}return y-start;
}
inline std::string ellipsis(const std::string& s,float width,int size=Tokens::caption){
    if(ui_measure(s,size).x<=width)return s;
    std::string out;for(std::size_t i=0;i<s.size();){int bytes=0;GetCodepointNext(s.c_str()+i,&bytes);if(bytes<=0)break;auto next=s.substr(i,std::size_t(bytes));if(ui_measure((out+next+"…").c_str(),size).x>width)break;out+=next;i+=std::size_t(bytes);}return out+"…";
}
inline void notice(Rectangle r,const std::string& s){box(r,mix(theme.panel,theme.hover,.55f),4);DrawRectangle(int(r.x),int(r.y+8),2,int(r.height-16),theme.accent);wrapped(s,r.x+14,r.y+12,r.width-28,Tokens::caption,theme.accent);}
enum class PauseAction { None, Resume, Restart, Home };
inline PauseAction pause_menu(int width,int height,const std::string& context,bool can_restart=true){
    const float cx=width*.5f,top=height*.5f-152;
    DrawRectangle(0,0,width,height,Fade(Color{17,20,47,255},.45f));
    ui::GlassScope glass;
    Rectangle modal{cx-235,top,470,304};
    ui::box(modal,theme.panel,26);
    ui::glass_surface(modal,ui::mix(theme.panel,theme.hover,.38f),26);
    ui::glass_surface({cx-25,top+22,50,50},ui::tile_color(0),25,false);
    ui::draw_icon(ui::Icon::Pause,{cx,top+47},theme.accent,24);
    ui::text("已暂停",cx-ui_measure("已暂停",26).x/2,top+81,26);
    ui::text(context,cx-ui_measure(context,15).x/2,top+124,15,theme.muted);
    if(ui::action_button({cx-205,top+168,410,50},ui::Icon::Play,"继续游戏"))return PauseAction::Resume;
    if(ui::button({cx-205,top+232,199,44},"重新开始",Button::Danger,can_restart))return PauseAction::Restart;
    if(ui::button({cx+6,top+232,199,44},"保存并返回菜单"))return PauseAction::Home;
    return PauseAction::None;
}
}
