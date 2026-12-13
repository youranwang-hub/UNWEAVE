#pragma once
#include "raylib.h"
#include "application/game_controller.h"
#include <array>
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
namespace unweave::view {
// Original soft interaction cues; licensed piano recording is credited in data/audio/CREDITS.md.
enum class Cue { Select, Extract, Blocked, Reverse, Unlock, Complete, Count };
inline std::vector<float> cue_samples(Cue cue,int rate=22050){
 const float frequencies[]={523.251f,391.995f,261.626f,329.628f,659.255f,523.251f};int index=int(cue);float duration=cue==Cue::Complete?0.85f:0.22f;
 std::vector<float> pcm(int(rate*duration));for(int i=0;i<int(pcm.size());++i){float t=float(i)/rate,phase=t*frequencies[index];float envelope=std::min(1.0f,t/0.025f)*std::pow(std::max(0.0f,1-t/duration),2.0f);float tone=std::sin(2*PI*phase)+0.08f*std::sin(4*PI*phase);
 if(cue==Cue::Complete)tone+=0.35f*std::sin(2*PI*659.255f*t)+0.3f*std::sin(2*PI*783.991f*t);pcm[i]=tone*envelope*0.12f;}return pcm;
}
class AudioDirector {
 std::array<Sound,int(Cue::Count)> sounds_{};Music music_{};std::vector<unsigned char> recording_;bool ready_=false;float fade_=0;std::size_t blocks_=0,played_=0;float effects_=0.65f;const GameController* owner_=nullptr;std::vector<bool> removed_,locked_;int reverses_=0,mistakes_=0;bool complete_=false;
public:
 explicit AudioDirector(std::filesystem::path track={}){
  InitAudioDevice();ready_=IsAudioDeviceReady();if(!ready_)return;
  if(track.empty())track=std::filesystem::u8path(GetApplicationDirectory())/"data"/"audio"/"gymnopedie-no-1.mp3";
  std::ifstream input(track,std::ios::binary);if(input)recording_.assign(std::istreambuf_iterator<char>(input),{});
  if(!recording_.empty())music_=LoadMusicStreamFromMemory(".mp3",recording_.data(),int(recording_.size()));
  for(int i=0;i<int(Cue::Count);++i){auto pcm=cue_samples(Cue(i));Wave wave{unsigned(pcm.size()),22050,32,1,pcm.data()};sounds_[i]=LoadSoundFromWave(wave);}
  if(music_.stream.buffer){music_.looping=true;SetMusicVolume(music_,0);PlayMusicStream(music_);}
 }
 ~AudioDirector(){release();}
 bool resources_valid()const{if(!ready_||!music_.stream.buffer)return false;for(auto sound:sounds_)if(!sound.frameCount||!sound.stream.buffer)return false;return true;}
 bool ready()const{return ready_;}std::size_t blocks()const{return blocks_;}std::size_t played()const{return played_;}
 bool piano_loaded()const{return music_.stream.buffer!=nullptr;}
 float music_seconds()const{return piano_loaded()?GetMusicTimeLength(music_):0;}
 void update(float musicVolume,float effectVolume){
  if(!ready_)return;effects_=std::clamp(effectVolume,0.0f,1.0f);
  if(piano_loaded()){fade_=std::min(1.0f,fade_+std::min(GetFrameTime(),0.1f)/2.0f);SetMusicVolume(music_,std::clamp(musicVolume,0.0f,1.0f)*fade_*0.65f);UpdateMusicStream(music_);++blocks_;}
 }
 void play(Cue cue){if(!ready_)return;auto sound=sounds_[int(cue)];SetSoundVolume(sound,effects_);PlaySound(sound);++played_;}
 void observe(const GameController& game){
  const auto& state=game.state();std::vector<bool> removed,locked;for(const auto& a:state.level().arrows){removed.push_back(state.arrow(a.id).removed);bool lock=false;for(int id:a.key_ids)lock|=!state.arrow(id).removed;locked.push_back(lock);}
  if(owner_==&game&&removed_.size()==removed.size()){if(game.mistakes()>mistakes_)play(Cue::Blocked);if(state.reverse_remaining()<reverses_)play(Cue::Reverse);bool extract=false,unlock=false;for(std::size_t i=0;i<removed.size();++i){extract|=!removed_[i]&&removed[i];unlock|=locked_[i]&&!locked[i]&&!removed[i];}if(extract)play(Cue::Extract);if(unlock)play(Cue::Unlock);if(!complete_&&game.complete())play(Cue::Complete);}
  owner_=&game;removed_=std::move(removed);locked_=std::move(locked);reverses_=state.reverse_remaining();mistakes_=game.mistakes();complete_=game.complete();
 }
 void release(){if(!ready_)return;for(auto sound:sounds_)UnloadSound(sound);if(piano_loaded())UnloadMusicStream(music_);music_={};recording_.clear();CloseAudioDevice();ready_=false;}
};
}
