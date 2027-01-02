#pragma once
#include "Quality.h"
#include <wiGraphicsDevice_DX12.h>

namespace alpine {
// The engine sends 6 to 8 MB of records, one for every object and every piece of a mesh, to the graphics card at the
// start of each picture, and nothing is drawn meanwhile. Here the same records travel on a copy queue of their own while the card
// still draws the picture before. Every one of the two pictures under way has its own set, so none is changed while it is read.
struct Porter {
    template<class T> using Com=Microsoft::WRL::ComPtr<T>;
    using Buffer=wi::graphics::GPUBuffer;
    using Scene=wi::scene::Scene;
    static constexpr uint32_t sets=wi::graphics::GraphicsDevice::GetBufferCount();
    struct Set {
        Buffer objects,pieces;
        Com<ID3D12CommandAllocator> memory;
    } set[sets];
    Com<ID3D12CommandQueue> queue;
    Com<ID3D12GraphicsCommandList> list;
    Com<ID3D12Fence> fence;
    UINT64 sent=0;
    bool failed=false;

    // The engine is built without type information, so the language of its shaders tells which device it is.
    static wi::graphics::GraphicsDevice_DX12 *device() {
        auto d=wi::graphics::GetDevice();
        return d->GetShaderFormat()==wi::graphics::ShaderFormat::HLSL6?static_cast<wi::graphics::GraphicsDevice_DX12*>(d):nullptr;
    }
    // The engine only hands out the resource behind a texture. Buffers keep theirs in the same place.
    static ID3D12Resource *inside(const Buffer &b) {
        wi::graphics::Texture t;
        t.internal_state=b.internal_state;
        return device()->GetTextureInternalResource(&t);
    }
    bool open(ID3D12Resource *any) {
        if(list) return true;
        if(failed) return false;
        failed=true;
        Com<ID3D12Device> d;
        if(FAILED(any->GetDevice(IID_PPV_ARGS(&d)))) return false;
        D3D12_COMMAND_QUEUE_DESC desc{};
        desc.Type=D3D12_COMMAND_LIST_TYPE_COPY;
        if(FAILED(d->CreateCommandQueue(&desc,IID_PPV_ARGS(&queue))) || FAILED(d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)))) return false;
        for(auto &s:set) if(FAILED(d->CreateCommandAllocator(desc.Type,IID_PPV_ARGS(&s.memory)))) return false;
        Com<ID3D12GraphicsCommandList> l;
        if(FAILED(d->CreateCommandList(0,desc.Type,set[0].memory.Get(),nullptr,IID_PPV_ARGS(&l))) || FAILED(l->Close())) return false;
        list=l;
        failed=false;
        return true;
    }
    // Before the engine records a picture. Without its two buffers it skips its own copies.
    bool send(Scene &s) {
        if(!s.instanceBuffer.IsValid() || !s.geometryBuffer.IsValid() || !device() || !open(inside(s.instanceBuffer))) return false;
        const uint32_t now=s.cpu_gpu_mapped_resource_index;
        auto &mine=set[now];
        // The card is done with this set: the engine has waited for the picture that used it last.
        if(FAILED(mine.memory->Reset()) || FAILED(list->Reset(mine.memory.Get(),nullptr))) return false;
        mine.objects=s.instanceBuffer; mine.pieces=s.geometryBuffer;
        list->CopyBufferRegion(inside(mine.objects),0,inside(s.instanceUploadBuffer[now]),0,s.instanceArraySize*sizeof(ShaderMeshInstance));
        list->CopyBufferRegion(inside(mine.pieces),0,inside(s.geometryUploadBuffer[now]),0,s.geometryArraySize*sizeof(ShaderGeometry));
        if(FAILED(list->Close())) return false;
        ID3D12CommandList *const lists[]{list.Get()};
        queue->ExecuteCommandLists(1,lists);
        queue->Signal(fence.Get(),++sent);
        device()->GetGraphicsCommandQueue()->Wait(fence.Get(),sent);
        s.instanceBuffer={}; s.geometryBuffer={};
        return true;
    }
    // After it: the next picture writes into the other set.
    void turn(Scene &s) {
        const uint32_t now=s.cpu_gpu_mapped_resource_index;
        auto &mine=set[now],&next=set[(now+1)%sets];
        const auto fit=[](Buffer &b,const Buffer &like,const char *name) {
            if(b.IsValid() && b.desc.size>=like.desc.size) return;
            auto d=wi::graphics::GetDevice();
            d->CreateBuffer(&like.desc,nullptr,&b);
            d->SetName(&b,name);
        };
        fit(next.objects,mine.objects,"Porter::objects");
        fit(next.pieces,mine.pieces,"Porter::pieces");
        s.instanceBuffer=next.objects; s.geometryBuffer=next.pieces;
    }
    void close() {
        if(!fence || fence->GetCompletedValue()>=sent) return;
        fence->SetEventOnCompletion(sent,nullptr);
    }
    ~Porter() {close();}
};
// The engine works out its tables of the air and a small picture of the sky again for every picture, though they only change with the weather.
// Here it does so for a few pictures after a change and then keeps what it has.
struct Lull {
    using Scene=wi::scene::Scene;
    struct Cause {
        AtmosphereParameters air;
        uint2 sun,colour;
        float turn[2],shine;
        int sky,small,clouds;
    } cause{};
    int left=0;
    wi::graphics::Texture small;
    // Before the engine records a picture, and after PreRender has told the shaders what kind of sky this is.
    bool begin(Scene &s) {
        const auto &w=s.shaderscene.weather;
        Cause now;
        memset(&now,0,sizeof now);
        now.air=w.atmosphere; now.sun=w.sun_direction; now.colour=w.sun_color;
        now.turn[0]=w.sky_rotation_sin; now.turn[1]=w.sky_rotation_cos; now.shine=w.sky_exposure;
        now.sky=s.shaderscene.globalenvmap; now.small=s.shaderscene.globalprobe; now.clouds=s.shaderscene.texture_cloudmap;
        if(memcmp(&now,&cause,sizeof now)) {cause=now; left=8;}
        // The sky must come from a photograph. One that the engine paints itself looks different from every place.
        if(left>0 || !s.weather.skyMap.IsValid() || !s.weather.IsRealisticSky() || s.weather.IsRealisticSkyAerialPerspective() || s.weather.IsVolumetricClouds() || s.probes.GetCount()) {left=std::max(0,left-1); return false;}
        s.weather.SetRealisticSky(false);
        small=s.global_dynamic_probe.texture;
        s.global_dynamic_probe.texture={};
        return true;
    }
    void end(Scene &s) {
        s.weather.SetRealisticSky(true);
        s.global_dynamic_probe.texture=small;
    }
};
}
