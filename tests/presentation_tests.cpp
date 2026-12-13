#include "rendering/audio.h"
#include "rendering/theme.h"
#include "rendering/ui_components.h"
#include <iostream>
#include <stdexcept>
using namespace unweave::view;
int main(){try{for(int i=0;i<int(Cue::Count);++i){auto data=cue_samples(Cue(i));double energy=0;for(float x:data){if(!std::isfinite(x)||std::abs(x)>1)throw std::runtime_error("Invalid audio PCM");energy+=x*x;}if(data.size()<4000||energy<1)throw std::runtime_error("Silent cue");}
 auto contrast=[](Color a,Color b){auto luminance=[](Color c){auto f=[](float v){v/=255;return v<=0.04045f?v/12.92f:std::pow((v+0.055f)/1.055f,2.4f);};return .2126f*f(c.r)+.7152f*f(c.g)+.0722f*f(c.b);};double x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);};
 for(auto c:VisualStyle::palette){if(c.a!=255||c.r<130||c.g<150||c.b<140)throw std::runtime_error("Opaque high-value identity palette");if(contrast(c,Color{37,44,64,255})<4.5)throw std::runtime_error("Graph identity label contrast");}
 for(bool dark:{false,true}){auto t=make_theme(dark);theme=t;if(contrast(t.accent,t.background)<4.5||contrast(ui::danger_ink(),ui::danger_fill())<4.5)throw std::runtime_error("Primary/danger control text contrast");if(contrast(t.ink,t.background)<7||contrast(t.ink,t.panel)<7||contrast(t.muted,t.background)<3)throw std::runtime_error("Theme text contrast");if(contrast(t.accent,t.background)<3||contrast(t.ink,t.hover)<7)throw std::runtime_error("Active/hover theme contrast");}
 auto fonts=std::filesystem::u8path(UNWEAVE_DATA_DIR)/"fonts";
 for(const char* file:{"UnweaveSans-Regular.ttf","UnweaveSans-Semibold.ttf","UnweaveDisplay-Semibold.ttf","UnweaveMono-Regular.ttf","NotoSansSC-OFL.txt","SpaceGrotesk-OFL.txt","JetBrainsMono-OFL.txt","FONT_SOURCES.json"})if(!std::filesystem::exists(fonts/file)||std::filesystem::file_size(fonts/file)<1000)throw std::runtime_error("Bundled font/license missing");
 std::cout<<"Original audio PCM and theme contrast passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
