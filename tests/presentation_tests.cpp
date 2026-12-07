#include "rendering/audio.h"
#include "rendering/theme.h"
#include <iostream>
#include <stdexcept>
using namespace unweave::view;
int main(){try{for(int i=0;i<int(Cue::Count);++i){auto data=cue_samples(Cue(i));double energy=0;for(float x:data){if(!std::isfinite(x)||std::abs(x)>1)throw std::runtime_error("Invalid audio PCM");energy+=x*x;}if(data.size()<4000||energy<1)throw std::runtime_error("Silent cue");}
 auto contrast=[](Color a,Color b){auto luminance=[](Color c){auto f=[](float v){v/=255;return v<=0.04045f?v/12.92f:std::pow((v+0.055f)/1.055f,2.4f);};return .2126f*f(c.r)+.7152f*f(c.g)+.0722f*f(c.b);};double x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);};
 for(bool dark:{false,true}){auto t=make_theme(dark);if(contrast(t.ink,t.background)<7||contrast(t.ink,t.panel)<7||contrast(t.muted,t.background)<3)throw std::runtime_error("Theme text contrast");}
 std::cout<<"Original audio PCM and theme contrast passed\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
