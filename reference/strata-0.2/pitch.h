#pragma once
#include <atomic>
#include <array>
#include <cmath>
#include <algorithm>
namespace strata_ref {
// Audio writes a decimated input history; pitch estimation only runs in the editor.
struct Tuner {
 static constexpr int N=1024;
 std::atomic<float> data[N]{};
 std::atomic<unsigned> published{0};
 std::atomic<float> rate{6000};
 std::atomic<bool> enabled{false};
 int div=8,accum=0;unsigned index=0;
 float sum=0;
 void prepare(float sr){
  div=int(std::round(sr/6000.f));rate=sr/div;
  accum=0;sum=0;index=0;published=0;
  for(auto& d:data)d.store(0);
 }
 void feed(float sample){
  sum+=sample;
  if(++accum==div){
   data[index%N].store(sum/div,std::memory_order_relaxed);index++;
   published.store(index,std::memory_order_release);accum=0;sum=0;
  }
 }
 float frequency()const{
  unsigned end=published.load(std::memory_order_acquire);
  float x[768],d[224]{};
  for(unsigned i=0;i<768;i++)x[i]=data[(end-768+i)%N].load(std::memory_order_relaxed);
  float energy=0;for(int j=512;j<768;j++)energy+=x[j]*x[j];
  if(energy<.00015f)return 0;
  float sr=rate.load(),total=0;
  // Cumulative mean-normalised squared difference (YIN), refined at the first deep minimum.
  for(int lag=1;lag<224;lag++){
   float err=0;
   for(int i=224;i<768;i++){float z=x[i]-x[i-lag];err+=z*z;}
   total+=err;d[lag]=total>1.e-10f?err*lag/total:1;
   int t=lag-1;
   if(t>=5&&d[t]<.18f&&d[t]<d[t-1]&&d[t]<=d[t+1]){
    float dt=.5f*(d[t-1]-d[t+1])/std::max(1.e-12f,d[t-1]+d[t+1]-2*d[t]);
    return sr/(t+dt);
   }
  }
  return 0;
 }
};
}
