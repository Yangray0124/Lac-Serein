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
    // Pitch of the engine recordings at the rev limit: two beats a turn of a V8 at 16,800 a minute.
    static constexpr float top=560;
    struct Clip { std::vector<float> data; float base=0; int cycles=0,channels=1,frames=0; };
    // revs 0-1 of the limit, load 0-1, side -1 left to 1 right, dull 0 near to 1 far away or behind something.
    struct Tone { std::atomic<float> revs=0,load=0,gain=0,pan=0,dull=0; };
    static constexpr int voices=4,most=16;
    Tone engine[voices];
    std::atomic<float> wind=0,speed=0,tyre=0,dirt=0,crowd=0,volume=0;
    // One-shots: the game writes a strength, the mixer takes it.
    std::atomic<float> crash=0,hit=0,cheer=0,lamp=0,tick=0;
    std::atomic<bool> hush=false;

    std::vector<Clip> motor;
    std::map<std::string,Clip> clips;
    const Clip *windClip=nullptr,*tyreClip=nullptr,*dirtClip=nullptr,*crowdClip=nullptr,*cheerClip=nullptr,*crashClip=nullptr,*hitClip=nullptr;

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
        cheerClip=&clips.at("cheer"); crashClip=&clips.at("crash"); hitClip=&clips.at("hit");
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
    // A piece of each recording, a few beats long. Two overlap; a new one starts at another beat, so nothing repeats.
    struct Grain { int start[most]{}; double run=0; float age=0,life=1; };
    struct Motor {
        Grain grain[2];
        int lead=0;
        float revs=.27f,load=0,gain=0,pan=0,dull=0,sway=0,goal=0,low=0,low2=0,cut=0;
        bool awake=false;
    } state[voices];
    struct Loop { double at=0; float gain=0,low[2]{}; };
    struct Shot { double at=-1; float gain=0; };
    Loop windLoop,tyreLoop,dirtLoop,crowdLoop;
    Shot cheerShot,crashShot,hitShot;
    float airGain=0,airSpeed=0,tyreGain=0,dirtGain=0,crowdGain=0,main=0,quiet=1;
    float lampAge=1,lampGain=0,lampPhase=0,tickAge=1,tickGain=0;
    std::vector<float> echo=std::vector<float>(8192,0.f);
    int turn=0;
    float echoLow[2]{};

    void begin(Grain &g,float pitch) {
        g.run=0; g.age=0; g.life=.10f+.08f*chance();
        const double need=pitch*(g.life+.05)*1.2+3;
        for(size_t k=0;k<motor.size();k++) {
            const int room=std::max(0,int(motor[k].cycles-need));
            int s=int(chance()*(room+1));
            // Not the same beats again.
            if(room>16 && std::abs(s-g.start[k])<8) s=(s+room/2)%(room+1);
            g.start[k]=s;
        }
    }
    float play(Motor &m,const Tone &t) {
        m.revs+=(t.revs-m.revs)*.0028f;
        m.load+=(t.load-m.load)*.0030f;
        m.gain+=(t.gain-m.gain)*.0012f;
        m.pan+=(t.pan-m.pan)*.0012f;
        m.dull+=(t.dull-m.dull)*.0008f;
        if(m.gain<.0004f) {m.awake=false; return 0;}
        // No engine turns perfectly evenly.
        if(chance()<.0006f) m.goal=chance()-.5f;
        m.sway+=(m.goal-m.sway)*.0012f;
        const float pitch=std::clamp(m.revs*(1+.007f*m.sway),.12f,1.35f)*top;
        if(!m.awake) {begin(m.grain[0],pitch); begin(m.grain[1],pitch); m.lead=0; m.grain[1].age=9; m.awake=true;}
        // The two recordings on either side of this pitch.
        size_t k=0;
        while(k+2<motor.size() && motor[k+1].base<pitch) k++;
        float f=std::clamp((std::log(pitch)-std::log(motor[k].base))/(std::log(motor[k+1].base)-std::log(motor[k].base)),0.f,1.f);
        f=f*f*(3-2*f);
        const float wa=std::pow(1-f,.7f),wb=std::pow(f,.7f);
        constexpr float blend=.035f;
        if(m.grain[m.lead].age>m.grain[m.lead].life) {m.lead^=1; begin(m.grain[m.lead],pitch);}
        float sum=0;
        for(int h=0;h<2;h++) {
            auto &g=m.grain[h];
            float w;
            if(h==m.lead) w=std::min(1.f,g.age/blend);
            else w=1-std::min(1.f,m.grain[m.lead].age/blend);
            if(w>0) {
                w=std::pow(w,.75f);
                for(int side=0;side<2;side++) {
                    const float share=side?wb:wa;
                    if(share<.001f) continue;
                    const auto &c=motor[k+side];
                    double beat=g.start[k+side]+g.run;
                    if(beat>=c.cycles-1) beat=std::fmod(beat,double(c.cycles-1));
                    sum+=w*share*sample(c,beat*rate/c.base,0);
                }
            }
            g.run+=pitch/rate; g.age+=1.f/rate;
        }
        // Without load an engine is quieter and duller. Distance takes the high notes away as well.
        const float open=(1700+8900*m.load*(.45f+.55f*std::min(1.f,m.revs)))*(1-.86f*m.dull);
        m.cut+=(1-std::exp(-6.2831853f*open/rate)-m.cut)*.004f;
        m.low+=(sum-m.low)*m.cut; m.low2+=(m.low-m.low2)*std::min(1.f,m.cut*1.6f);
        return m.low2*(.50f+.50f*m.load)*(.62f+.38f*std::min(1.f,m.revs))*m.gain;
    }
    // A plain recording that runs round and round.
    void round(Loop &l,const Clip &c,float gain,double step,float cut,float *out) {
        if(gain<.0005f) return;
        for(int s=0;s<2;s++) {l.low[s]+=(sample(c,l.at,s)-l.low[s])*cut; out[s]+=l.low[s]*gain;}
        l.at+=step;
        if(l.at>=c.frames-1) l.at-=c.frames-1;
    }
    void shoot(Shot &s,const Clip &c,std::atomic<float> &call,double step,float *out) {
        if(const float now=call.exchange(0);now>0) {s.at=0; s.gain=now;}
        if(s.at<0) return;
        for(int k=0;k<2;k++) out[k]+=sample(c,s.at,k)*s.gain;
        s.at+=step;
        if(s.at>=c.frames-1) s.at=-1;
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
            round(windLoop,*windClip,airGain*airGain*.50f,.75+.5*airSpeed,.10f+.45f*airSpeed,mix);
            round(tyreLoop,*tyreClip,tyreGain*.75f,.70+.18*tyreGain+.10*airSpeed,.32f,mix);
            round(dirtLoop,*dirtClip,dirtGain*.85f,.8+.6*airSpeed,.45f,mix);
            round(crowdLoop,*crowdClip,crowdGain,1,.35f,mix);
            shoot(cheerShot,*cheerClip,cheer,1,mix);
            shoot(crashShot,*crashClip,crash,1,mix);
            shoot(hitShot,*hitClip,hit,.8,mix);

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
