#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace alpine {
// Plays the recordings of Sound.bin. Needs neither the engine nor a sound card, so it can be tested on its own.
struct Mixer {
    static constexpr int rate=44100;
    // Pitch of the engine recordings at the rev limit: one bank of a V6 fires three times in two turns, at 11,800 a minute.
    static constexpr float top=295;
    struct Clip { std::vector<float> data; float base=0; int cycles=0,channels=1,frames=0; };
    // revs 0-1 of the limit, load 0-1, side -1 left to 1 right, dull 0 near to 1 far away or behind something.
    struct Tone { std::atomic<float> revs=0,load=0,gain=0,pan=0,dull=0; };
    static constexpr int voices=4,most=16;
    Tone engine[voices];
    std::atomic<float> wind=0,speed=0,tyre=0,dirt=0,crowd=0,volume=0;
    // One-shots: the game writes a strength, the mixer takes it.
    std::atomic<float> crash=0,hit=0,cheer=0,lamp=0,tick=0,pop=0;
    // The bangs of the exhaust stand one after the other in their recording, each this long.
    static constexpr int bang=8379;
    std::atomic<bool> hush=false;

    std::vector<Clip> motor;
    std::map<std::string,Clip> clips;
    const Clip *windClip=nullptr,*tyreClip=nullptr,*dirtClip=nullptr,*crowdClip=nullptr,*cheerClip=nullptr,*crashClip=nullptr,*hitClip=nullptr,*popClip=nullptr;

    void load(const std::string &path) {
        std::ifstream in(path,std::ios::binary);
        char mark[4]{};
        uint32_t count=0;
        in.read(mark,4); in.read((char*)&count,4);
        if(!in || std::memcmp(mark,"SND1",4) || count>64) throw std::runtime_error("Cannot read "+path);
        for(uint32_t k=0;k<count;k++) {
            char name[13]{};
            uint32_t head[3]{};
            Clip c;
            in.read(name,12); in.read((char*)&c.base,4); in.read((char*)head,12);
            if(!in || head[1]<1 || head[1]>2 || head[2]<100 || head[2]>rate*60) throw std::runtime_error("Broken sound in "+path);
            c.cycles=int(head[0]); c.channels=int(head[1]); c.frames=int(head[2]);
            std::vector<int16_t> raw(size_t(c.channels)*c.frames);
            in.read((char*)raw.data(),std::streamsize(raw.size()*2));
            if(!in) throw std::runtime_error("Sound file ends early: "+path);
            c.data.resize(raw.size());
            for(size_t i=0;i<raw.size();i++) c.data[i]=raw[i]/32768.f;
            if(c.base>0) motor.push_back(std::move(c)); else clips[name]=std::move(c);
        }
        if(motor.size()<2 || motor.size()>most) throw std::runtime_error("Engine recordings are missing in "+path);
        windClip=&clips.at("wind"); tyreClip=&clips.at("tyre"); dirtClip=&clips.at("dirt"); crowdClip=&clips.at("crowd");
        cheerClip=&clips.at("cheer"); crashClip=&clips.at("crash"); hitClip=&clips.at("hit"); popClip=&clips.at("pop");
        if(popClip->frames<bang*2) throw std::runtime_error("Too few bangs in "+path);
    }

private:
    uint32_t seed=0x1234567;
    float chance() {seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; return seed/4294967296.f;}
    // Smooth curve through four samples. p counts frames.
    static float sample(const Clip &c,double p,int channel) {
        const int i=int(p);
        const float t=float(p-i);
        const auto at=[&](int k) {return c.data[size_t(std::clamp(k,0,c.frames-1))*c.channels+(channel<c.channels?channel:0)];};
        const float a=at(i-1),b=at(i),d=at(i+1),e=at(i+2);
        return b+.5f*t*(d-a+t*(2*a-5*b+4*d-e+t*(3*(b-d)+e-a)));
    }
    // Every sound that lasts is several layers of its recording at once, evenly spread in time. Each swells, fades and starts
    // again somewhere else while the others go on, and the shares of all of them always add up to the same. So nothing ever stops or starts over.
    static constexpr int layers=3,deep=6;
    struct Strand { double at[layers]{}; float age=0; bool on=false; };
    struct Motor {
        Strand strand[most];
        float revs=.27f,load=0,gain=0,pan=0,dull=0,sway=0,goal=0,low=0,low2=0,cut=0;
    } state[voices];
    struct Layer { double at=0; float pace=1; bool swap=false; };
    struct Bed { Layer layer[deep]; float age=0,low[2]{}; bool on=false; };
    struct Shot { double at=-1; float gain=0,pace=1; };
    Bed windBed,tyreBed,dirtBed,crowdBed;
    Shot cheerShot,crashShot,hitShot,popShot[3];
    int popNext=0,popLast=0;
    float airGain=0,airSpeed=0,tyreGain=0,dirtGain=0,crowdGain=0,main=0,quiet=1;
    float lampAge=1,lampGain=0,lampPhase=0,tickAge=1,tickGain=0;
    std::vector<float> echo=std::vector<float>(8192,0.f);
    int turn=0;
    float echoLow[2]{};

    // How loud a layer is at this point of its life, 0 to 1. Three or more of these, evenly spread, add up to a constant,
    // and so do their squares. The sum is level whether the layers are alike or not.
    static float swell(float u) {const float s=std::sin(3.14159265f*u); return s*s;}
    // The next beat to read. at counts beats of the recording. All layers stand at the same point of the engine's cycle of six beats.
    float follow(Strand &g,const Clip &c,float pitch) {
        const double step=pitch/rate;
        // How long a layer lives, in beats. It leaves room to start in different places.
        const double span=std::min(c.cycles*.62,double(pitch)*2.6);
        auto start=[&](int k,double phase,double left) {
            const int places=std::max(1,int((c.cycles-3-span)/6));
            int n=int(chance()*places);
            // Not right beside a layer that sounds already.
            for(int turn=0;turn<places && turn<8;turn++) {
                bool close=false;
                for(int j=0;j<layers;j++) if(j!=k && std::abs(g.at[j]-(phase+6*n))<9) close=true;
                if(!close) break;
                n=(n+1+places/5)%places;
            }
            g.at[k]=1+phase+6*n+left;
        };
        if(!g.on) {
            g.on=true; g.age=chance();
            const double phase=6*chance();
            for(int k=0;k<layers;k++) {
                const float u=g.age+float(k)/layers;
                start(k,phase,0);
                g.at[k]+=6*std::floor((u-std::floor(u))*span/6);
            }
        }
        const float before=g.age;
        g.age+=float(step/span);
        float out=0;
        for(int k=0;k<layers;k++) {
            const float share=float(k)/layers;
            float u=g.age+share;
            if(int(u)!=int(before+share)) start(k,std::fmod(g.at[k]-1,6.),0);
            u-=std::floor(u);
            out+=sample(c,std::min(g.at[k],double(c.cycles-1))*rate/c.base,0)*swell(u);
            g.at[k]+=step;
        }
        if(g.age>=1) g.age-=1;
        return out*(2.f/layers)*1.12f;
    }
    float play(Motor &m,const Tone &t) {
        m.revs+=(t.revs-m.revs)*.0016f;
        // The pedal is heard at once when it goes down and dies away slowly. Holding a speed with short touches would pump otherwise.
        m.load+=(t.load-m.load)*(t.load>m.load?.00030f:.000024f);
        m.gain+=(t.gain-m.gain)*.0012f;
        m.pan+=(t.pan-m.pan)*.0012f;
        m.dull+=(t.dull-m.dull)*.0008f;
        if(m.gain<.0004f) {for(auto &g:m.strand) g.on=false; return 0;}
        // No engine turns perfectly evenly.
        if(chance()<.0006f) m.goal=chance()-.5f;
        m.sway+=(m.goal-m.sway)*.0012f;
        const float pitch=std::clamp(m.revs*(1+.007f*m.sway),.12f,1.35f)*top;
        // The two recordings on either side of this pitch.
        size_t k=0;
        while(k+2<motor.size() && motor[k+1].base<pitch) k++;
        float f=std::clamp((std::log(pitch)-std::log(motor[k].base))/(std::log(motor[k+1].base)-std::log(motor[k].base)),0.f,1.f);
        f=f*f*(3-2*f);
        float sum=0;
        // The upper one also plays a little below its turn and the lower one above, so even at a constant pitch there are two.
        const float wa=std::pow(std::max(.12f,1-f),.7f),wb=std::pow(std::max(.12f,f),.7f);
        for(size_t q=0;q<motor.size();q++) if(q!=k && q!=k+1) m.strand[q].on=false;
        sum=wa*follow(m.strand[k],motor[k],pitch)+wb*follow(m.strand[k+1],motor[k+1],pitch);
        // Without load an engine is quieter and duller. Distance takes the high notes away as well.
        const float open=(4900+5700*m.load*(.45f+.55f*std::min(1.f,m.revs)))*(1-.86f*m.dull);
        m.cut+=(1-std::exp(-6.2831853f*open/rate)-m.cut)*.004f;
        m.low+=(sum-m.low)*m.cut; m.low2+=(m.low-m.low2)*std::min(1.f,m.cut*1.6f);
        return m.low2*(.75f+.25f*m.load)*(.78f+.22f*std::min(1.f,m.revs))*m.gain;
    }
    // A plain recording in many layers, each at its own pace and some with left and right exchanged. life is how many seconds one layer lasts.
    void lay(Bed &l,const Clip &c,float gain,double step,float cut,float life,float *out) {
        if(gain<.0005f) {l.on=false; return;}
        const double room=std::max(1.,c.frames-life*rate*step*1.08-4);
        auto start=[&](Layer &a) {a.at=1+chance()*room; a.pace=.94f+.12f*chance(); a.swap=chance()<.5f;};
        if(!l.on) {l.on=true; l.age=chance(); for(auto &a:l.layer) start(a);}
        const float before=l.age;
        l.age+=1/(life*rate);
        float sum[2]{};
        for(int k=0;k<deep;k++) {
            auto &a=l.layer[k];
            const float share=float(k)/deep;
            float u=l.age+share;
            if(int(u)!=int(before+share)) start(a);
            u-=std::floor(u);
            const float w=std::sin(3.14159265f*u);
            for(int s=0;s<2;s++) sum[s]+=sample(c,std::min(a.at,double(c.frames-2)),a.swap?1-s:s)*w;
            a.at+=step*a.pace;
        }
        if(l.age>=1) l.age-=1;
        const float even=std::sqrt(2.f/deep);
        for(int s=0;s<2;s++) {l.low[s]+=(sum[s]*even-l.low[s])*cut; out[s]+=l.low[s]*gain;}
    }
    void shoot(Shot &s,const Clip &c,std::atomic<float> &call,double step,float *out) {
        if(const float now=call.exchange(0);now>0) {s.at=0; s.gain=now; s.pace=.92f+.16f*chance();}
        if(s.at<0) return;
        for(int k=0;k<2;k++) out[k]+=sample(c,s.at,k)*s.gain;
        s.at+=step*s.pace;
        if(s.at>=c.frames-1) s.at=-1;
    }

    // Never the same bang twice in a row.
    void burst(float *out) {
        if(const float now=pop.exchange(0);now>0) {
            const int all=popClip->frames/bang;
            popLast=(popLast+1+int(chance()*(all-1)))%all;
            popShot[popNext]={double(popLast)*bang,now,.80f+.28f*chance()};
            popNext=(popNext+1)%3;
        }
        for(auto &s:popShot) {
            if(s.at<0) continue;
            for(int k=0;k<2;k++) out[k]+=sample(*popClip,s.at,k)*s.gain;
            const int before=int(s.at)/bang;
            s.at+=s.pace;
            if(int(s.at+2)/bang!=before) s.at=-1;
        }
    }

public:
    // Stereo frames, one after the other.
    void fill(float *out,int frames) {
        if(motor.empty()) {std::fill_n(out,frames*2,0.f); return;}
        for(int i=0;i<frames;i++) {
            float mix[2]{},dry[2]{};
            for(int v=0;v<voices;v++) {
                const float s=play(state[v],engine[v]),pan=std::clamp(state[v].pan,-1.f,1.f);
                dry[0]+=s*std::sqrt(.5f*(1-.8f*pan))*1.41421356f;
                dry[1]+=s*std::sqrt(.5f*(1+.8f*pan))*1.41421356f;
            }
            // Rails, walls and slopes throw a little of it back.
            const auto past=[&](int n) {return echo[size_t(turn-n)&8191];};
            const float back[2]={past(1630)*.6f+past(3917)*.4f,past(2213)*.6f+past(5209)*.4f};
            for(int s=0;s<2;s++) {echoLow[s]+=(back[s]-echoLow[s])*.24f; mix[s]=dry[s]+echoLow[s]*.30f;}
            echo[size_t(turn)&8191]=(dry[0]+dry[1])*.5f+(echoLow[0]-echoLow[1])*.22f;
            turn=(turn+1)&8191;

            airGain+=(wind-airGain)*.0004f; airSpeed+=(speed-airSpeed)*.0004f;
            tyreGain+=(tyre-tyreGain)*.0012f; dirtGain+=(dirt-dirtGain)*.0014f; crowdGain+=(crowd-crowdGain)*.0002f;
            lay(windBed,*windClip,airGain*airGain*.50f,.75+.5*airSpeed,.10f+.45f*airSpeed,5,mix);
            lay(tyreBed,*tyreClip,tyreGain*.75f,.70+.18*tyreGain+.10*airSpeed,.32f,2.4f,mix);
            lay(dirtBed,*dirtClip,dirtGain*.85f,.8+.6*airSpeed,.45f,3,mix);
            lay(crowdBed,*crowdClip,crowdGain,1,.35f,9,mix);
            shoot(cheerShot,*cheerClip,cheer,1,mix);
            shoot(crashShot,*crashClip,crash,1,mix);
            shoot(hitShot,*hitClip,hit,.8,mix);
            burst(mix);

            // The horn of the start lamps and the tick of a menu fade out by themselves.
            if(const float now=lamp.exchange(0);now>0) {lampAge=0; lampGain=now; }
            if(const float now=tick.exchange(0);now>0) {tickAge=0; tickGain=now;}
            float signal=0;
            if(lampAge<.5f) {
                lampPhase+=6.2831853f*(lampGain>1?988.f:659.f)/rate;
                if(lampPhase>6.2831853f) lampPhase-=6.2831853f;
                signal+=(std::sin(lampPhase)+.25f*std::sin(2*lampPhase))*.13f*std::min(1.f,lampAge*300)*std::exp(-lampAge*(lampGain>1?6.f:13.f));
                lampAge+=1.f/rate;
            }
            if(tickAge<.06f) {
                signal+=std::sin(6.2831853f*tickAge*(1500-9000*tickAge))*tickGain*.10f*std::exp(-tickAge*120);
                tickAge+=1.f/rate;
            }
            quiet+=((hush?0.f:1.f)-quiet)*.0012f; main+=(volume-main)*.0010f;
            for(int s=0;s<2;s++) out[2*i+s]=std::tanh((mix[s]*quiet+signal)*1.15f)*main;
        }
    }
};
}
