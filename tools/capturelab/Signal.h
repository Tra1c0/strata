#pragma once
// Offline, finite excerpts. Precomputed Blackman-windowed sinc phases.
Buffer convertRate(const Buffer& src,int in,int out,int count) {
    constexpr int radius=32;
    int period=out/std::gcd(in,out);
    double fc=std::min(1.,double(out)/in)*.95;
    std::vector<std::array<double,radius*2>> table(period);
    for(int p=0;p<period;p++){
        double frac=double((int64_t(p)*in)%out)/out,sum=0;
        for(int i=1-radius;i<=radius;i++){
            double x=pi*(i-frac);
            auto& tap=table[p][i+radius-1];
            tap=(std::abs(x)<1e-10?fc:std::sin(x*fc)/x)*
                (.42+.5*std::cos(x/radius)+.08*std::cos(2*x/radius));
            sum+=tap;
        }
        for(auto& tap:table[p])tap/=sum;
    }
    Buffer dest(count);
    for(int k=0;k<count;k++){
        int center=int(int64_t(k)*in/out);
        auto& taps=table[k%period];
        double sum=0;
        for(int i=std::max(1-radius,-center);i<=std::min(radius,int(src.size())-1-center);i++)
            sum+=src[center+i]*taps[i+radius-1];
        dest[k]=float(sum);
    }
    return dest;
}
