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
    // Every recording plays on for seconds. Now and then, never at the same time, it moves to another place six or a
    // multiple of six beats away, where the engine is at the same point of its cycle, and one runs into the other.
    struct Strand { double at=0,old=0; float fade=1,wait=0; bool on=false; };
    static constexpr float melt=.16f,wash=.5f;
    struct Motor {
        Strand strand[most];
        float revs=.27f,load=0,gain=0,pan=0,dull=0,sway=0,goal=0,low=0,low2=0,cut=0;
    } state[voices];
    struct Loop { double at=0,old=0; float fade=1,wait=0,gain=0,low[2]{}; bool on=false; };
    struct Shot { double at=-1; float gain=0,pace=1; };
    Loop windLoop,tyreLoop,dirtLoop,crowdLoop;
    Shot cheerShot,crashShot,hitShot,popShot[3];
    int popNext=0,popLast=0;
    float airGain=0,airSpeed=0,tyreGain=0,dirtGain=0,crowdGain=0,main=0,quiet=1;
    float lampAge=1,lampGain=0,lampPhase=0,tickAge=1,tickGain=0;
    std::vector<float> echo=std::vector<float>(8192,0.f);
    int turn=0;
    float echoLow[2]{};

    // The next beat to read. at and old count beats of the recording.
    float follow(Strand &g,const Clip &c,float pitch) {
        const double step=pitch/rate,last=c.cycles-2-pitch*melt*1.2;
        if(!g.on || g.wait<=0 || g.at>last) {
            const double phase=g.on?std::fmod(g.at,6.):6*chance();
            // Room for at least half of the recording after the jump.
            const int places=std::max(1,int((c.cycles*.5-8)/6));
            double to=phase+6*int(chance()*places);
            if(g.on && std::abs(to-g.at)<c.cycles*.12) to=phase+6*(int(to/6+places/2)%places);
            if(g.on) {g.old=g.at; g.fade=0;}
            g.at=to; g.on=true;
            g.wait=float((c.cycles*(.55+.45*chance())-to)/pitch);
        }
        const float w=g.fade;
        float out=sample(c,g.at*rate/c.base,0);
        if(w<1) {
            const float u=w*w*(3-2*w);
            out=out*std::pow(u,.8f)+sample(c,std::min(g.old,double(c.cycles-1))*rate/c.base,0)*std::pow(1-u,.8f);
            g.old+=step; g.fade=std::min(1.f,w+1/(melt*rate));
        }
        g.at+=step; g.wait-=1.f/rate;
        return out;
    }
    float play(Motor &m,const Tone &t) {
        m.revs+=(t.revs-m.revs)*.0028f;
        m.load+=(t.load-m.load)*.0030f;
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
        const float open=(1700+8900*m.load*(.45f+.55f*std::min(1.f,m.revs)))*(1-.86f*m.dull);
        m.cut+=(1-std::exp(-6.2831853f*open/rate)-m.cut)*.004f;
        m.low+=(sum-m.low)*m.cut; m.low2+=(m.low-m.low2)*std::min(1.f,m.cut*1.6f);
        return m.low2*(.50f+.50f*m.load)*(.62f+.38f*std::min(1.f,m.revs))*m.gain;
    }
    // A plain recording. It never comes to its end: every few seconds it goes on from another place.
    void round(Loop &l,const Clip &c,float gain,double step,float cut,float *out) {
        if(gain<.0005f) {l.on=false; return;}
        const double tail=wash*rate*step*1.1+4;
        if(!l.on || l.wait<=0 || l.at>c.frames-tail) {
            double to=chance()*(c.frames*.72);
            if(l.on && std::abs(to-l.at)<c.frames*.15) to=std::fmod(to+c.frames*.36,c.frames*.72);
            if(l.on) {l.old=l.at; l.fade=0;}
            l.at=to; l.on=true;
            l.wait=2.f+6.f*chance();
        }
        const float in=std::sin(1.5707963f*l.fade),off=std::cos(1.5707963f*l.fade);
        for(int s=0;s<2;s++) {
            float v=sample(c,l.at,s);
            if(l.fade<1) v=v*in+sample(c,std::min(l.old,double(c.frames-2)),s)*off;
            l.low[s]+=(v-l.low[s])*cut; out[s]+=l.low[s]*gain;
        }
        if(l.fade<1) {l.old+=step; l.fade=std::min(1.f,l.fade+1/(wash*rate));}
        l.at+=step; l.wait-=1.f/rate;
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
            round(windLoop,*windClip,airGain*airGain*.50f,.75+.5*airSpeed,.10f+.45f*airSpeed,mix);
            round(tyreLoop,*tyreClip,tyreGain*.75f,.70+.18*tyreGain+.10*airSpeed,.32f,mix);
            round(dirtLoop,*dirtClip,dirtGain*.85f,.8+.6*airSpeed,.45f,mix);
            round(crowdLoop,*crowdClip,crowdGain,1,.35f,mix);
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
