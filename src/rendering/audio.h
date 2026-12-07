#pragma once
#include "raylib.h"
#include "application/game_controller.h"
#include <array>
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>
namespace unweave::view {
// Original procedural score and cues, composed for UNWEAVE; no third-party samples.
enum class Cue { Select, Extract, Blocked, Reverse, Unlock, Complete, Count };
inline std::vector<float> cue_samples(Cue cue,int rate=22050){
 const float frequencies[]={660,440,155,330,880,523.251f};int index=int(cue);float duration=cue==Cue::Complete?0.85f:0.22f;
 std::vector<float> pcm(int(rate*duration));for(int i=0;i<int(pcm.size());++i){float t=float(i)/rate,phase=t*frequencies[index];float envelope=std::min(1.0f,t/0.012f)*std::pow(std::max(0.0f,1-t/duration),2.0f);float tone=std::sin(2*PI*phase)+0.22f*std::sin(4*PI*phase);
 if(cue==Cue::Complete)tone+=0.35f*std::sin(2*PI*659.255f*t)+0.3f*std::sin(2*PI*783.991f*t);pcm[i]=tone*envelope*0.22f;}return pcm;
}
class AudioDirector {
 std::array<Sound,int(Cue::Count)> sounds_{};AudioStream music_{};bool ready_=false;std::uint64_t sample_=0;std::size_t blocks_=0,played_=0;float effects_=0.65f;const GameController* owner_=nullptr;std::vector<bool> removed_,locked_;int reverses_=0,mistakes_=0;bool complete_=false;
public:
 AudioDirector(){InitAudioDevice();ready_=IsAudioDeviceReady();if(!ready_)return;SetAudioStreamBufferSizeDefault(2048);music_=LoadAudioStream(22050,32,1);for(int i=0;i<int(Cue::Count);++i){auto pcm=cue_samples(Cue(i));Wave wave{unsigned(pcm.size()),22050,32,1,pcm.data()};sounds_[i]=LoadSoundFromWave(wave);}PlayAudioStream(music_);}
 ~AudioDirector(){release();}
 bool resources_valid()const{if(!ready_||!music_.buffer)return false;for(auto sound:sounds_)if(!sound.frameCount||!sound.stream.buffer)return false;return true;}
 bool ready()const{return ready_;}std::size_t blocks()const{return blocks_;}std::size_t played()const{return played_;}
 void update(float musicVolume,float effectVolume){if(!ready_)return;effects_=std::clamp(effectVolume,0.0f,1.0f);SetAudioStreamVolume(music_,std::clamp(musicVolume,0.0f,1.0f));
  while(IsAudioStreamProcessed(music_)){std::array<float,2048> pcm{};const float notes[]={130.8128f,164.8138f,195.9977f,146.8324f};for(auto& value:pcm){double t=double(sample_++)/22050;int phrase=int(t/6)%4;double pulse=0.68+0.16*std::sin(t*0.37);double w=std::min(1.0,std::fmod(t,6.0)/1.2);w=w*w*(3-2*w);auto chord=[&](int n){return 0.09*std::sin(2*PI*notes[n]*t)+0.035*std::sin(2*PI*notes[n]*1.5*t);};value=float(std::min(1.0,t/2)*pulse*((1-w)*chord((phrase+3)%4)+w*chord(phrase)+0.02*std::sin(2*PI*65.4064*t)));}UpdateAudioStream(music_,pcm.data(),2048);++blocks_;}}
 void play(Cue cue){if(!ready_)return;auto sound=sounds_[int(cue)];SetSoundVolume(sound,effects_);PlaySound(sound);++played_;}
 void observe(const GameController& game){
  const auto& state=game.state();std::vector<bool> removed,locked;for(const auto& a:state.level().arrows){removed.push_back(state.arrow(a.id).removed);bool lock=false;for(int id:a.key_ids)lock|=!state.arrow(id).removed;locked.push_back(lock);}
  if(owner_==&game&&removed_.size()==removed.size()){if(game.mistakes()>mistakes_)play(Cue::Blocked);if(state.reverse_remaining()<reverses_)play(Cue::Reverse);bool extract=false,unlock=false;for(std::size_t i=0;i<removed.size();++i){extract|=!removed_[i]&&removed[i];unlock|=locked_[i]&&!locked[i]&&!removed[i];}if(extract)play(Cue::Extract);if(unlock)play(Cue::Unlock);if(!complete_&&game.complete())play(Cue::Complete);}
  owner_=&game;removed_=std::move(removed);locked_=std::move(locked);reverses_=state.reverse_remaining();mistakes_=game.mistakes();complete_=game.complete();
 }
 void release(){if(!ready_)return;for(auto sound:sounds_)UnloadSound(sound);UnloadAudioStream(music_);CloseAudioDevice();ready_=false;}
};
}
