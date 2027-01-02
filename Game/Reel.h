#pragma once
#include <wiRenderPath3D.h>
#include <functional>
#include <stdexcept>

namespace alpine {
// The finished picture with everything that is written on it, copied to where the processor can read it two frames later. For Film.h and Cinema.h.
struct Reel {
    static constexpr int width=1920,height=1080,ring=3;
    wi::graphics::Texture target,copies[ring];
    int taken=0,given=0;
    // Gets every picture in order: its first byte, red green blue and one more, and the bytes from one row to the next.
    std::function<void(const uint8_t*,uint32_t)> take;
    void shoot(const std::function<void(wi::graphics::CommandList)> &compose) {
        using namespace wi::graphics;
        auto *gpu=GetDevice();
        if(!target.IsValid()) {
            TextureDesc d;
            d.width=width; d.height=height; d.format=Format::R8G8B8A8_UNORM;
            d.bind_flags=BindFlag::RENDER_TARGET|BindFlag::SHADER_RESOURCE; d.layout=ResourceState::COPY_SRC;
            gpu->CreateTexture(&d,nullptr,&target);
            d.bind_flags=BindFlag::NONE; d.usage=Usage::READBACK; d.layout=ResourceState::COPY_DST;
            for(auto &c:copies) gpu->CreateTexture(&d,nullptr,&c);
        }
        if(taken-given==ring) give();
        auto cmd=gpu->BeginCommandList();
        Viewport view;
        view.width=width; view.height=height;
        gpu->BindViewports(1,&view,cmd);
        const RenderPassImage pass[]={RenderPassImage::RenderTarget(&target,RenderPassImage::LoadOp::CLEAR,RenderPassImage::StoreOp::STORE,ResourceState::COPY_SRC,ResourceState::COPY_SRC)};
        gpu->RenderPassBegin(pass,1,cmd);
        compose(cmd);
        gpu->RenderPassEnd(cmd);
        gpu->CopyResource(&copies[taken%ring],&target,cmd);
        taken++;
    }
    void give() {
        const auto &c=copies[given%ring];
        if(!c.mapped_subresources) throw std::runtime_error("The film has no picture to read");
        take((const uint8_t*)c.mapped_subresources[0].data_ptr,c.mapped_subresources[0].row_pitch);
        given++;
    }
    // The pictures that are still on their way.
    void rest() {
        wi::graphics::GetDevice()->WaitForGPU();
        while(given<taken) give();
    }
    void start(std::function<void(const uint8_t*,uint32_t)> where) {taken=given=0; take=std::move(where);}
};
}
