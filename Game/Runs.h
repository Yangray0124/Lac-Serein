#pragma once
#include "Watch.h"

namespace alpine {
// The list of recent runs, over the garage. Each was written by itself when it was driven, see Race::conclude().
struct Runs {
    using Color=Canvas::Color;
    static constexpr Color white=Canvas::white,mint=Canvas::mint,amber=Canvas::amber,red=Canvas::red,dim{.84f,.91f,.93f,.80f};
    static constexpr int touchRow=600,touchKey=640,shown=9;
    enum Act { Show, Video };
    std::vector<Replay::Entry> list;
    bool open=false,sure=false;
    int row=0,top=0;
    float show=0;
    std::function<void(const Replay::Entry&,Act)> act;
    // What the right side tells of the chosen run: its way, its laps and how fast it was.
    struct Spot { float x,y,fast; };
    std::vector<Spot> way;
    std::vector<float> laps;
    float fastest=0,average=0;
    std::filesystem::path told;

    void start(Race &r) {
        r.saved();
        list=Replay::list(r.shelf);
        open=true; sure=false; told.clear();
        row=top=0;
        choose();
    }
    void choose() {
        row=std::clamp(row,0,std::max(0,int(list.size())-1));
        top=std::clamp(top,std::max(0,row-shown+1),row);
        if(list.empty()) {way.clear(); laps.clear(); told.clear(); return;}
        if(told==list[row].file) return;
        told=list[row].file;
        way.clear(); laps.clear(); fastest=average=0;
        Replay run;
        if(!run.read(told)) return;
        // The way of one lap at most, or the drawing would cover itself again and again.
        const int cars=run.head.cars,n=int(run.clocks.size());
        float west=1e9f,east=-1e9f,south=1e9f,north=-1e9f,x=1e9f,z=1e9f;
        float moving=0,far_=0;
        for(int k=0;k<n;k++) {
            const auto &c=run.cars[size_t(k)*cars];
            const float v=std::hypot(c.speed/300.f,c.slide/300.f);
            fastest=std::max(fastest,v);
            if(k && run.clocks[k]>run.head.lightsOut && (!(run.head.finish[0]>0) || run.clocks[k]<run.head.finish[0])) {const float h=run.clocks[k]-run.clocks[k-1]; moving+=h; far_+=v*h;}
            if(std::hypot(c.x-x,c.z-z)<26 || way.size()>420) continue;
            x=c.x; z=c.z;
            way.push_back({x,z,v});
            west=std::min(west,x); east=std::max(east,x); south=std::min(south,z); north=std::max(north,z);
        }
        average=moving>0?far_/moving:0;
        const float span=std::max({east-west,north-south,50.f});
        for(auto &p:way) {p.x=.5f+(p.x-(west+east)/2)/span; p.y=.5f-(p.y-(south+north)/2)/span;}
        float last=0;
        for(auto &e:run.events) if(e.car==0 && e.last>0 && e.last!=last) laps.push_back(last=e.last);
    }
    bool update(Race &r,runtime::Input &input,const Pointer &mouse,bool esc,float dt) {
        using namespace wi::input;
        show+=std::clamp((open?1.f:0.f)-show,-dt*6,dt*5);
        if(!open) return false;
        const auto *hit=mouse.under();
        if(mouse.click && hit && hit->id==touchKey) {if(hit->value==VK_ESCAPE) esc=true; else input.taps[hit->value]=true;}
        auto tap=[&](int key,BUTTON pad) {return input.taps[key] || Press(pad);};
        const int step=int(tap(VK_DOWN,GAMEPAD_BUTTON_DOWN))-int(tap(VK_UP,GAMEPAD_BUTTON_UP));
        const int was=row,wheel=input.wheel>0?-1:input.wheel<0?1:0;
        const bool enter=tap(VK_RETURN,GAMEPAD_BUTTON_XBOX_A),video=tap('E',GAMEPAD_BUTTON_XBOX_X),keep=tap('K',GAMEPAD_BUTTON_XBOX_Y),drop=input.taps[VK_DELETE],leave=esc || tap(VK_BACK,GAMEPAD_BUTTON_XBOX_B);
        std::fill_n(input.taps,256,false);
        if(leave) {
            if(sure) {sure=false; return true;}
            open=false; r.paused=false;
            return true;
        }
        if(list.empty()) return true;
        if(step || wheel) row=std::clamp(row+step+wheel,0,int(list.size())-1);
        if(hit && mouse.click && hit->id>=touchRow && hit->id<touchRow+shown) {
            const int k=top+hit->id-touchRow;
            // A second click on the same run shows it.
            if(k==row && !sure) {act(list[row],Show); return true;}
            row=k;
        }
        if(row!=was) {sure=false; r.beep(990,.03f); choose();}
        auto &run=list[row];
        if(drop) {
            if(!sure) {sure=true; return true;}
            std::error_code bad;
            std::filesystem::remove(run.file,bad);
            sure=false;
            list.erase(list.begin()+row);
            choose();
            return true;
        }
        if(keep && Replay::keep(run.file,!run.head.kept)) {run.head.kept=!run.head.kept; r.beep(990,.04f);}
        if(enter || video) {sure=false; act(run,video?Video:Show);}
        return true;
    }
    static std::string title(const Replay::Head &h) {
        std::string out=Race::modes[h.mode%3];
        if(h.mode==Race::Duel) out+="   "+std::to_string(h.laps)+(h.laps==1?" LAP":" LAPS");
        return out;
    }
    void draw(const Brush &b,const Race &r) const {
        if(show<=.01f) return;
        const float t=ramp(0,1,show);
        b.veil(nullptr,0,0,b.W,Brush::H,.62f,t);
        Brush q=b;
        q.alpha=b.alpha*t;
        const float x=96;
        q.text(x,104,18,"REPLAYS",mint,Brush::Left,.10f,6);
        q.text(x-4,126,72,"Recent runs",white,Brush::Left,.08f);
        q.picture("ribbon",x,222,300,20,Brush::faded(white,.75f));
        if(list.empty()) {
            q.text(x,330,26,"Nothing here yet.",white,Brush::Left,.1f);
            q.text(x,374,20,"Every race, time trial and free drive is recorded by itself. The last "+std::to_string(Replay::recent)+" stay.",dim);
            key(q,x,1010,{"ESC"},"BACK",VK_ESCAPE);
            return;
        }
        const float c[]={x+18,x+200,x+420,x+690,x+860,x+1030};
        static constexpr const char *heads[]={"WHEN","CIRCUIT","KIND","PLACE","TIME","BEST LAP"};
        for(int k=0;k<6;k++) q.text(c[k]+(k>3?90:0),272,14,heads[k],dim,k>3?Brush::Right:Brush::Left,.05f,1.5f);
        float y=314;
        for(int k=top;k<std::min(top+shown,int(list.size()));k++) {
            const auto &h=list[k].head;
            const bool on=k==row;
            if(on) {
                q.picture("fade",x-24,y-16,1180,56,Brush::faded(mint,.22f));
                q.rule(x-24,y-16,4,56,mint);
            }
            q.touch(x-24,y-16,1180,58,touchRow+k-top);
            const Color tone=on?white:Brush::faded(white,.82f);
            const float bold=on?.16f:.04f;
            q.round("pill",x,y-1,8,24,Hud::paint(h.team[0]),4);
            q.text(c[0],y,20,Watch::day(h.date,"%d.%m.  %H:%M"),tone,Brush::Left,bold);
            q.text(c[1],y,20,Map::at(h.circuit%Map::Places).name,tone,Brush::Left,bold);
            q.text(c[2],y+1,18,title(h),tone,Brush::Left,bold);
            if(h.mode==Race::Duel) q.text(c[3],y,20,h.done?std::to_string(h.place[0])+" / "+std::to_string(h.cars):"NO FINISH",h.done && h.place[0]==1?amber:tone,Brush::Left,bold);
            const float time=h.done?h.finish[0]-h.lightsOut:h.seconds-h.lightsOut;
            q.text(c[4]+90,y,20,h.done?Race::stamp(time):Watch::time(time),h.done?tone:dim,Brush::Right,bold);
            if(h.best[0]>0) q.text(c[5]+90,y,20,Race::stamp(h.best[0]),tone,Brush::Right,bold);
            if(h.kept) q.picture("dot",c[5]+104,y+6,11,11,amber);
            y+=62;
        }
        if(int(list.size())>shown) {
            const float high=62*shown-16,share=float(shown)/list.size();
            q.rule(x+1180,298,3,high,Brush::faded(white,.22f));
            q.rule(x+1180,298+high*top/list.size(),3,high*share,Brush::faded(white,.8f));
        }
        detail(q,x+1240,b.W-96,list[row].head,r);
        float h=x;
        if(sure) {
            q.text(x,952,22,"Delete this run for good?",red,Brush::Left,.14f);
            h=key(q,h,1010,{"DEL"},"DELETE",VK_DELETE);
            key(q,h,1010,{"ESC"},"NO",VK_ESCAPE);
            return;
        }
        q.text(x,952,17,"The last "+std::to_string(Replay::recent)+" runs stay. Those with a yellow dot are kept until you delete them.",dim);
        h=key(q,h,1010,{"ENTER"},"WATCH",VK_RETURN);
        h=key(q,h,1010,{"E"},"SAVE VIDEO",'E');
        h=key(q,h,1010,{"K"},list[row].head.kept?"DO NOT KEEP":"KEEP",'K');
        h=key(q,h,1010,{"DEL"},"DELETE",VK_DELETE);
        key(q,h,1010,{"ESC"},"BACK",VK_ESCAPE);
    }
    void detail(const Brush &q,float x,float right,const Replay::Head &h,const Race &r) const {
        const float w=right-x;
        // The way on the land, as slow as the corners and as fast as the straights.
        const float size=std::min(w,360.f),left=x+(w-size)/2,top_=250;
        for(auto &p:way) {
            const float v=std::clamp((p.fast/std::max(fastest,1.f)-.25f)/.7f,0.f,1.f);
            const Color tone=v<.5f?Brush::mix(red,amber,v*2):Brush::mix(amber,mint,v*2-1);
            q.picture("dot",left+p.x*size-3.6f,top_+p.y*size-3.6f,7.2f,7.2f,tone);
        }
        if(!way.empty()) q.picture("ring",left+way[0].x*size-9,top_+way[0].y*size-9,18,18,white);
        float y=top_+size+40;
        auto fact=[&](const char *name,const std::string &value,Color tone=white) {
            q.text(x,y+2,15,name,dim,Brush::Left,.05f,1.5f);
            q.text(right,y,20,value,tone,Brush::Right,.1f);
            y+=34;
        };
        if(!r.skies.empty()) fact("WEATHER",r.skies[h.mood%r.skies.size()]);
        if(h.mode==Race::Duel) fact("RIVALS",Race::levels[std::clamp(h.level,0,2)]);
        fact("TOP SPEED",std::to_string(int(fastest*3.6f+.5f))+" KM/H");
        fact("AVERAGE",std::to_string(int(average*3.6f+.5f))+" KM/H");
        for(size_t k=0;k<laps.size() && k<4;k++) fact(("LAP "+std::to_string(k+1)).c_str(),Race::stamp(laps[k]),laps[k]==h.best[0]?amber:white);
    }
    static float key(const Brush &q,float x,float y,std::initializer_list<const char*> keys,const char *what,int code) {
        const float until=q.hint(x,y,keys,what);
        q.touch(x-6,y-12,until-x-10,50,touchKey,code);
        return until;
    }
};
}
