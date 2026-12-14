#pragma once
// Descriptors are separate from the rank. A quiet section may contain music.
J descriptors(const Buffer& x) {
    auto levels=env(x);
    auto sorted=levels;
    std::sort(sorted.begin(),sorted.end());
    auto rms=std::sqrt(std::inner_product(x.begin(),x.end(),x.begin(),0.)/x.size());
    J result={{"peak_dbfs",db20(peak(x))},{"rms_dbfs",db20(rms)},{"crest_db",db20(peak(x)/std::max(rms,1.e-10))},
              {"p90_minus_p10_db",sorted[540]-sorted[60]},{"quiet_p10_relative_db",sorted[60]}};
    std::vector<double> attacks,stops;
    Buffer low(x.size()); double y=0;
    for(size_t i=0;i<x.size();i++){y+=.0233*(x[i]-y);low[i]=float(y);}
    auto bass=env(low);
    for(int i=4;i<585;i++){
        if(levels[i]>-15 && levels[i]-levels[i-2]>9){
            double attack=*std::max_element(levels.begin()+i,levels.begin()+i+3);
            double body=std::accumulate(levels.begin()+i+4,levels.begin()+i+9,0.)/5;
            if(body>-26)attacks.push_back(attack-body);
            i+=9;
        }else if(levels[i-2]>-16 && levels[i]-levels[i-2]<-12 &&
                 *std::max_element(levels.begin()+i,levels.begin()+i+10)<-18){
            stops.push_back(std::accumulate(bass.begin()+i+4,bass.begin()+i+10,0.)/6-bass[i-2]);
            i+=10;
        }
    }
    auto summary=[](std::vector<double>& v){
        std::sort(v.begin(),v.end());
        J out={{"events",v.size()},{"median_db",nullptr},{"iqr_db",nullptr}};
        if(v.size()>=3){
            out["median_db"]=(v[v.size()/2]+v[(v.size()-1)/2])/2;
            out["iqr_db"]=v[v.size()*3/4]-v[v.size()/4];
        }
        return out;
    };
    result["attack_body"]=summary(attacks);result["low_tail"]=summary(stops);
    return result;
}
J parameters(const Rig& r){
    J params;
    for(int i=0;i<Count;i++)params[defs[i].id]=r.v[i];
    return params;
}
std::string sessionId(){
    std::random_device rng;std::ostringstream s;
    for(int i=0;i<4;i++)s<<std::uppercase<<std::hex<<std::setw(8)<<std::setfill('0')<<rng();
    return s.str();
}
