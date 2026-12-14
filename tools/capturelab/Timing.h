#pragma once
// High confidence is reserved for a unique near-linear waveform match in
// three disjoint windows. With distorted pairs keep a coarse envelope result.
struct TimingPoint {int lag=0; double r=0, rival=0;};
TimingPoint matchWindow(const Buffer& di,const Buffer& ref,int mid) {
    constexpr int n=65536, width=32768, lim=7200;
    int lo=mid-width/2, hi=lo+width;
    audiofft::AudioFFT fft;fft.init(n);
    Buffer x(n),ar(n/2+1),ai(n/2+1),br(n/2+1),bi(n/2+1);
    std::copy(di.begin()+lo,di.begin()+hi,x.begin()+lim);
    double power=std::inner_product(x.begin(),x.end(),x.begin(),0.);
    if(power<1e-8)return {};
    fft.fft(x.data(),ar.data(),ai.data());
    std::fill(x.begin(),x.end(),0);
    std::copy(ref.begin()+lo-lim,ref.begin()+hi+lim,x.begin());
    fft.fft(x.data(),br.data(),bi.data());
    for(size_t i=0;i<ar.size();i++){
        auto r=ar[i]*br[i]+ai[i]*bi[i];
        ai[i]=ar[i]*bi[i]-ai[i]*br[i]; ar[i]=r;
    }
    fft.ifft(x.data(),ar.data(),ai.data());
    double q=std::inner_product(ref.begin()+lo-lim,ref.begin()+hi-lim,ref.begin()+lo-lim,0.);
    TimingPoint best;
    for(int k=-lim;k<=lim;k++){
        int i=(n+k)%n;
        x[i]=q<1e-8?0:float(x[i]/std::sqrt(power*q));
        if(std::abs(x[i])>std::abs(best.r))best={k,x[i],0};
        q+=double(ref[hi+k])*ref[hi+k]-double(ref[lo+k])*ref[lo+k];
    }
    for(int k=-lim;k<=lim;k++)
        if(std::abs(k-best.lag)>8)best.rival=std::max(best.rival,double(std::abs(x[(n+k)%n])));
    return best;
}
struct Sync {
    int lag=0,sign=0;double score=-2;bool ok=false,drift=false;
    J points=J::array();
};
Sync syncPair(const Buffer& di,const Buffer& ref){
    Sync s;
    int lo=7201,hi=-7201,sign=0,count=0;
    bool conflict=false;
    for(int mid:{rate,3*rate,5*rate}){
        auto t=matchWindow(di,ref,mid);
        s.points.push_back({{"lag",t.lag},{"r",t.r},{"rival",t.rival}});
        if(std::abs(t.r)<.72||std::abs(t.r)-t.rival<.05)continue;
        int polarity=t.r<0?-1:1;
        if(sign && sign!=polarity)conflict=true;
        sign=polarity; count++;
        lo=std::min(lo,t.lag);hi=std::max(hi,t.lag);
    }
    auto a=env(di),b=env(ref);
    int k0=0;
    for(int k=-15;k<=15;k++){
        double r=corr(a,b,k,0,600);
        if(r>s.score){k0=k;s.score=r;}
    }
    s.drift=conflict||hi-lo>1||(count>0&&count<3);
    if(s.drift)return s;
    if(count==3 && std::max(std::abs(lo),std::abs(hi))<7200){
        s.ok=true;s.lag=(lo+hi)/2;s.sign=sign;
        return s;
    }
    double other=-2;
    for(int k=-15;k<=15;k++)if(std::abs(k-k0)>3)other=std::max(other,corr(a,b,k,0,600));
    s.ok=s.score>.56&&s.score-other>.04&&std::abs(k0)<15;
    for(int i=0;i<600;i+=200){
        double local=corr(a,b,k0,i,i+200);
        s.ok&=local>.23;
        for(int k=-15;k<=15;k++)
            if(std::abs(k-k0)>2 && corr(a,b,k,i,i+200)>local+.10)s.ok=false;
    }
    if(s.ok)s.lag=step*k0;
    return s;
}
