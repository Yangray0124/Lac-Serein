#pragma once
#include "WickedEngine.h"
#include "Map.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace alpine {
// Where the mouse is, and everything drawn in the last picture that reacts to it. Units are those of the Brush.
struct Pointer {
    struct Hit { float x,y,w,h; int id,value; };
    float x=-1,y=-1;
    bool moved=false,click=false,down=false;
    mutable std::vector<Hit> hits;
    // The last one drawn lies on top.
    const Hit *under() const {
        for(auto h=hits.rbegin();h!=hits.rend();++h) if(x>=h->x && x<h->x+h->w && y>=h->y && y<h->y+h->h) return &*h;
        return nullptr;
    }
};
// Pictures of Tools/hud.py, drawn in units of a screen 1080 lines high.
struct Canvas {
    using Color=DirectX::XMFLOAT4;
    struct Cell { int sheet; float x,y,w,h; };
    static constexpr float scale=2,edge=12,face=98;
    static constexpr Color white{.976f,.988f,.988f,1},mint{.60f,1,.88f,1},amber{1,.81f,.36f,1},red{1,.33f,.25f,1},ink{.03f,.09f,.12f,1},shade{.012f,.035f,.050f,1};
    std::map<std::string,Cell> cells;
    wi::Resource sheets[3],map,posters[Map::Places];
    // The typeface of Tools/typeface.py, upright and leaning.
    int upright=0,leaning=0;
    void fonts() {
        for(auto [file,style]:{std::pair{"Serein/Serein.ttf",&upright},std::pair{"Serein/SereinSlant.ttf",&leaning}}) {
            if(!std::ifstream(file)) throw std::runtime_error(std::string("Missing ")+file);
            *style=wi::font::AddFontStyle(file);
        }
    }
    void load() {
        const std::string names[]={"hud","keyboard","gamepad"},files[]={"Hud.png","Keyboard.png","Gamepad.png"};
        for(int k=0;k<3;k++) {
            sheets[k]=wi::resourcemanager::Load("Serein/"+files[k]);
            if(!sheets[k].IsValid()) throw std::runtime_error("Missing Serein/"+files[k]);
        }
        for(int k=0;k<Map::Places;k++) if(const auto file=std::string(Map::at(k).folder)+"/Poster.jpg";std::filesystem::exists(file)) posters[k]=wi::resourcemanager::Load(file);
        map=wi::resourcemanager::Load(Map::own("Minimap.png"));
        if(!map.IsValid()) throw std::runtime_error("Missing "+Map::own("Minimap.png"));
        std::ifstream in("Serein/Hud.txt");
        std::string name,sheet;
        for(Cell c;in>>name>>sheet>>c.x>>c.y>>c.w>>c.h;) {
            c.sheet=int(std::find(names,names+3,sheet)-names);
            if(c.sheet>2) throw std::runtime_error("Unknown sheet in Hud.txt: "+sheet);
            cells[name]=c;
        }
        if(!cells.count("keyboard") || !cells.count("haze")) throw std::runtime_error("Hud.txt is incomplete");
    }
    const Cell &at(const std::string &name) const {
        const auto it=cells.find(name);
        if(it==cells.end()) throw std::runtime_error("No picture named "+name);
        return it->second;
    }
};
// Draws one frame. Nothing here has a hard edge unless it is meant to.
struct Brush {
    using Color=Canvas::Color;
    enum Align { Left, Middle, Right };
    const Canvas &art;
    wi::graphics::CommandList cmd;
    const Pointer &pointer;
    // Pixels per unit, width of the picture in units and the opacity of everything.
    float u,W,alpha=1;
    static constexpr float H=1080;
    Brush(const Canvas &art,wi::graphics::CommandList cmd,float width,float height,const Pointer &pointer):art(art),cmd(cmd),pointer(pointer),u(height/H),W(width/height*H) {}

    static Color faded(Color c,float a) {return {c.x,c.y,c.z,c.w*a};}
    static Color mix(Color a,Color b,float t) {return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t};}
    void touch(float x,float y,float w,float h,int id,int value=0) const {pointer.hits.push_back({x,y,w,h,id,value});}

    wi::font::Params type(float size,float bold,float gap) const {
        wi::font::Params p;
        p.size=std::max(8,int(size*u+.5f));
        // Large figures and titles lean forward. The strokes are heavy already, bold only adds a trace.
        p.style=size>=44?art.leaning:art.upright;
        p.bolden=bold*.12f; p.softness=.05f; p.spacingX=gap*u;
        return p;
    }
    float width(const std::string &t,float size,float bold=0,float gap=0) const {return wi::font::TextWidth(t,type(size,bold,gap))/u;}
    // Returns the width. The soft shadow keeps light text readable on snow and sky.
    float text(float x,float y,float size,const std::string &t,Color c,Align align=Left,float bold=0,float gap=0,float shadow=.75f,float grow=1) const {
        const float a=c.w*alpha;
        if(a<=.004f || t.empty()) return 0;
        auto p=type(size,bold,gap);
        // The engine draws every letter anew for every size, which takes 20 ms for large ones. Text that changes its size is stretched.
        p.scaling=grow;
        const float wide=wi::font::TextWidth(t,p)*grow/u;
        if(align==Middle) x-=wide/2; else if(align==Right) x-=wide;
        p.posX=x*u; p.posY=y*u;
        p.color=wi::Color::fromFloat4({c.x,c.y,c.z,std::min(1.f,a)});
        if(shadow>0) {
            p.shadowColor=wi::Color::fromFloat4({0,.045f,.075f,std::min(1.f,a*shadow)});
            p.shadow_softness=.9f; p.shadow_bolden=.32f; p.shadow_offset_y=1.2f*u;
        }
        wi::font::Draw(t,p,cmd);
        return wide;
    }
    // A plain rectangle on whole pixels, for thin rules only.
    void rule(float x,float y,float w,float h,Color c) const {
        const float px=roundf(x*u),py=roundf(y*u);
        wi::image::Params p(px,py,std::max(1.f,roundf(w*u)),std::max(1.f,roundf(h*u)),faded(c,alpha));
        p.blendFlag=wi::enums::BLENDMODE_ALPHA;
        wi::image::Draw(nullptr,p,cmd);
    }
    void part(const Canvas::Cell &c,float x,float y,float w,float h,Color tone,float turn=0,bool mirror=false) const {
        if(tone.w*alpha<=.003f) return;
        wi::image::Params p(x*u,y*u,w*u,h*u,faded(tone,alpha));
        p.blendFlag=wi::enums::BLENDMODE_ALPHA;
        p.sampleFlag=wi::image::SAMPLEMODE_CLAMP;
        p.enableDrawRect({c.x,c.y,c.w,c.h});
        if(mirror) {p.corners[0]={1,0}; p.corners[1]={0,0}; p.corners[2]={1,1}; p.corners[3]={0,1};}
        if(turn!=0) {p.pivot={.5f,.5f}; p.pos.x+=w*u/2; p.pos.y+=h*u/2; p.rotation=turn;}
        wi::image::Draw(&art.sheets[c.sheet].GetTexture(),p,cmd);
    }
    void picture(const std::string &name,float x,float y,float w,float h,Color tone,float turn=0,bool mirror=false) const {part(art.at(name),x,y,w,h,tone,turn,mirror);}
    void icon(const std::string &name,float x,float y,float size,Color tone) const {picture("icon."+name,x,y,size,size,tone);}
    // Rounded shape of any size: the four corners keep theirs.
    void round(const std::string &name,float x,float y,float w,float h,Color tone,float corner=12) const {
        const auto &c=art.at(name);
        const float cut=24,k=std::min({corner,w/2,h/2});
        const float sx[]={0,cut,c.w-cut,c.w},sy[]={0,cut,c.h-cut,c.h},dx[]={0,k,w-k,w},dy[]={0,k,h-k,h};
        for(int j=0;j<3;j++) for(int i=0;i<3;i++) if(dx[i+1]>dx[i] && dy[j+1]>dy[j])
            part({c.sheet,c.x+sx[i],c.y+sy[j],sx[i+1]-sx[i],sy[j+1]-sy[j]},x+dx[i],y+dy[j],dx[i+1]-dx[i],dy[j+1]-dy[j],tone);
    }
    // Blurs and darkens the scene. The mask is a picture without borders, or none for the whole screen.
    void veil(const char *mask,float x,float y,float w,float h,float dark,float strength) const {
        strength=std::clamp(strength*alpha,0.f,1.f);
        if(strength<=.004f) return;
        wi::image::Params p(x*u,y*u,w*u,h*u,faded(Canvas::shade,dark));
        p.blendFlag=wi::enums::BLENDMODE_ALPHA;
        p.sampleFlag=wi::image::SAMPLEMODE_CLAMP;
        p.enableBackground();
        // The shader passes the opacity through a smooth step from 0 to this end.
        float low=1e-3f,high=1;
        for(int k=0;k<14;k++) {const float t=(low+high)/2; (t*t*(3-2*t)<strength?low:high)=t;}
        p.mask_alpha_range_end=1/high;
        if(mask) {
            const auto &c=art.at(mask);
            p.setMaskMap(&art.sheets[c.sheet].GetTexture());
            const auto &size=art.sheets[c.sheet].GetTexture().GetDesc();
            p.texMulAdd2={c.w/size.width,c.h/size.height,c.x/size.width,c.y/size.height};
        }
        wi::image::Draw(nullptr,p,cmd);
    }
    // A key cap whose face is high units tall. Returns its width.
    float key(const std::string &name,float x,float y,float high,Color tone=Canvas::white) const {
        const bool cap=name.rfind("button.",0)!=0;
        // Small keys have a larger label than those on the picture of the keyboard.
        const auto &c=art.at(cap?"mini."+name:name);
        const float k=high/(cap?Canvas::face:72),rim=Canvas::edge*k;
        part(c,x-rim,y-rim,c.w*k,c.h*k,tone);
        return (c.w-2*Canvas::edge)*k;
    }
    // Keys followed by what they do. Returns where the next one may start.
    float hint(float x,float y,std::initializer_list<const char*> keys,const std::string &what,Color tone=Canvas::white,float high=26) const {
        for(auto *k:keys) x+=key(k,x,y,high,tone)+4;
        x+=5;
        x+=text(x,y+high*.5f-9,17,what,faded(Canvas::white,.85f));
        return x+28;
    }
    // Words side by side with one of them chosen. Each reacts to the mouse.
    void choice(float x,float y,float size,const std::vector<std::string> &list,int chosen,bool active,int id) const {
        for(size_t k=0;k<list.size();k++) {
            const bool on=int(k)==chosen;
            const float w=width(list[k],size,.10f);
            text(x,y,size,list[k],on?(active?Canvas::mint:Canvas::white):faded(Canvas::white,active?.74f:.60f),Left,on?.22f:.02f);
            if(on) rule(x,y+size*1.32f,w,2.4f,active?Canvas::mint:faded(Canvas::white,.7f));
            touch(x-10,y-12,w+20,size+26,id,int(k));
            x+=w+30;
        }
    }
};
}
