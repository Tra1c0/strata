#pragma once
#include <algorithm>
#include <array>
#include "pitch.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>

namespace strata_ref {
enum Param {
 Input,Output,Bypass,Solo, Enhance,Pedals,Head,Speaker,Equalizer,Post,
 Pickup,Tight,Body,Resonance,Attack,Comp,Neural,Blend,
 Gate,Threshold,Release,Boost,Drive,Tone,Level,PedalType,
 Model,Gain,Bass,Mid,Treble,Presence,Master,
 Cabinet,LowCut,HighCut,Focus,Room,CabLevel,CabMix,
 Band1,Band2,Band3,Band4,Band5,Band6,Band7,Band8,
 Chorus,Rate,Delay,TimeMs,Feedback,Reverb,Decay,Count
};
struct Definition {
 const char* name;const char* unit;float min,max,def;int steps=0;
 float limit(float v)const{
  v=std::isfinite(v)?std::clamp(v,min,max):def;
  return steps?std::round(v):v;
 }
 float norm(float v)const{return (limit(v)-min)/(max-min);}
 float plain(float v)const{return limit(min+v*(max-min));}
};
inline constexpr Definition defs[]={
 {"Input","dB",-24,24,0},{"Output","dB",-36,12,-6},{"Bypass","",0,1,0,1},{"DI solo","",0,1,0,1},
 {"DI enhancer","",0,1,1,1},{"Pedals","",0,1,1,1},{"Amp","",0,1,1,1},{"Cab","",0,1,1,1},{"EQ","",0,1,1,1},{"Post FX","",0,1,1,1},
 {"Pickup profile","",0,2,0,2},{"Tightness","%",0,100,62},{"Body","dB",-6,6,1.2f},{"Resonance","Hz",1300,5200,3450},
 {"Attack","%",0,100,53},{"Compression","%",0,100,36},{"Neural layer","%",0,100,48},{"DI mix","%",0,100,75},
 {"Gate","",0,1,1,1},{"Threshold","dB",-85,-20,-54},{"Release","ms",5,160,29},{"Boost","",0,1,1,1},
 {"Drive","%",0,100,12},{"Tone","%",0,100,62},{"Level","dB",-12,15,4},{"Pedal","",0,2,0,2},
 {"Amp model","",0,2,0,2},{"Gain","%",0,100,53},{"Bass","dB",-10,10,-1},{"Mid","dB",-10,10,1.5},
 {"Treble","dB",-10,10,1},{"Presence","dB",-8,8,1.4f},{"Master","dB",-24,6,-3},
 {"Cabinet","",0,3,0,3},{"Low cut","Hz",25,200,65},{"High cut","Hz",3500,15000,8600},{"Mic edge","%",0,100,32},
 {"Room","%",0,100,6},{"Cab level","dB",-18,12,0},{"Cab mix","%",0,100,100},
 {"80 Hz","dB",-12,12,1},{"160 Hz","dB",-12,12,0},{"320 Hz","dB",-12,12,-2.5f},{"640 Hz","dB",-12,12,0},
 {"1.25 kHz","dB",-12,12,1},{"2.5 kHz","dB",-12,12,1.5},{"5 kHz","dB",-12,12,-1},{"10 kHz","dB",-12,12,-1},
 {"Chorus","%",0,100,0},{"Rate","Hz",.1f,5,.65f},{"Delay","%",0,100,0},{"Time","ms",30,950,375},
 {"Feedback","%",0,82,28},{"Reverb","%",0,100,5},{"Decay","s",.3f,6,1.2f}
};
static_assert(std::size(defs)==Count);
inline constexpr const char* choices[4][4]={
 {"Ceramic 8","Alnico V","Active bridge",nullptr},
 {"Vector OD","Hard clip","Clean boost",nullptr},
 {"Obsidian HG","Copper Lead","Glass Clean",nullptr},
 {"Grind  /  4x12","Fire  /  4x12","Lead  /  2x12","User IR"}
};
inline const char* option(int p,int i){
 int row=p==Pickup?0:p==PedalType?1:p==Model?2:p==Cabinet?3:-1;
 return row>=0?choices[row][i]:i?"On":"Off";
}
inline std::string format(int p,float v){
 if(defs[p].steps)return option(p,(int)defs[p].limit(v));
 char text[48];
 if(p==Rate)std::snprintf(text,sizeof text,"%.2f Hz",v);
 else if(p==Decay)std::snprintf(text,sizeof text,"%.1f s",v);
 else if(defs[p].min<0)std::snprintf(text,sizeof text,"%+.1f dB",v);
 else if(p==HighCut||p==Resonance)std::snprintf(text,sizeof text,"%.2f kHz",v*.001f);
 else std::snprintf(text,sizeof text,"%.0f %s",v,defs[p].unit);
 return text;
}
using Values=std::array<float,Count>;
inline constexpr const char* programs[]={"Zero Offset","Drop F#  /  Precision","Polymeter","Dead String Rescue","Velvet Lead","Clean Harmonics","DI  /  Tracking"};
inline Values preset(int index){
 Values p{};
 for(int i=0;i<Count;i++)p[i]=defs[i].def;
 switch(index){
 case 1:p[Tight]=85;p[Pickup]=2;p[Drive]=7;p[Gain]=49;p[Threshold]=-49;p[Release]=16;p[LowCut]=53;p[Presence]=2;p[Attack]=76;p[Band3]=-4;break;
 case 2:p[Cabinet]=1;p[Model]=1;p[PedalType]=1;p[Level]=1;p[Mid]=3;p[Tight]=74;p[Gain]=56;p[Reverb]=0;break;
 case 3:p[Neural]=88;p[Blend]=92;p[Comp]=44;p[Attack]=69;p[Resonance]=4100;p[Tone]=71;p[Presence]=0;p[Gain]=44;break;
 case 4:p[Model]=1;p[Cabinet]=2;p[Pickup]=1;p[Comp]=65;p[Threshold]=-67;p[Release]=86;p[Drive]=20;p[Delay]=22;p[Reverb]=19;p[Gain]=64;p[Tight]=28;p[HighCut]=7200;break;
 case 5:p[Model]=2;p[Cabinet]=2;p[Pickup]=1;p[Boost]=0;p[Threshold]=-73;p[Release]=110;p[Gain]=35;p[Master]=2;p[Chorus]=28;p[Delay]=18;p[Reverb]=26;p[Decay]=2.7f;p[Tight]=18;p[Blend]=52;break;
 case 6:p[Solo]=1;p[Output]=0;break;
 }
 return p;
}
// One canonical IR at 48 kHz is embedded in the project/preset (no dependent paths).
struct Impulse {
 uint32_t length=0;
 std::array<float,2048> data{};
 char name[96]{};
};
struct Snapshot {
 uint32_t magic=0x31525453,version=1;
 Values values=preset(0);
 int32_t program=0;
 Impulse ir;
 bool valid()const{
  if(magic!=0x31525453||version!=1||ir.length>ir.data.size()||ir.name[95]||program<0||program>=int(std::size(programs)))return false;
  for(int i=0;i<Count;i++)if(values[i]!=defs[i].limit(values[i]))return false;
  for(auto a:ir.data)if(!std::isfinite(a)||std::abs(a)>4)return false;
  return true;
 }
};
struct Rig {
 Tuner tuner;
 std::array<std::atomic<float>,Count> params;
 std::atomic<int> program{0};
 std::atomic<float> inPeak{0},outPeak{0};
 std::atomic<bool> dirty{false};
 // Single control-thread writer. Reader claims one slot, validates then copies into the DSP.
 Impulse slots[3]{};
 std::atomic<uint64_t> published{0};
 std::atomic<int> reading{-1};
 Rig(){for(int i=0;i<Count;i++)params[i].store(defs[i].def);}
 virtual ~Rig()=default;
 float value(int i)const{return params[i].load(std::memory_order_relaxed);}
 void set(int p,float v){params[p].store(defs[p].limit(v),std::memory_order_relaxed);}
 virtual void begin(int){}
 virtual void change(int p,float v){set(p,v);dirty=true;}
 virtual void end(int){}
 void adjust(int p,float v){begin(p);change(p,v);end(p);}
 void publish(const Impulse& ir){
  int w=0;uint64_t id=published.load();int busy=reading.load();
  while(w==int(id%3)||w==busy)++w;
  slots[w]=ir;published.store((id/3+1)*3+w);
 }
 const Impulse& userIR()const{return slots[published.load()%3];}
 Values values()const{Values v;for(int i=0;i<Count;i++)v[i]=value(i);return v;}
 Snapshot save()const{return {0x31525453,1,values(),program.load(),userIR()};}
 void apply(const Values& v,int idx,bool notify=true){
  for(int i=0;i<Count;i++)if(v[i]!=value(i)){if(notify)adjust(i,v[i]);else set(i,v[i]);}
  program=idx;dirty=(v!=preset(idx));
 }
 bool restore(const Snapshot& s,bool notify=false){
  if(!s.valid())return false;
  publish(s.ir);apply(s.values,s.program,notify);return true;
 }
};
inline float db(float x){return std::pow(10.f,x*.05f);}
inline float mix(float x,float y,float a){return x+(y-x)*a;}
inline float sanitize(float v){return std::isfinite(v)?std::clamp(v,-16.f,16.f):0.f;}
}
