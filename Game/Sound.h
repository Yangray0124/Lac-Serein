#pragma once
#include <xaudio2.h>
#include <wrl/client.h>
#include <atomic>
#include <cmath>
#include <vector>

namespace alpine {
// Engine, tyre and wind noise made sample by sample. Values from the game are smoothed here, so nothing clicks.
struct Sound final : IXAudio2VoiceCallback {
    static constexpr int rate=44100, block=735, blocks=4;
    struct Tone { std::atomic<float> rpm=0,load=0,gain=0,pan=0; };
    // The player's car and the nearest two others.
    static constexpr int voices=3;
    Tone engine[voices];
    std::atomic<float> wind=0,tyre=0,gravel=0,knock=0,beep=0,beepPitch=880,volume=0;
    Microsoft::WRL::ComPtr<IXAudio2> device;
    IXAudio2MasteringVoice *master=nullptr;
    IXAudio2SourceVoice *voice=nullptr;
    std::vector<float> data[blocks];
    int next=0;

    struct Motor {
        double phase=0;
        float rpm=3000,load=0,gain=0,pan=0,low=0,mid=0,band=0,turbo=0,jitter=0;
        int beat=0;
    } motor[voices];
    float smoothWind=0,smoothTyre=0,smoothGravel=0,smoothKnock=0,smoothBeep=0,smoothVolume=0,hiss=0,rush=0,skid=0,skid2=0,stone=0,beepPhase=0;
    uint32_t seed=0x1234567;

    float noise() {seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; return float(int32_t(seed))/2147483648.f;}
    bool start() {
        if(FAILED(XAudio2Create(&device))) return false;
        if(FAILED(device->CreateMasteringVoice(&master))) return false;
        WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT,2,rate,rate*8,8,32,0};
        if(FAILED(device->CreateSourceVoice(&voice,&f,0,1.f,this))) {voice=nullptr; return false;}
        for(auto &d:data) d.assign(block*2,0.f);
        for(int i=0;i<blocks-1;i++) submit();
        voice->Start();
        return true;
    }
    ~Sound() {
        if(voice) voice->DestroyVoice();
        if(master) master->DestroyVoice();
    }
    void submit() {
        auto &out=data[next];
        next=(next+1)%blocks;
        fill(out.data());
        XAUDIO2_BUFFER b{};
        b.AudioBytes=block*8;
        b.pAudioData=(const BYTE*)out.data();
        voice->SubmitSourceBuffer(&b);
    }
    void fill(float *out) {
        for(int i=0;i<block;i++) {
            float left=0,right=0;
            for(int k=0;k<voices;k++) {
                auto &m=motor[k];
                m.rpm+=(engine[k].rpm-m.rpm)*.0016f;
                m.load+=(engine[k].load-m.load)*.0022f;
                m.gain+=(engine[k].gain-m.gain)*.0010f;
                m.pan+=(engine[k].pan-m.pan)*.0010f;
                if(m.gain<.0005f) continue;
                // A V6 fires three times a turn. Uneven banks give it the rough half orders.
                m.phase+=m.rpm/60.0*3/rate;
                if(m.phase>=1) {m.phase-=1; m.beat=(m.beat+1)%6; m.jitter=noise()*.10f;}
                static constexpr float bank[6]={1,.84f,.95f,.90f,.80f,.97f};
                const float t=float(m.phase),hard=.35f+.65f*m.load;
                const float pulse=(bank[m.beat]+m.jitter)*expf(-t*(3.2f+5.5f*hard))*sinf(6.2831853f*t*(1+1.4f*hard)+.4f);
                const float order=sinf(6.2831853f*(t+m.beat)/3)*.16f+sinf(6.2831853f*t*2)*.14f*hard+sinf(6.2831853f*t*3)*.07f*hard;
                float raw=pulse*1.5f+order+noise()*.05f*hard*(1-t);
                raw=tanhf(raw*(1.1f+1.5f*hard));
                // The exhaust opens up under load.
                const float open=.055f+.30f*hard*std::min(1.f,m.rpm/9000);
                m.low+=(raw-m.low)*open;
                m.mid+=(m.low-m.mid)*open;
                m.band+=(m.mid-m.band)*.0045f;
                m.turbo+=6.2831853f*(m.rpm*.092f)*9/60/rate*10;
                if(m.turbo>6.2831853f) m.turbo-=6.2831853f;
                const float sum=(m.mid-m.band)*(.55f+.75f*hard)+sinf(m.turbo)*.012f*m.load;
                left+=sum*m.gain*(1-std::max(0.f,m.pan)*.75f);
                right+=sum*m.gain*(1+std::min(0.f,m.pan)*.75f);
            }
            smoothWind+=(wind-smoothWind)*.0005f; smoothTyre+=(tyre-smoothTyre)*.0015f;
            smoothGravel+=(gravel-smoothGravel)*.0012f; smoothVolume+=(volume-smoothVolume)*.0008f;
            const float n=noise(),n2=noise();
            rush+=(n-rush)*(.02f+.10f*smoothWind); hiss+=(rush-hiss)*.004f;
            const float air=(rush-hiss)*smoothWind*smoothWind*.9f;
            // Two resonances make the squeal of rubber.
            skid+=.135f*skid2; skid2+=-.135f*skid-.045f*skid2+n2*.05f;
            const float squeal=skid*smoothTyre*.35f;
            stone+=(n2*(n>.55f?1.f:.25f)-stone)*.12f;
            const float rumble=stone*smoothGravel*.8f;
            const float hit=knock.load();
            if(hit>smoothKnock) {smoothKnock=hit; knock=0;}
            smoothKnock*=.9994f;
            const float thud=(rush*2.2f+hiss*6)*smoothKnock;
            smoothBeep+=(beep-smoothBeep)*.01f;
            beepPhase+=6.2831853f*beepPitch/rate;
            if(beepPhase>6.2831853f) beepPhase-=6.2831853f;
            const float tone=(sinf(beepPhase)+.2f*sinf(beepPhase*2))*smoothBeep*.22f;
            const float all=air+squeal+rumble+thud+tone;
            out[2*i]=tanhf((left+all)*.8f)*smoothVolume;
            out[2*i+1]=tanhf((right+all)*.8f)*smoothVolume;
        }
    }
    void __stdcall OnBufferEnd(void*) noexcept override {submit();}
    void __stdcall OnVoiceProcessingPassStart(UINT32) noexcept override {}
    void __stdcall OnVoiceProcessingPassEnd() noexcept override {}
    void __stdcall OnStreamEnd() noexcept override {}
    void __stdcall OnBufferStart(void*) noexcept override {}
    void __stdcall OnLoopEnd(void*) noexcept override {}
    void __stdcall OnVoiceError(void*,HRESULT) noexcept override {}
};
}
