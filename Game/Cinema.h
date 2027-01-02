#pragma once
#include "Quality.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <codecapi.h>
#include <wrl/client.h>
#include <string>
#pragma comment(lib,"mfuuid.lib")

namespace alpine {
// Writes pictures and sound into an MP4 with the encoder that Windows brings along, on the graphics card where it can. Nothing has to be installed.
// It is loaded when the first video is made: a few editions of Windows come without it, and the game has to start there too.
struct Cinema {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    static constexpr int width=1920,height=1080,fps=60,rate=44100,bits=18000000,voice=24000;
    HMODULE plat=nullptr,rw=nullptr;
    decltype(&::MFStartup) startup=nullptr;
    decltype(&::MFCreateAttributes) attributes=nullptr;
    decltype(&::MFCreateMediaType) type=nullptr;
    decltype(&::MFCreateSample) sample=nullptr;
    decltype(&::MFCreateMemoryBuffer) memory=nullptr;
    decltype(&::MFCreateSinkWriterFromURL) writer_=nullptr;
    Ptr<IMFSinkWriter> writer;
    DWORD pictures=0,sounds=0;
    int64_t frames=0,samples=0;
    std::wstring file;
    // What went wrong first. Empty while all is well.
    std::string trouble;

    // Bytes of a video of this length.
    static double size(float seconds) {return seconds*(bits/8.+voice);}
    bool check(HRESULT r,const char *what) {
        if(SUCCEEDED(r)) return true;
        if(trouble.empty()) {char text[120]; snprintf(text,sizeof text,"%s (%08lX)",what,(unsigned long)r); trouble=text;}
        return false;
    }
    bool load() {
        if(writer_) return true;
        plat=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32); rw=LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!plat || !rw) {trouble="This Windows has no video encoder. Install the Media Feature Pack"; return false;}
        auto get=[](HMODULE m,const char *name,auto &to) {to=reinterpret_cast<std::remove_reference_t<decltype(to)>>(GetProcAddress(m,name)); return to!=nullptr;};
        const bool all=get(plat,"MFStartup",startup) && get(plat,"MFCreateAttributes",attributes) && get(plat,"MFCreateMediaType",type) && get(plat,"MFCreateSample",sample)
            && get(plat,"MFCreateMemoryBuffer",memory) && get(rw,"MFCreateSinkWriterFromURL",writer_);
        if(!all) {writer_=nullptr; trouble="The video encoder of Windows is incomplete"; return false;}
        CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(!check(startup(MF_VERSION,MFSTARTUP_LITE),"The video encoder does not start")) {writer_=nullptr; return false;}
        return true;
    }
    bool open(const std::wstring &path) {
        trouble.clear(); frames=samples=0; file=path;
        if(!load()) return false;
        // The encoder of the graphics card first, then that of the processor.
        for(const bool card:{true,false}) {
            trouble.clear();
            if(begin(path,card)) return true;
            writer.Reset();
        }
        return false;
    }
    bool begin(const std::wstring &path,bool card) {
        Ptr<IMFAttributes> how;
        Ptr<IMFMediaType> out,in;
        if(!check(attributes(&how,2),"No memory for the video")) return false;
        how->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,card);
        if(!check(writer_(path.c_str(),nullptr,how.Get(),&writer),"Cannot write the video file")) return false;
        auto shape=[](IMFMediaType *t) {
            MFSetAttributeSize(t,MF_MT_FRAME_SIZE,width,height);
            MFSetAttributeRatio(t,MF_MT_FRAME_RATE,fps,1);
            MFSetAttributeRatio(t,MF_MT_PIXEL_ASPECT_RATIO,1,1);
            t->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive);
            t->SetUINT32(MF_MT_VIDEO_PRIMARIES,MFVideoPrimaries_BT709); t->SetUINT32(MF_MT_TRANSFER_FUNCTION,MFVideoTransFunc_709);
            t->SetUINT32(MF_MT_YUV_MATRIX,MFVideoTransferMatrix_BT709); t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235);
        };
        if(!check(type(&out),"No memory for the video")) return false;
        out->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video); out->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_H264);
        out->SetUINT32(MF_MT_AVG_BITRATE,bits); out->SetUINT32(MF_MT_MPEG2_PROFILE,eAVEncH264VProfile_High);
        shape(out.Get());
        if(!check(writer->AddStream(out.Get(),&pictures),"The encoder refuses the picture")) return false;
        if(!check(type(&in),"No memory for the video")) return false;
        in->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video); in->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12);
        shape(in.Get());
        if(!check(writer->SetInputMediaType(pictures,in.Get(),nullptr),"The encoder refuses the picture")) return false;
        Ptr<IMFMediaType> heard,given;
        if(!check(type(&heard),"No memory for the sound") || !check(type(&given),"No memory for the sound")) return false;
        for(auto *t:{heard.Get(),given.Get()}) {
            t->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);
            t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,rate); t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16);
        }
        heard->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_AAC); heard->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,voice);
        given->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM); given->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4); given->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,rate*4);
        if(!check(writer->AddStream(heard.Get(),&sounds),"The encoder refuses the sound") || !check(writer->SetInputMediaType(sounds,given.Get(),nullptr),"The encoder refuses the sound")) return false;
        return check(writer->BeginWriting(),"The encoder does not begin");
    }
    bool put(DWORD stream,IMFMediaBuffer *data,int64_t from,int64_t until) {
        Ptr<IMFSample> s;
        if(!check(sample(&s),"No memory for the video")) return false;
        s->AddBuffer(data); s->SetSampleTime(from); s->SetSampleDuration(until-from);
        return check(writer->WriteSample(stream,s.Get()),"The video cannot be written. Is the disk full?");
    }
    // Brightness for every pixel and colour for every four, as BT.709 has it, with black at 16.
    static void convert(const uint8_t *from,uint32_t pitch,uint8_t *to) {
        constexpr int band=20;
        each(height/band,[&](size_t n) {
            for(int y=int(n)*band;y<int(n+1)*band;y++) {
                const uint8_t *p=from+size_t(y)*pitch;
                uint8_t *out=to+size_t(y)*width;
                for(int x=0;x<width;x++) out[x]=uint8_t((11966*p[4*x]+40254*p[4*x+1]+4064*p[4*x+2]+1081344)>>16);
                if(y&1) continue;
                const uint8_t *q=p+pitch;
                uint8_t *uv=to+size_t(width)*height+size_t(y/2)*width;
                for(int x=0;x<width;x+=2) {
                    const int a=4*x,r=p[a]+p[a+4]+q[a]+q[a+4],g=p[a+1]+p[a+5]+q[a+1]+q[a+5],b=p[a+2]+p[a+6]+q[a+2]+q[a+6];
                    uv[x]=uint8_t((-6596*r-22189*g+28784*b+33685504)>>18);
                    uv[x+1]=uint8_t((28784*r-26145*g-2639*b+33685504)>>18);
                }
            }
        });
    }
    void picture(const uint8_t *rgba,uint32_t pitch) {
        if(!trouble.empty() || !writer) return;
        constexpr DWORD bytes=width*height*3/2;
        Ptr<IMFMediaBuffer> b;
        BYTE *to=nullptr;
        if(!check(memory(bytes,&b),"No memory for the video") || !check(b->Lock(&to,nullptr,nullptr),"No memory for the video")) return;
        convert(rgba,pitch,to);
        b->Unlock(); b->SetCurrentLength(bytes);
        put(pictures,b.Get(),frames*10000000/fps,(frames+1)*10000000/fps);
        frames++;
    }
    // Left and right in turn, n of each.
    void sound(const int16_t *from,size_t n) {
        if(!trouble.empty() || !writer || !n) return;
        Ptr<IMFMediaBuffer> b;
        BYTE *to=nullptr;
        const DWORD bytes=DWORD(n*4);
        if(!check(memory(bytes,&b),"No memory for the sound") || !check(b->Lock(&to,nullptr,nullptr),"No memory for the sound")) return;
        std::memcpy(to,from,bytes);
        b->Unlock(); b->SetCurrentLength(bytes);
        put(sounds,b.Get(),samples*10000000/rate,(samples+int64_t(n))*10000000/rate);
        samples+=n;
    }
    // Ends the file. One that is not wanted or has failed is deleted.
    bool close(bool wanted) {
        if(!writer) return false;
        const bool good=wanted && trouble.empty() && check(writer->Finalize(),"The video cannot be finished");
        writer.Reset();
        if(!good) DeleteFileW(file.c_str());
        return good;
    }
};
}
