#pragma once
#include "rig.h"
#include "weights.h"
#include "cabs.h"
#include <xmmintrin.h>

namespace strata_ref {
constexpr float pi=3.14159265359f;
struct Biquad {
 float b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
 void set(float freq,float q,float gain,float sr,int kind=0){
  float w=2*pi*std::min(freq/sr,.46f),c=std::cos(w),s=std::sin(w)/(2*q),A=db(gain*.5f);
  float k=1/(1+s/A);
  a1=-2*c*k;a2=(1-s/A)*k;
  if(kind==0){b0=(1+s*A)*k;b1=a1;b2=(1-s*A)*k;}
  else{b0=b2=(1+kind*c)*.5f*k;b1=-2*kind*b0;}
 }
 void high(float hz,float sr,float q=.707f){set(hz,q,0,sr,1);}
 void low(float hz,float sr,float q=.707f){set(hz,q,0,sr,-1);}
 float tick(float x){
  float y=x*b0+z1;z1=x*b1-y*a1+z2;z2=x*b2-y*a2;return y;
 }
};
struct Buffer {
 std::vector<float> a;int pos=0;
 void init(int n){a.assign(n+3,0);pos=0;}
 void push(float x){a[pos]=x;if(++pos==(int)a.size())pos=0;}
 float tap(float age)const{
  int n=int(age),i=pos-n;if(i<0)i+=int(a.size());
  return mix(a[i],a[i?i-1:int(a.size())-1],age-n);
 }
};
struct Fir {
 // Mirrored input history allows a contiguous, zero-block-latency dot product.
 std::array<float,8192> kernel{};
 std::array<float,16384> ring{};
 int len=1,pos=0;
 void load(const float* ir,int n,float ratio,bool factory){
  len=std::clamp(int(n*ratio+.5f),1,8192);float peak=0;
  for(int i=0;i<len;i++){
   float t=i/ratio;int j=int(t);
   kernel[i]=mix(ir[std::min(j,n-1)],j+1<n?ir[j+1]:0,t-j);
  }
  if(factory){
   for(int k=0;k<2;k++)for(int i=len-1;i>0;--i)kernel[i]=.5f*(kernel[i]+kernel[i-1]);
   for(int i=0;i<len;i++)peak+=kernel[i]*kernel[i];
   float gain=.42f/std::sqrt(std::max(.0001f,peak*ratio));
   for(int i=0;i<len;i++)kernel[i]*=gain;
  }else for(int i=0;i<len;i++)kernel[i]/=ratio;
 }
 float tick(float x){
  pos=(pos-1)&8191;ring[pos]=ring[pos+8192]=x;
  __m128 sum=_mm_setzero_ps();int i=0;auto a=ring.data()+pos;
  for(;i+3<len;i+=4)sum=_mm_add_ps(sum,_mm_mul_ps(_mm_loadu_ps(a+i),_mm_loadu_ps(kernel.data()+i)));
  float s[4];_mm_storeu_ps(s,sum);float y=s[0]+s[1]+s[2]+s[3];
  for(;i<len;i++)y+=kernel[i]*a[i];
  return y;
 }
};
struct DILayer {
 float h[40]{};int pos=0;
 float tick(float x,float ratio){
  pos=(pos+39)%40;h[pos]=x;
  float in[6]={x};int k=1;
  for(int offset:{1,2,3,5,7}){
   float t=offset*ratio;int n=int(t);
   in[k++]=x-mix(h[(pos+n)%40],h[(pos+n+1)%40],t-n);
  }
  float y=-strata_ref_layer::zero;
  for(int i=0;i<12;i++){
   float z=strata_ref_layer::bias[i];
   for(int j=0;j<6;j++)z+=strata_ref_layer::weights[i][j]*in[j];
   y+=std::tanh(z)*strata_ref_layer::output[i];
  }
  return std::clamp(y,-.22f,.22f);
 }
};
struct Front {
 DILayer neural;
 Biquad lo,body,air,edge,boostHP,hump,bright,pre,mid,down[3],up[3],couple[3],miller[3],stack[4],dc;
 float fast=0,slow=0,env=0,gateGain=0,attack=0,release=0,fl=0,sl=0,envRel=0;
 float threshold=0,boostGain=0,makeup=0,g[3]{},level=0,bias[3]{},sag=0;
 int hold=0,stages=3;float sr=48000;
 void init(float rate){
  sr=rate;fast=slow=0;fl=1-std::exp(-1/(.0013f*sr));sl=1-std::exp(-1/(.036f*sr));
  envRel=std::exp(-1/(.004f*sr));attack=1-std::exp(-1/(.00034f*sr));
  for(int j=0;j<3;j++){
   const float q[]={.518f,.707f,1.932f};
   up[j].low(sr*.442f,sr*4,q[j]);down[j].low(sr*.442f,sr*4,q[j]);
  }
  dc.high(26,sr);edge.low(10700,sr);
 }
 void config(const Values& v){
  int target=int(v[Pickup]),ped=int(v[PedalType]),m=int(v[Model]);
  lo.high(25+.82f*v[Tight],sr,.65f);
  body.set(target==1?340:235,.77f,v[Body]+(target==1?1.4f:-.6f),sr);
  air.set(v[Resonance],target==0?1.43f:.82f,target==0?4.3f:target==1?2.7f:5.1f,sr);
  threshold=db(v[Threshold]);release=1-std::exp(-1000/(v[Release]*sr));
  boostHP.high(ped==0?175:ped==1?110:67,sr,.63f);
  hump.set(ped==1?1130:740,.72f,ped==0?6:ped==1?3:0,sr);
  bright.low(1800+v[Tone]*84,sr);
  boostGain=db(v[Drive]*(ped==2?.09f:.215f));makeup=db(v[Level])/(1+.24f*(boostGain-1));
  float gain=v[Gain]*.01f;
  stages=m==2?1:m==1?2:3;
  pre.high((m==0?90:m==1?68:34)+gain*30,sr);
  mid.set(m==1?840:1150,.84f,m==2?0:3+gain*2,sr);
  g[0]=db((m==2?3:11)+gain*(m==2?12:22));
  g[1]=db(7+gain*(m==1?19:11));g[2]=db(3+gain*9);
  level=.34f*db(v[Master])*(m==2?1.85f:1);
  for(int j=0;j<3;j++){
   bias[j]=(j==1?-.13f:.085f)*(m==1?1.6f:1);
   couple[j].high(j==0?26:m==0?121:73,sr*4,.64f);
   miller[j].low(j==0?10900:m==1?5250:6900,sr*4,.65f);
  }
  stack[0].set(115,.78f,v[Bass]+(m==0?4.f:2.f),sr);stack[1].set(672,.73f,v[Mid]-(m==0?3.5f:1),sr);
  stack[2].set(3280,.83f,v[Treble]+(m==0?2.3f:0),sr);stack[3].set(4700,1.15f,v[Presence],sr);
 }
 float di(float x,const Values& v){
  float d=std::abs(x);fast+=(d-fast)*fl;slow+=(d-slow)*sl;
  float trans=std::clamp((fast-slow)/(.012f+slow),0.f,1.f);
  float a=std::max(fast,slow*.85f);
  float compress=1/(1+v[Comp]*.042f*std::max(0.f,a-.064f));
  float upGain=1+v[Comp]*.0065f;
  float detail=neural.tick(x,sr/48000);
  float y=air.tick(body.tick(lo.tick(x+edge.tick(detail)*(.012f*v[Neural]))));
  y*=compress*upGain*(1+v[Attack]*.011f*trans);
  if(v[Pickup]==2)y=std::tanh(y*2.7f)*.41f;
  return mix(x,y,v[Blend]*.01f*v[Enhance]);
 }
 float drive(float x,float detector,const Values& v){
  if(detector>env)env=detector;else env=detector+(env-detector)*envRel;
  if(env>=threshold)hold=int(sr*.012f);else if(hold>0)--hold;
  if(hold>0)gateGain+=attack*(1-gateGain);
  else if(env<threshold*.63f)gateGain-=release*gateGain;
  float gated=mix(x,x*gateGain,v[Pedals]*v[Gate]);
  if(!v[Pedals]||!v[Boost])return gated;
  float od=hump.tick(boostHP.tick(gated));
  float amp=0;
  // Drive and preamp each use a four-times oversampled nonlinear path.
  for(int j=0;j<4;j++){
   float u=(j==0?4.f:0.f)*od;
   for(auto& f:up)u=f.tick(u);
   if(v[Boost]&&v[Pedals]){
    u*=boostGain;
    if(v[PedalType]==0)u=std::tanh(u*1.35f)*.741f;
    if(v[PedalType]==1)u=std::clamp(u,-.41f,.41f);
    u*=makeup;
   }
   for(auto& f:down)u=f.tick(u);
   amp=u;
  }
  if(v[Pedals]&&v[Boost])amp=bright.tick(amp);else amp=gated;
  return amp;
 }
 Biquad interp[3],decim[3];
 float amp(float x,const Values& v){
  if(!v[Head])return x;
  float a=mid.tick(pre.tick(x)),y=0;
  for(int j=0;j<4;j++){
   float u=j==0?4*a:0;
   for(auto& f:interp)u=f.tick(u);
   for(int i=0;i<stages;i++){
    float s=couple[i].tick(u)*g[i];
    u=miller[i].tick(std::tanh(s+bias[i])-std::tanh(bias[i]));
   }
   for(auto& f:decim)u=f.tick(u);
   y=u;
  }
  y=dc.tick(y);
  for(auto& filter:stack)y=filter.tick(y);
  sag+=(std::abs(y)-sag)*sl;
  y=std::tanh(y*1.19f/(1+.22f*sag))*level;
  return mix(x,y,v[Head]);
 }
};
struct Channel {
 Front front;Fir cab;
 Biquad hp,lp,focus,bands[8];
 Buffer room,chorus,echo;
 float damp=0;
 void init(float sr){
  front.init(sr);
  for(int j=0;j<3;j++){front.interp[j]=front.up[j];front.decim[j]=front.down[j];}
  room.init(int(sr*.023f));chorus.init(int(sr*.038f));echo.init(int(sr));
 }
 void config(const Values& v,float sr){
  front.config(v);
  hp.high(v[LowCut],sr);lp.low(v[HighCut],sr,.64f);
  focus.set(4120,1,3-v[Focus]*.1f,sr);
  constexpr float freq[]={80,160,320,640,1250,2500,5000,10000};
  for(int i=0;i<8;i++)bands[i].set(freq[i],1.22f,v[Band1+i],sr);
 }
 float process(float x,float detector,const Values& v,float sr,float side,bool hasCab,float cabGain){
  float di=front.di(x,v);
  float amp=front.amp(front.drive(di,detector,v),v);
  float y=hp.tick(lp.tick(focus.tick(cab.tick(amp))));
  room.push(y);y+=v[Room]*.004f*(room.tap(sr*(.012f+side*.0017f))+.67f*room.tap(sr*.0203f));
  y=mix(amp,y*cabGain,v[Speaker]*v[CabMix]*.01f*(hasCab?1:0));
  float eq=y;for(auto& band:bands)eq=band.tick(eq);
  return mix(mix(y,eq,v[Equalizer]),di,v[Solo]);
 }
};
struct Engine {
 Channel ch[2];
 float sr=48000,phase=0,delay=0,smooth=0,dbIn=1,dbOut=1,cabGain=1,decay[4]{},damping[4]{};
 Buffer lines[4];int lengths[4]{};
 bool ready=false,hasCab=false;unsigned tick=0;
 Values v{},target{};uint64_t token=~uint64_t(0);int cab=-1;
 void prepare(float rate){
  sr=std::clamp(rate,32000.f,192000.f);ready=false;tick=0;phase=0;cab=-1;token=~uint64_t(0);
  for(auto& c:ch){c=Channel{};c.init(sr);}
  smooth=1-std::exp(-16/(.006f*sr));
  int j=0;for(float t:{.0297f,.0371f,.0411f,.0437f}){
   lengths[j]=int(sr*t)|1;lines[j].init(lengths[j]);damping[j++]=0;
  }
 }
 void cabinet(Rig& r){
  uint64_t id=r.published.load();int idx=int(target[Cabinet]);
  if(token==id&&cab==idx)return;
  r.reading.store(int(id%3));if(id!=r.published.load()){r.reading=-1;return;}
  const auto& ir=r.slots[id%3];
  using namespace strata_ref_cabinets;
  const float* a[]={GrindAmp,FireAmp,LeadAmp,ir.data.data()};
  const int n[]={int(std::size(GrindAmp)),int(std::size(FireAmp)),int(std::size(LeadAmp)),int(ir.length)};
  hasCab=n[idx]>0;
  if(hasCab)for(auto& c:ch)c.cab.load(a[idx],n[idx],sr/(idx==3?48000:44100),idx!=3);
  token=id;cab=idx;r.reading.store(-1);
 }
 void configure(bool advance){
  for(int i=0;i<Count;i++){
   if(!advance&&ready&&!defs[i].steps)continue;
   if(defs[i].steps||!ready||std::abs(target[i]-v[i])<(defs[i].max-defs[i].min)*.00001f)v[i]=target[i];
   else v[i]=mix(v[i],target[i],smooth);
  }
  for(auto& c:ch)c.config(v,sr);
  dbIn=db(v[Input]);dbOut=db(v[Output]);cabGain=db(v[CabLevel]);
  for(int i=0;i<4;i++)decay[i]=std::pow(.001f,lengths[i]/(sr*v[Decay]));
  if(!ready)delay=v[TimeMs]*.001f*sr;
  ready=true;
 }
 void fx(float& left,float& right){
  float x[2]={left,right},g=v[Post]*(1-v[Solo]);
  phase+=v[Rate]/sr;if(phase>=1)--phase;
  delay+=(v[TimeMs]*.001f*sr-delay)*.0004f;
  float wet[2]{};
  for(int i=0;i<2;i++){
   auto& c=ch[i];c.chorus.push(x[i]);
   x[i]=mix(x[i],c.chorus.tap(sr*(.016f+.0035f*std::sin(2*pi*phase+2*i))),v[Chorus]*.005f);
   wet[i]=c.echo.tap(delay);c.damp+=.46f*(wet[i]-c.damp);
  }
  for(int i=0;i<2;i++){
   ch[i].echo.push((i?.3f:1.f)*x[i]+v[Feedback]*.01f*ch[1-i].damp);
   x[i]+=v[Delay]*.008f*wet[i];
  }
  float total=0;
  for(int i=0;i<4;i++){
   damping[i]+=.45f*(lines[i].tap(float(lengths[i]))-damping[i]);total+=damping[i];
  }
  for(int i=0;i<4;i++)lines[i].push(.38f*x[i%2]+decay[i]*(damping[i]-total*.5f));
  left=mix(left,x[0]+v[Reverb]*.008f*(damping[0]+damping[3]),g);
  right=mix(right,x[1]+v[Reverb]*.008f*(damping[1]-damping[2]),g);
 }
 static void meter(std::atomic<float>& dst,float peak,float decay){
  dst.store(std::max(peak,dst.load()*decay));
 }
 void process(Rig& r,const float* l,const float* rr,float* outL,float* outR,int n,int stride=1){
  if(n<=0)return;
  unsigned old=_mm_getcsr();_mm_setcsr(old|0x8040);
  if(r.tuner.enabled.load(std::memory_order_relaxed)){
   if(std::abs(r.tuner.rate.load()*r.tuner.div-sr)>1)r.tuner.prepare(sr);
   for(int i=0;i<n;i++)r.tuner.feed(sanitize(l[i*stride]));
  }
  target=r.values();cabinet(r);float peakIn=0,peakOut=0;
  bool update=!ready||target!=v;
  // Discrete changes take effect at the event itself. Advance the smoothing
  // clock by samples, including across host block and event boundaries.
  if(update&&tick)for(int p=0;p<Count;p++)if(defs[p].steps&&v[p]!=target[p]){
   configure(false);break;
  }
  for(int i=0;i<n;++i){
   if(update&&!tick){configure(true);update=target!=v;}
   tick=(tick+1)&15;
   int j=i*stride;float a=sanitize(l[j]),b=rr?sanitize(rr[j]):a;
   float peak=std::max(std::abs(a),std::abs(b))*dbIn;
   peakIn=std::max(peakIn,peak);
   float x=ch[0].process(a*dbIn,peak,v,sr,-1,hasCab,cabGain);
   float y=ch[1].process(b*dbIn,peak,v,sr,1,hasCab,cabGain);
   fx(x,y);
   auto master=[&](float wet,float raw){
    if(v[Bypass])return raw;
    float z=sanitize(dbOut*wet);
    if(std::abs(z)>.85f)z=std::copysign(.85f+.14f*std::tanh((std::abs(z)-.85f)/.14f),z);
    return z;
   };
   x=master(x,a);y=master(y,b);
   peakOut=std::max({peakOut,std::abs(x),std::abs(y)});
   outL[j]=outR?x:(x+y)*.5f;if(outR)outR[j]=y;
  }
  float k=std::exp(-n/(sr*.26f));
  meter(r.inPeak,peakIn,k);meter(r.outPeak,peakOut,k);_mm_setcsr(old);
 }
};
}
