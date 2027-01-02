#pragma once
#include "Mixer.h"
#include <xaudio2.h>
#include <wrl/client.h>

namespace alpine {
// Hands what the mixer plays to the sound card.
struct Sound final : Mixer, IXAudio2VoiceCallback {
    static constexpr int block=735, blocks=4;
    Microsoft::WRL::ComPtr<IXAudio2> device;
    IXAudio2MasteringVoice *master=nullptr;
    IXAudio2SourceVoice *voice=nullptr;
    std::vector<float> data[blocks];
    int next=0;
    // For tests: everything is written to a file and the loudspeakers stay silent.
    std::vector<int16_t> tape;
    std::atomic<bool> taping=false;

    // False without a sound card. A missing recording is an error.
    bool start() {
        load("Serein/Sound.bin");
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
    void record() {
        if(!voice) return;
        voice->SetVolume(0);
        tape.reserve(size_t(rate)*2*240);
        taping=true;
    }
    // For a film the mixer runs in step with the pictures. The sound card gets nothing.
    void manual() {
        if(voice) voice->Stop();
        Sleep(80);
        tape.clear();
        taping=true;
    }
    void expose(int frames) {
        std::vector<float> out(size_t(frames)*2);
        fill(out.data(),frames);
        for(float s:out) tape.push_back(int16_t(std::clamp(s,-1.f,1.f)*32767));
    }
    // Back to the sound card after a film.
    void live() {
        taping=false;
        tape.clear();
        if(voice) voice->Start();
    }
    void save(const std::string &path) {
        if(!taping.exchange(false)) return;
        if(voice) voice->Stop();
        // The sound thread may still be writing its last block.
        Sleep(80);
        const uint32_t bytes=uint32_t(tape.size()*2),head[]={0x46464952,36+bytes,0x45564157,0x20746d66,16,0x00020001,rate,rate*4,0x00100004,0x61746164,bytes};
        std::ofstream out(path,std::ios::binary);
        out.write((const char*)head,sizeof head); out.write((const char*)tape.data(),bytes);
    }
    void submit() {
        auto &out=data[next];
        next=(next+1)%blocks;
        fill(out.data(),block);
        if(taping) for(float s:out) tape.push_back(int16_t(std::clamp(s,-1.f,1.f)*32767));
        XAUDIO2_BUFFER b{};
        b.AudioBytes=block*8;
        b.pAudioData=(const BYTE*)out.data();
        voice->SubmitSourceBuffer(&b);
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
