// Strata Capture Lab. File-only, 6 s excerpts. Separate executable, no ASIO access.
#include "amp/AmpSlot.h"
#include "core/Engine.h"
#include "fx1/Biquad.h"
#include <AudioFFT.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <numeric>
#include <cstring>
#include <iomanip>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <bcrypt.h>
#else
#include <openssl/sha.h>
#endif

namespace fs = std::filesystem;
using J = nlohmann::json;
using Buffer = std::vector<float>;
using namespace strata;
constexpr int rate=48000, frames=6*rate, warm=rate/2, step=480;
constexpr double pi=3.141592653589793;
void check(bool ok, const char* message) { if(!ok) throw std::runtime_error(message); }
std::string read(const fs::path& p, size_t max=16000000) {
    check(fs::is_regular_file(p) && fs::file_size(p)<=max,"Datei fehlt oder ist zu gross.");
    std::ifstream f(p,std::ios::binary);
    std::string s(fs::file_size(p),0);
    check(bool(f.read(s.data(),s.size())),"Datei nicht lesbar.");
    return s;
}
void save(const fs::path& p,const std::string& data) {
    std::ofstream f(p,std::ios::binary);
    f.write(data.data(),data.size()); f.close();
    check(bool(f),"Schreibfehler. Freien Speicher pruefen.");
}
std::string hash(const std::string& data) {
    unsigned char h[32];
#ifdef _WIN32
    BCRYPT_ALG_HANDLE alg=nullptr;
    check(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0,"SHA-256");
    auto rc=BCryptHash(alg,nullptr,0,(PUCHAR)data.data(),(ULONG)data.size(),h,32);
    BCryptCloseAlgorithmProvider(alg,0);
    check(rc==0,"SHA-256");
#else
    SHA256((unsigned char*)data.data(),data.size(),h);
#endif
    std::ostringstream s;
    for(int c:h) s<<std::hex<<std::setw(2)<<std::setfill('0')<<c;
    return s.str();
}
template<typename T> T get(const char* p) { T v; std::memcpy(&v,p,sizeof v); return v; }

#include "Signal.h"
// WAV PCM and float, first or second channel. One shared clock per pair.
// Only the analysis window is read. No resampling or scaling of the source file.
Buffer wav(const fs::path& p,double start,int channel,int* native=nullptr) {
    std::ifstream f(p,std::ios::binary);
    char h[48]{};
    check(f.read(h,12) && !memcmp(h,"RIFF",4)&&!memcmp(h+8,"WAVE",4),"Bitte RIFF-WAV verwenden.");
    int format=0,bits=0,channels=0,sr=0,align=0;
    uint64_t data=0,bytes=0,size=fs::file_size(p);
    for(uint64_t i=12;i+8<=size;){
        f.seekg(i);check(bool(f.read(h,8)),"WAV-Header unvollstaendig.");
        auto n=get<uint32_t>(h+4);i+=8;
        check(i+n<=size,"WAV abgeschnitten.");
        if(!memcmp(h,"fmt ",4)){
            check(n>=16&&f.read(h,std::min(n,40u)),"WAV-Format ungueltig.");
            format=get<uint16_t>(h);channels=get<uint16_t>(h+2);sr=get<uint32_t>(h+4);
            align=get<uint16_t>(h+12);bits=get<uint16_t>(h+14);
            if(format==65534&&n>=40)format=get<uint16_t>(h+24);
        } else if(!memcmp(h,"data",4)){data=i;bytes=n;}
        i+=uint64_t(n)+(n&1);
    }
    check(align>0 && bytes%align==0 && data&&(sr==44100||sr==48000||sr==88200||sr==96000)&&channels>=1&&channels<=2&&channel>=0&&channel<channels&&
          align==channels*(bits/8)&&((format==1&&(bits==16||bits==24||bits==32))||
          (format==3&&(bits==32||bits==64))),"44.1/48/88.2/96 kHz WAV mono/stereo, PCM 16/24/32 oder Float 32/64 erforderlich. Kanal pruefen.");
    check(std::isfinite(start)&&start>=0&&start<=double(bytes/align)/sr,"Startzeit ungueltig.");
    if(native)*native=sr;
    int length=sr*6;
    int64_t at=std::llround(start*sr),pre=std::min<int64_t>(at,sr/2);
    check(uint64_t(at+length)<=bytes/align,"Ab Startzeit muessen mindestens 6 Sekunden uebrig sein.");
    f.seekg(data+(at-pre)*align);
    std::string raw(size_t(pre+length)*align,0);
    check(bool(f.read(raw.data(),raw.size())),"Lesefehler.");
    Buffer a(sr/2+length);
    for(int i=0;i<pre+length;i++){
        auto q=raw.data()+size_t(i)*align+channel*(bits/8);
        double v;
        if(format==3)v=bits==32?get<float>(q):get<double>(q);
        else if(bits==16)v=get<int16_t>(q)/32768.;
        else if(bits==32)v=get<int32_t>(q)/2147483648.;
        else v=(get<uint16_t>(q)+int(get<int8_t>(q+2))*65536)/8388608.;
        check(std::isfinite(v)&&std::abs(v)<32,"Ungueltige oder extreme WAV-Samples.");
        a[sr/2-pre+i]=float(v);
    }
    if(sr!=rate)return convertRate(a,sr,rate,warm+frames);
    return a;
}
double db20(double v){return 20*std::log10(std::max(v,1e-10));}
double peak(const Buffer& a){double v=0;for(float x:a)v=std::max(v,std::abs(double(x)));return v;}
Buffer cut(const Buffer& a,int lag=0){
    Buffer out(frames);
    for(int i=0;i<frames;i++){
        int j=warm+i+lag;
        if(j>=0&&j<int(a.size()))out[i]=a[j];
    }
    return out;
}
std::vector<double> env(const Buffer& a) {
    std::vector<double> v;
    for(int i=0;i+step<=int(a.size());i+=step){
        double e=0;
        for(int k=i;k<i+step;k++)e+=double(a[k])*a[k];
        v.push_back(db20(std::sqrt(e/step)));
    }
    double hi=*std::max_element(v.begin(),v.end());
    for(auto& d:v)d=std::max(d-hi,-42.);
    return v;
}
double corr(const std::vector<double>& a,const std::vector<double>& b,int lag,int lo,int hi){
    double x=0,y=0,xx=0,yy=0,xy=0;int n=0;
    for(int i=lo;i<hi;i++){
        if(i+lag<0||i+lag>=int(b.size()))continue;
        double u=a[i],v=b[i+lag];x+=u;y+=v;xx+=u*u;yy+=v*v;xy+=u*v;n++;
    }
    return (n*xy-x*y)/std::sqrt(std::max(1e-10,(n*xx-x*x)*(n*yy-y*y)));
}
#include "Timing.h"
constexpr int hz[]={125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000};
using Bands=std::array<double,19>;
Bands spectrum(const Buffer& a){
    constexpr int n=4096;
    audiofft::AudioFFT fft;fft.init(n);
    Buffer x(n),r(n/2+1),im(n/2+1);
    std::vector<double> energy;
    for(int i=0;i+n<=frames;i+=n)energy.push_back(std::inner_product(a.begin()+i,a.begin()+i+n,a.begin()+i,0.0));
    auto sorted=energy;std::sort(sorted.begin(),sorted.end());
    std::vector<Bands> rows;
    for(size_t j=0;j<energy.size();j++){
        if(energy[j]<=std::max(1.e-9,sorted[sorted.size()*9/10]*.04))continue;
        for(int i=0;i<n;i++)x[i]=float(a[j*n+i]*(.5-.5*std::cos(2*pi*i/(n-1))));
        fft.fft(x.data(),r.data(),im.data());
        Bands b{};
        for(int k=0;k<19;k++){
            double p=1e-13;
            for(int i=int(std::round(hz[k]*.8908987*n/rate));i<int(std::round(hz[k]*1.122462*n/rate));i++)
                p+=r[i]*r[i]+im[i]*im[i];
            b[k]=10*std::log10(p);
        }
        double mid=std::accumulate(b.begin()+5,b.begin()+14,0.)/9;
        for(auto& v:b)v=std::max(-48.,v-mid);
        rows.push_back(b);
    }
    check(rows.size()>=8,"Zu wenig Signal. Andere Stelle oder anderen Kanal waehlen.");
    Bands med{};
    for(int k=0;k<19;k++){
        std::vector<double> v;for(auto& b:rows)v.push_back(b[k]);
        std::sort(v.begin(),v.end());med[k]=(v[v.size()/2]+v[(v.size()-1)/2])*.5;
    }
    return med;
}
// BS.1770 K weighting at 48 kHz. Absolute and relative gates on 400 ms windows.
double loudness(const Buffer& a){
    fx1::Biquad shelf{1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,.73248077421585};
    fx1::Biquad hp{1,-2,1,-1.99004745483398,.99007225036621};
    std::vector<double> sum{0},power;
    for(auto x:a){double v=hp.tick(shelf.tick(x));sum.push_back(sum.back()+v*v);}
    for(int i=19200;i<=frames;i+=4800)power.push_back((sum[i]-sum[i-19200])/19200.);
    auto gated=[&](double floor){
        double s=0;int n=0;
        for(auto p:power)if(p>floor){s+=p;n++;}
        check(n>0,"Kein messbarer Klang. Startzeit, Gate oder Eingangspegel pruefen.");
        return s/n;
    };
    double floor=std::pow(10.,(-70+.691)/10);
    return -.691+10*std::log10(gated(std::max(floor,gated(floor)*.1)));
}
struct Rig{
    std::string name,model;
    Values v{};
    Buffer audio;
    Bands gap{};
    double score=0,colour=0,shape=0;
};
Rig render(Rig r,const Buffer& dry,const Bands& goal,const Buffer& target,const Sync& sync){
    std::cout<<"  Render "<<r.name<<" ..."<<std::endl;
    IrExchange ir;Tuner tuner;Engine e(ir,tuner);e.prepare(rate);
    if(!r.model.empty()){
        std::string err;
        auto m=amp::Capture::load(r.model,rate,amp::Quality::Full,0,err);
        if(!m)throw std::runtime_error(err);
        e.amp().captures().post(std::move(m));e.amp().setCabOverride(1);
    }
    Buffer y(dry.size());
    for(size_t i=0;i<dry.size();i+=128)
        e.process(r.v,dry.data()+i,nullptr,y.data()+i,nullptr,int(std::min<size_t>(128,dry.size()-i)));
    r.audio=cut(y);
    if(sync.lag>0)std::fill(r.audio.end()-sync.lag,r.audio.end(),0.f);
    if(sync.lag<0)std::fill_n(r.audio.begin(),-sync.lag,0.f);
    auto b=spectrum(r.audio);
    double weight=0;r.colour=0;
    for(int k=0;k<19;k++){
        double w=k<3?.25:k<6?.65:k<16?1:.5;
        r.gap[k]=goal[k]-b[k];weight+=w;r.colour+=w*std::abs(r.gap[k]);
    }
    r.colour/=weight;
    r.shape=1-std::clamp(corr(env(target),env(r.audio),0,15,585),-1.,1.);
    r.score=r.colour+(sync.ok?4*r.shape:0.);
    return r;
}
std::string xmlEscape(const std::string& raw){
    std::string s;
    for(char c:raw){
        if(c=='"')s+="&quot;";
        else if(c=='&')s+="&amp;";
        else if(c=='<')s+="&lt;";
        else if(c=='>')s+="&gt;";
        else if(c=='\n')s+="&#10;";
        else if(c=='\r')s+="&#13;";
        else s+=c;
    }
    return s;
}
std::string preset(const Rig& r){
    std::ostringstream s;
    s<<R"(<STRATA version="3" program="0" inputChannel="0"><PARAMETERS>)"<<std::setprecision(9);
    for(int i=0;i<Count;i++)s<<"<PARAM id=\""<<defs[i].id<<"\" value=\""<<r.v[i]<<"\"/>";
    s<<R"(</PARAMETERS><Impulse name="" length="0" data="0."/><Impulses/><Capture calibrate="0" interfaceDbu="12" quality="full" cab=")";
    if(r.model.empty())s<<"0";
    else s<<"1\" file=\""<<r.name<<".nam\" json=\""<<xmlEscape(r.model);
    s<<R"("/><Midi/><Metronome bpm="120" level="-12"/></STRATA>)";
    auto body=s.str();uint32_t len=uint32_t(body.size());
    return std::string("VC2!")+std::string((char*)&len,4)+body+'\0';
}
std::string base64(const std::string& s){
    static constexpr char table[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;unsigned bits=0;int n=0;
    for(unsigned char c:s){
        bits=(bits<<8)|c;n+=8;
        while(n>=6){n-=6;out+=table[(bits>>n)&63];}
    }
    if(n)out+=table[(bits<<(6-n))&63];
    while(out.size()%4)out+='=';
    return out;
}
struct Job{
    fs::path data,target,dry,out,previous;
    double start=0,probe=0,trim=0;
    int channel=0,diChannel=0;
    bool pair=false;
};
std::string fmt(double d){
    std::ostringstream s;s<<std::fixed<<std::setprecision(2)<<d;return s.str();
}
std::string sampleHash(const Buffer& b){return hash(std::string((const char*)b.data(),b.size()*4));}
#include "Measures.h"
void run(Job job){
    check(!fs::exists(job.out),"Neuen Ausgabeordner waehlen.");
    auto session=sessionId();
    J previous;
    const bool frozen=!job.previous.empty();
    if(frozen){
        previous=J::parse(read(job.previous,1000000));
        check(previous.at("version")==2&&previous.at("engine")=="0.4.3"&&previous.at("rank").size()==3,"Unpassender Lauf.");
        job.trim=previous.at("trim_db").get<double>();
    }
    int targetRate=rate,dryRate=rate;
    auto raw=wav(job.target,job.start,job.channel,&targetRate);
    Buffer dry;
    check(!job.pair||!job.dry.empty(),"DI fehlt.");
    if(job.dry.empty()){
        auto demo=read(job.data/"phrase.pcm");
        check(demo.size()>=2*frames,"Demo fehlt.");
        dry.resize(warm+frames);
        for(int i=0;i<frames;i++)dry[warm+i]=get<int16_t>(demo.data()+2*i)/32768.f;
    }else dry=wav(job.dry,job.pair?job.start:job.probe,job.diChannel,&dryRate);
    check(peak(cut(dry))>1.e-5,"DI zu leise. Startzeit oder Kanal pruefen.");
    check(std::isfinite(job.trim)&&std::abs(job.trim)<=24,"Trim muss zwischen -24 und 24 dB liegen.");
    auto sync=job.pair?syncPair(cut(dry),cut(raw)):Sync{};
    bool paired=job.pair&&sync.ok;
    check(!job.pair || targetRate==dryRate,"Paar mit gleicher Samplerate exportieren.");
    auto target=cut(raw,sync.lag);
    // Compare the same overlap even when the response extends past the export window.
    if(sync.lag<0)std::fill_n(target.begin(),-sync.lag,0.f);
    auto goal=spectrum(target);
    check(peak(target)>1e-5,"Ziel zu leise. Andere Stelle testen.");
    auto book=read(job.data/"gen2.json",50000);
    auto recipe=J::parse(book);
    if(frozen)check(previous.at("recipe_sha256")==hash(book),"Andere Rig-Rezepte. Vergleich abgebrochen.");
    std::vector<Rig> rigs;
    J attempts=J::array();
    int index=0;
    for(auto& [key,entry]:recipe.at("rigs").items()){
        Rig r;
        r.name=std::array<std::string,3>{"Precision","Obsidian-II","Alloy"}.at(index++);
        auto params=recipe.at("common");params.update(entry.at("params"));
        for(int i=0;i<Count;i++)r.v[i]=defs[i].limit(params.at(defs[i].id).get<float>());
        r.v[Input]=float(job.trim);
        if(entry.contains("capture")){
            r.model=read(job.data/(r.name+".nam"));
            check(hash(r.model)==entry.at("capture").at("sha256").get<std::string>(),"Falsche NAM-Datei.");
        }
        if(frozen){
            auto& rank=previous.at("rank");
            auto it=std::find_if(rank.begin(),rank.end(),[&](const J& item){return item.at("name")==r.name;});
            check(it!=rank.end() && it->at("model")== (r.model.empty()?"":hash(r.model)),"Modell im alten Lauf passt nicht.");
            for(int i=0;i<Count;i++){
                float value=it->at("params").at(defs[i].id).get<float>();
                check(value==defs[i].limit(value),"Ungueltige Regler im alten Lauf.");
                r.v[i]=value;
            }
            check(r.v[Input]==float(job.trim) && (r.v[Model]==3)==!r.model.empty(),"Trim oder Modell passt nicht.");
        }
        auto best=render(r,dry,goal,target,sync);
        auto log=[&](const Rig& z,const char* what){
            attempts.push_back({{"rig",z.name},{"pass",what},{"score",z.score},{"colour_db",z.colour},{"params",parameters(z)}});
        };
        log(best,frozen?"frozen":"base");
        if(!frozen&&paired&&index==2){
            auto t=r;t.v[Touch]=100;
            auto next=render(t,dry,goal,target,sync);log(next,"touch");
            if(next.score<best.score)best=std::move(next);
        }
        if(!frozen&&paired&&best.score>.08){
            auto t=best;
            t.v[Gain]=defs[Gain].limit(t.v[Gain]-7.f);
            auto lower=render(t,dry,goal,target,sync);log(lower,"gain_down");
            if(lower.score<best.score)best=std::move(lower);
            t.v[Gain]=defs[Gain].limit(r.v[Gain]+7.f);
            auto higher=render(t,dry,goal,target,sync);log(higher,"gain_up");
            if(higher.score<best.score)best=std::move(higher);
        }
        if(!frozen&&best.colour>.15){
            auto alt=best;
            alt.v[Cabinet]=alt.v[Cabinet]==0?1:0;
            auto other=render(alt,dry,goal,target,sync);log(other,"cab");
            if(other.score<best.score)best=std::move(other);
        }
        if(!frozen&&best.colour>.15){
            auto adj=best;
            for(int i=0;i<19;i++){
                double sm=(best.gap[std::max(0,i-1)]+2*best.gap[i]+best.gap[std::min(18,i+1)])/4;
                int id=FineFirst+8+i;
                adj.v[id]=defs[id].limit(adj.v[id]+float(std::clamp(.45*sm,-2.,2.)));
            }
            auto next=render(adj,dry,goal,target,sync);log(next,"eq");
            if(next.score<best.score)best=std::move(next);
        }
        rigs.push_back(std::move(best));
    }
    check(rigs.size()==3,"Drei Rigs erforderlich.");
    std::sort(rigs.begin(),rigs.end(),[](auto& a,auto& b){return a.score<b.score;});
    std::array<int,3> order{0,1,2};
    std::mt19937 gen(std::random_device{}());std::shuffle(order.begin(),order.end(),gen);
    std::vector<Buffer> sounds{target};
    for(int i:order)sounds.push_back(rigs[i].audio);
    double level=-21;
    for(auto& a:sounds){
        for(int j=0;j<480;j++){a[j]*=j/480.f;a[frames-1-j]*=j/480.f;}
        level=std::min(level,loudness(a)-db20(peak(a))-5);
    }
    std::string pcm; J listen=J::array();
    for(auto& a:sounds){
        double g=std::pow(10.,(level-loudness(a))/20);
        auto start=pcm.size();
        for(float x:a){
            int16_t v=int16_t(std::lround(32767*x*g));pcm.append((char*)&v,2);
        }
        Buffer encoded(frames);
        for(int i=0;i<frames;i++)encoded[i]=get<int16_t>(pcm.data()+start+i*2)/32768.f;
        double lu=loudness(encoded),tp=db20(peak(convertRate(encoded,rate,4*rate,frames*4)));
        check(std::abs(lu-level)<.09 && tp < -1.,"Hoerpegel ausserhalb der Toleranz. Andere Stelle testen.");
        listen.push_back({{"lufs",lu},{"peak_db_4x",tp},{"gain_db",db20(g)}});
    }
    const auto& best=rigs[0];
    int band=0;
    for(int i=1;i<19;i++)if(std::abs(best.gap[i])>std::abs(best.gap[band]))band=i;
    const bool ambiguous=rigs[1].score-best.score<.35;
    std::string mode=paired?(sync.sign?"Paar plausibel (Wellenform)":"Paar plausibel (10-ms-Raster)"):job.pair?"Timing unsicher. Nur Klangfarbe":"Unabhängige Klangreferenz";
    bool weak=best.colour>3.5 || (paired&&best.shape>.3);
    std::string note=mode+". ";
    if(frozen)note+="Feste Presets aus dem vorherigen Lauf. ";
    if(sync.drift)note+="Zeitversatz oder Polarität nicht durchgehend bestätigt. ";
    if(weak)note+="Kein belastbarer Treffer in dieser Auswahl. ";
    else if(ambiguous)note+="Kein klarer Abstand zwischen den ersten beiden Vorschlägen. ";
    if(std::abs(best.gap[band])<.01)note+="Alle 19 Bandabweichungen unter 0,01 dB.";
    else note+="Größte relative Bandabweichung bei "+std::to_string(hz[band])+" Hz, Ziel minus "+best.name+" "+fmt(best.gap[band])+" dB.";
    if(peak(cut(raw))>=.9999||peak(cut(dry))>=.9999)note+=" Vollaussteuerung erreicht. Clipping prüfen.";
    auto nextTest=job.pair&&!paired?"Identischen Take mit gleichem Start exportieren und Bypass prüfen.":
        !paired?"Dieselbe DI vor und nach dem Amp exportieren. Anschläge und Bassausklang vergleichen.":
        frozen?"Dieselben Kandidaten blind mit einer einfacheren Gain-Einstellung vergleichen.":
        "Die drei festen Presets auf einem zweiten Riff mit unverändertem Eingangspegel prüfen.";
    J gap={{"schema",1},{"case","LAB-"+session.substr(0,12)},{"engine","0.4.3"},{"mode",paired?"paired":"wet_only"},
        {"class",job.pair&&!paired?"measurement":(ambiguous||!paired?"unidentifiable":"search")},{"status","open"},{"stage","analysis"},
        {"observation",note},{"evidence",J::array({J{{"measure","Mittlerer gewichteter Bandabstand"},{"value",best.colour},{"unit","dB"},{"n",1},{"origin","measured"}}})},
        {"unknown",J::array({"Originalregler","Übertragbarkeit auf andere Riffs"})},
        {"alternatives",J::array({"Spielweise und Tonlage","Cab und Mikrofonierung","Begrenzte Rig-Auswahl"})},
        {"next_test",nextTest},
        {"acceptance",J::array({"Abweichung auf einem neuen Take kleiner, ohne schlechtere Blindwahl."})},
        {"limitations",J::array({"Eine Passage, drei Rig-Familien. Keine Aussage über fehlende DSP-Funktionen."})}};
    J manifest={{"version",2},{"session",session},{"recipe_sha256",hash(book)},
        {"analysis_hz",rate},{"duration_s",6},{"interface_dbu",nullptr},{"original_cab",nullptr},{"original_fx",nullptr},
        {"training_allowed",false},{"frozen",frozen},{"weak",weak},{"ambiguous",ambiguous},
        {"target_stats",descriptors(target)},{"dry_stats",descriptors(cut(dry))},{"frequencies",hz},{"engine","0.4.3"},{"start_s",job.start},{"trim_db",job.trim},
        {"probe_s",job.pair?job.start:job.probe},{"reference_channel",job.channel+1},{"di_channel",job.diChannel+1},
        {"target_window",sampleHash(raw)},{"probe_window",sampleHash(dry)},{"demo",job.dry.empty()},
        {"pair_requested",job.pair},{"pair_plausible",paired},{"offset_ms",paired?J(sync.lag/48.):J(nullptr)},
        {"lag_samples_48k",paired?J(sync.lag):J(nullptr)},{"polarity",sync.sign?J(sync.sign):J(nullptr)},
        {"drift_or_conflict",sync.drift},{"waveform_points",sync.points},{"target_hz",targetRate},{"dry_hz",dryRate},
        {"correlation",job.pair?J(sync.score):J(nullptr)},{"trials",attempts},{"listen_lufs",level},{"listen",listen},{"mode",mode},{"note",note}};
    if(frozen){
        manifest["parent_sha256"]=hash(read(job.previous,1000000));
        manifest["same_windows"]=previous.at("target_window")==manifest.at("target_window")&&previous.at("probe_window")==manifest.at("probe_window");
        manifest["same_probe"]=previous.at("probe_window")==manifest.at("probe_window");
    }
    for(int k=0;k<3;k++){
        auto& r=rigs[k];auto params=parameters(r);
        manifest["rank"].push_back({{"name",r.name},{"code",std::string(1,'A'+int(std::find(order.begin(),order.end(),k)-order.begin()))},
          {"params",params},{"stats",descriptors(r.audio)},{"envelope_r",paired?J(1-r.shape):J(nullptr)},{"delta_db",r.gap},{"distance_db",r.colour},{"score",r.score},{"model",r.model.empty()?"":hash(r.model)}});
    }
    if(frozen){
        for(auto& row:manifest["rank"])for(const auto& old:previous.at("rank"))
            if(old.at("name")==row.at("name"))row["prior_distance_db"]=old.at("distance_db").get<double>();
    }
    J inventory;
    for(const auto& d:defs)inventory[d.id]={{"min",d.min},{"max",d.max},{"steps",d.steps},{"unit",d.unit}};
    manifest["controls"]=inventory;
    auto html=read(job.data/"result.html",100000);
    auto insert=[&](std::string key,const std::string& value){auto p=html.find(key);check(p!=std::string::npos,"HTML fehlt.");html.replace(p,key.size(),value);};
    auto view=manifest;view.erase("trials");view.erase("controls");
    insert("__INFO__",view.dump());insert("__PCM__",base64(pcm));
    check(fs::create_directories(job.out),"Ausgabeordner existiert schon. Bitte neuen Ordner verwenden.");
    for(auto& r:rigs)save(job.out/(r.name+".strata"),preset(r));
    save(job.out/"manifest.json",manifest.dump(2));save(job.out/"gaps.json",J::array({gap}).dump(2));
    save(job.out/"FUER-CLAUDE.md","# Capture Lab · Offene Frage\n\n"+note+"\n\nRang 1 auf diesem Ausschnitt ist "+best.name+
        ". Der Suchraum umfasst drei Rig-Familien und begrenzte EQ-Korrekturen.\n\n"+gap["next_test"].get<std::string>()+
        "\n\nSpitzenfaktor Ziel "+fmt(manifest["target_stats"]["crest_db"])+" dB, Kandidat "+fmt(manifest["rank"][0]["stats"]["crest_db"])+" dB. "+
        "Die Abweichung kann durch Spielweise, Box oder Pegel entstehen. Keine bestätigte DSP-Grenze. Keine Originalparameter ableitbar.\n");
    save(job.out/"Start.html",html);
}
#ifdef _WIN32
fs::path choose(const wchar_t* title,bool json=false){
    wchar_t file[32768]{};
    OPENFILENAMEW dialog{};dialog.lStructSize=sizeof(dialog);dialog.lpstrTitle=title;
    dialog.lpstrFilter=json?L"Lab-Manifest\0manifest.json\0\0":L"WAV 44.1/48/88.2/96 kHz\0*.wav\0\0";dialog.lpstrFile=file;dialog.nMaxFile=32768;
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    if(!GetOpenFileNameW(&dialog))return {};
    return file;
}
double ask(const char* label,double fallback){
    std::cout<<label<<" ["<<fallback<<"] > "<<std::flush;
    std::string s;std::getline(std::cin,s);
    if(s.empty())return fallback;
    std::replace(s.begin(),s.end(),',','.');
    size_t n=0;double v=std::stod(s,&n);check(n==s.size()&&std::isfinite(v),"Ungueltige Zahl.");
    return v;
}
int wmain(int argc,wchar_t** argv){
#else
int main(int argc,char** argv){
#endif
    Job j;
    try{
#ifdef _WIN32
        if(argc==1){
            SetConsoleOutputCP(CP_UTF8);
            wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,32768);
            auto folder=fs::path(path).parent_path();
            j.data=folder/"data";
            std::cout<<"\n  S T R A T A   /   CAPTURE LAB   01\n\n"
                     <<"  1   Fertige Gitarrenspur + Strata-Demo\n"
                     <<"  2   Fertige Gitarrenspur + eigene unabhaengige DI\n"
                     <<"  3   DI und Amp-Spur desselben Takes\n\n"
                     <<"  WAV 44.1/48/88.2/96 kHz. Ab Startzeit 6 Sekunden. Enter = Vorgabe.\n\n";
            auto mode=ask("Modus",1);check(mode==1||mode==2||mode==3,"Modus 1 bis 3.");
            j.target=choose(L"Ziel: fertige Gitarrenspur / Amp-Ausgang");
            if(j.target.empty())return 0;
            j.start=ask("Start der Zielspur in Sekunden",0);
            auto channel=ask("Zielkanal 1 oder 2",1);check(channel==1||channel==2,"Kanal 1 oder 2.");
            j.channel=int(channel)-1;
            if(mode!=1){
                j.pair=mode==3;
                j.dry=choose(L"Trockene DI (ohne Amp)");if(j.dry.empty())return 0;
                if(!j.pair)j.probe=ask("Start der DI in Sekunden",0);
                channel=ask("DI-Kanal 1 oder 2",1);check(channel==1||channel==2,"Kanal 1 oder 2.");
                j.diChannel=int(channel)-1;
            }
            auto checkDI=j.dry.empty()?Buffer{}:wav(j.dry,j.pair?j.start:j.probe,j.diChannel);
            double trim=j.dry.empty()?-1:std::clamp(std::round(-8.5-db20(peak(cut(checkDI)))),-24.,24.);
            if(ask("Regler aus einem frueheren Lauf festhalten? 0 = Nein, 1 = Ja",0)==1){
                j.previous=choose(L"Frueheren Lauf laden",true);if(j.previous.empty())return 0;
            }else j.trim=ask("Input-Trim in dB (bei bekanntem Wert diesen eingeben)",trim);
            j.out=folder/"Ergebnisse"/("Take-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count()));
            run(j);
            std::wcout<<L"\nFertig: "<<j.out.wstring()<<L"\n";
            if((INT_PTR)ShellExecuteW(nullptr,L"open",(j.out/"Start.html").c_str(),nullptr,nullptr,SW_SHOW)<=32)
                std::cout<<"Im Ergebnisordner Start.html oeffnen.\n";
            std::cout<<"Enter zum Schliessen.";std::cin.get();return 0;
        }
#endif
        if(argc==4 && fs::path(argv[1])=="--timing"){
            auto t=syncPair(cut(wav(argv[2],0,0)),cut(wav(argv[3],0,0)));
            J info={{"paired",t.ok},{"lag_samples_48k",t.ok?J(t.lag):J(nullptr)},
                {"polarity",t.sign?J(t.sign):J(nullptr)},{"conflict",t.drift},{"points",t.points}};
            std::cout<<info.dump()<<std::endl;
            return 0;
        }
        check(argc==8||argc==10||argc==11,"Lab data target.wav dry.wav|demo output start_s dry_s|pair trim_db [targetCh dryCh [manifest.json]]");
        j.data=argv[1];j.target=argv[2];if(fs::path(argv[3])!="demo")j.dry=argv[3];j.out=argv[4];
        auto number=[](const fs::path& v){
            auto s=v.string();size_t used=0;double x=std::stod(s,&used);
            check(used==s.size()&&std::isfinite(x),"Ungueltige Zahl.");
            return x;
        };
        j.start=number(argv[5]);j.pair=fs::path(argv[6])=="pair";
        if(!j.pair)j.probe=number(argv[6]);
        j.trim=number(argv[7]);
        if(argc==11)j.previous=argv[10];
        if(argc>=10){
            auto a=number(argv[8]),b=number(argv[9]);
            check((a==1||a==2)&&(b==1||b==2),"Kanal 1 oder 2.");
            j.channel=int(a)-1;j.diChannel=int(b)-1;
        }
        run(j);return 0;
    }catch(const std::exception& e){
        std::cerr<<"Fehler: "<<e.what()<<std::endl;
        try{
            if(!j.out.empty() && !fs::exists(j.out) && fs::create_directories(j.out)){
                std::string issue="Lauf nicht abgeschlossen. Eingabedateien, Ausschnitt, Pegel, Modellbestand und Schreibrechte lokal prüfen.";
                J fail={{"schema",1},{"case","LAB-"+sessionId().substr(0,12)},{"engine","0.4.3"},
                    {"class","measurement"},{"mode",j.pair?"paired":"wet_only"},{"status","open"},{"stage","input"},
                    {"observation",issue},{"unknown",J::array({"Klangabstand"})},{"evidence",J::array()},
                    {"alternatives",J::array({"Import","Datenbestand","Ausgabe"})},{"next_test","Mit einem bekannten WAV-Paar erneut prüfen."},
                    {"acceptance",J::array({"Abspielbarer Vergleich oder konkrete Fehlermeldung"})},{"limitations",J::array({"Keine Auswertung"})}};
                save(j.out/"gaps.json",J::array({fail}).dump(2));
                save(j.out/"FUER-CLAUDE.md","# Abgebrochener Lauf\n\n"+issue+"\n");
            }
        }catch(...){}
        if(argc==1){std::cout<<"Enter zum Schliessen.";std::cin.get();}
        return 1;
    }
}
