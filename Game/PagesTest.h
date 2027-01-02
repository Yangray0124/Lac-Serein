#pragma once
#include "Pages.h"
#include <chrono>
#include <functional>

namespace alpine {
// Works through the display with made-up keys and clicks and photographs it: pages. It ends by leaving through QUIT GAME.
struct PagesTest {
    struct Step { std::function<void()> go; const char *name; };
    bool on=false;
    std::vector<Step> steps;
    unsigned frame=0;
    size_t next=0;
    // Every step lasts this many pictures and seconds. The circuit's picture stands for a time, however fast the computer is.
    static constexpr unsigned gap=34;
    static constexpr float least=.56f;
    std::chrono::steady_clock::time_point since;

    void create(HWND h,Pages &p,Race &r,runtime::Input &input,std::ostream &log,wi::RenderPath3D &path) {
        r.records="records-test.bin";
        r.muted=false;
        r.sound.record();
        auto tap=[&input](int key) {return [&input,key] {input.taps[key]=true;};};
        // Through the window like a real key: without the hook the engine would end the program here.
        auto esc=[h] {PostMessageW(h,WM_KEYDOWN,VK_ESCAPE,1); PostMessageW(h,WM_KEYUP,VK_ESCAPE,LPARAM(0xC0000001));};
        auto check=[&log](const char *what,bool good) {log<<"pages: "<<what<<(good?" ok":" FAILED")<<std::endl;};
        // Clicks the middle of the last picture's area with this number.
        auto click=[h,&p,check](int id,int value,float across=.5f) {return [h,&p,check,id,value,across] {
            RECT size{};
            GetClientRect(h,&size);
            const float k=std::max<LONG>(1,size.bottom)/1080.f;
            for(auto &a:p.pointer.hits) if(a.id==id && a.value==value) {
                const LPARAM at=MAKELPARAM(int((a.x+a.w*across)*k),int((a.y+a.h/2)*k));
                PostMessageW(h,WM_MOUSEMOVE,0,at); PostMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,at);
                return;
            }
            check("place to click",false);
        };};
        steps={
            {[]{},"page-tour-text"},
            {esc,"page-tour"},
            {[&] {input.keys['W']=input.keys[VK_SHIFT]=true;},"page-tour-held"},
            {[&,tap] {input.keys['W']=input.keys[VK_SHIFT]=false; tap(VK_RIGHT)();},"page-gamepad"},
            {click(Pages::touchItem+3,0),nullptr},
            {[&p,&input] {p.pointer.down=false; input.taps[VK_DOWN]=true;},"page-settings"},
            {[&,check] {check("camera row",p.inside && p.row==1); input.taps[VK_UP]=true;},nullptr},
            {[&,check] {check("racing line row",p.inside && p.row==0); input.taps[VK_RIGHT]=true;},nullptr},
            {[&,check] {check("racing line off",!r.guide); input.taps[VK_LEFT]=true;},nullptr},
            {click(Pages::touchRow+2,-2,.52f),nullptr},
            {[&,check] {p.pointer.down=false; check("sound at half",r.loud==5 && !r.muted); r.loud=8;},nullptr},
            {click(Pages::touchRow+5,1),nullptr},
            {[&,check] {p.pointer.down=false; check("headlights on",r.beams==1 && r.lit()); r.beams=0;},nullptr},
            {click(Pages::touchRow+7,1),"page-low"},
            {[&,check] {p.pointer.down=false; check("low quality",path.GetInternalResolution().x==1280 && Quality::level==Quality::Low);},nullptr},
            {click(Pages::touchRow+7,2),"page-medium"},
            {[&,check] {p.pointer.down=false; check("medium quality",path.GetInternalResolution().x==1280 && Quality::level==Quality::Medium);},nullptr},
            {click(Pages::touchRow+7,3),"page-high"},
            {[&,check,esc] {p.pointer.down=false; check("high quality",path.GetInternalResolution().x==1920 && Quality::level==Quality::High); esc();},nullptr},
            {esc,"page-closed"},
            {[&,check] {check("page closed",!p.open); input.taps[VK_RETURN]=true;},"page-menu"},
            {[&,check] {check("race menu",r.phase==Race::Menu);},nullptr},
            {click(Race::touchRow+Race::Paint,1),"page-menu-red"},
            {[&,check] {p.pointer.down=false; check("red car",r.team==1);},nullptr},
            {click(Race::touchRow+Race::Start,0),nullptr},
            // The picture of the circuit stands between the garage and the grid.
            {[&] {p.pointer.down=false;},"page-card"},{[]{},nullptr},{[]{},nullptr},
            {[&,check] {p.pointer.down=false; check("race begun",r.phase==Race::Grid);},"page-grid"},
            {[]{},nullptr},{[]{},nullptr},{[]{},"page-lights"},
            {esc,nullptr},
            {[&,check] {check("race paused",r.paused); input.keys['W']=input.keys['A']=true;},"page-race"},
            {[&,esc] {input.keys['W']=input.keys['A']=false; esc();},nullptr},
            {[&,check] {check("race goes on",!r.paused && !p.open);},nullptr},
            {esc,nullptr},
            {tap(VK_UP),nullptr},
            {tap(VK_RETURN),"page-quit"},
            {[&,check] {check("asks before leaving",p.sure && !p.quitting); input.taps[VK_RIGHT]=true;},nullptr},
            {tap(VK_RETURN),nullptr},
            {[&,check] {check("stays",!p.sure && p.open && !p.quitting); input.taps[VK_RETURN]=true;},nullptr},
            {[&,check] {log<<"pages: leaving through the button"<<std::endl; input.taps[VK_RETURN]=true;},nullptr},
            {[check] {check("still running after leaving",false);},nullptr}};
        on=true;
    }
    void step(HWND h) {
        const auto now=std::chrono::steady_clock::now();
        if(frame++==0) {
            if(next>=steps.size()) {on=false; PostMessage(h,WM_CLOSE,0,0); return;}
            since=now;
            steps[next].go();
        }
        if(frame>=gap && std::chrono::duration<float>(now-since).count()>=least) {
            frame=0;
            if(steps[next].name) runtime::capture((std::string(steps[next].name)+".jpg").c_str());
            next++;
        }
    }
};
}
