#pragma once
#include "Cinema.h"
#include "Hud.h"
#include "Reel.h"
#include <chrono>
#include <shellapi.h>
#include <shlobj.h>

namespace alpine {
// Shows a run again: from every side, slowly or fast, from any moment on, and makes a video of it. Replay.h knows where the cars were, the race
// draws them, and everything else follows from that as it did when they were driven.
struct Watch {
    using P=DirectX::XMFLOAT3;
    using Color=Canvas::Color;
    using Scene=wi::scene::Scene;
    static constexpr Color white=Canvas::white,mint=Canvas::mint,amber=Canvas::amber,dim{.84f,.91f,.93f,.86f};
    enum View { Auto, Chase, Far_, Roll, Helmet, Roadside, Aerial, Front, Side, Orbit, Views };
    static constexpr const char *views[]={"AUTO","CHASE","FAR","ROLL BAR","HELMET","ROADSIDE","AERIAL","FRONT","SIDE","ORBIT"};
    static constexpr float rates[]={.125f,.25f,.5f,1,2,4};
    static constexpr const char *speeds[]={"1/8 SPEED","1/4 SPEED","1/2 SPEED","","2 X SPEED","4 X SPEED"};
    static constexpr int touchBar=500,touchKey=501,touchSheet=510;
    Replay tape;
    bool on=false,still=false,display=true;
    float t=0,idle=0;
    int rate=3;
    View view=Auto;
    // The part between two marks, in seconds of the run. Below zero there is no mark.
    float from=-1,until=-1;
    std::string word;
    float wordAge=99;
    // What the main program does for it: the weather without a fade, the height of the picture to draw for (0 is the screen), and the way out.
    std::function<void(int)> sky;
    std::function<void(int)> tall;
    std::function<void()> leave;
    HWND window=nullptr;

    void tell(const std::string &text) {word=text; wordAge=0;}
    float first() const {return tape.clocks.empty()?0:tape.clocks.front();}
    float last() const {return tape.seconds();}

    // Shots of the camera that directs itself. The car stays in every picture.
    struct Cut { float from; View view; float a=0,b=0; };
    std::vector<Cut> plan;
    int cut=-1;
    void direct() {
        static constexpr struct { View view; float long_,a,b; } turns[]={{Chase,7},{Roadside,8},{Front,5},{Aerial,7,-26,-11},{Helmet,6},{Roadside,8},{Side,4.5f},{Far_,7},{Aerial,6,30,13},{Roll,6}};
        plan.clear(); cut=-1;
        const auto &h=tape.head;
        float at=first();
        if(h.mode==Race::Duel) {plan.push_back({at,Chase}); at=h.lightsOut+5;}
        for(size_t k=h.mode==Race::Duel?1:0;at<last();k++) {
            const auto &n=turns[k%std::size(turns)];
            plan.push_back({at,n.view,n.a,n.b});
            at+=n.long_;
        }
        // The end of a race is seen from beside the line, then from in front of the car.
        if(const float end=h.finish[0];h.done && end>0) {
            plan.erase(std::remove_if(plan.begin(),plan.end(),[end](const Cut &c) {return c.from>end-4.5f;}),plan.end());
            plan.push_back({end-1.8f,Roadside,1}); plan.push_back({end+2.4f,Front});
        }
        if(plan.empty()) plan.push_back({first(),Chase});
    }

    bool start(Race &r,Scene &s,const std::filesystem::path &file) {
        r.saved();
        if(!tape.read(file)) return false;
        r.stage(s,tape.head);
        sky(tape.head.mood);
        on=true; still=false; rate=3; from=until=-1; sheet=false; idle=0; own=false; told=tape.head.mood; az=2.5f; el=.16f; away=6.5f;
        wordAge=99; swinging=scrubbing=false;
        cars.clear();
        for(auto &d:r.field) cars.push_back(&d.car);
        direct();
        show(r);
        seek(r,s,first());
        return true;
    }
    void stop(Race &r,Scene &s) {
        on=sheet=false;
        tape={}; cars.clear(); plan.clear();
        r.strike(s);
    }
    std::vector<Machine*> cars;
    std::vector<float> progress;
    // Weather that was chosen by hand stays.
    bool own=false;
    int told=0;
    void show(Race &r) const {r.shown=!display?2:r.before.shown==2?0:r.before.shown;}

    // Puts everything where it was at a moment. passed is the part of the run that the last picture took.
    void move(Race &r,float to,float passed) {
        const float before=t,length=r.track.length();
        t=std::clamp(to,first(),last());
        if(passed>0) passed=std::max(0.f,t-before);
        r.passed=passed; r.clock=t;
        tape.pose(t,passed,cars,progress,r.track);
        for(size_t k=0;k<r.field.size();k++) {
            auto &d=r.field[k];
            d.laps=int(floorf(progress[k]/length)); d.since=progress[k]-d.laps*length;
            const auto e=tape.told(int(k),t);
            if(&d==&r.me() && passed>0 && e.last!=d.last && e.last>0) r.say("LAP TIME   "+Race::stamp(e.last),3.5f,e.last<=e.best?mint:white,.3f);
            d.began=e.began; d.best=e.best; d.last=e.last; d.finish=e.finish;
        }
        r.order();
        const bool duel=tape.head.mode==Race::Duel;
        r.phase=duel && t<r.lightsOut?Race::Grid:Race::Run;
        if(duel && passed>0) {
            auto lamps=[](float c) {return std::clamp(int(c-2.4f)+(c>2.4f?1:0),0,5);};
            if(t<r.lightsOut && lamps(t)>lamps(before)) r.beep(660,.16f);
            if(before<r.lightsOut && t>=r.lightsOut) {r.say("GO",1.4f,mint); r.beep(1320,.5f);}
        }
        const int now=mood(t);
        if(!own && now!=told) {if(passed>0) r.weather(now); else sky(now);}
        told=now;
        frame(r,passed);
    }
    int mood(float at) const {
        int now=tape.head.mood;
        for(auto &e:tape.events) {if(e.clock>at) break; if(e.car<0) now=e.what;}
        return std::clamp(now,0,moods-1);
    }
    int moods=1;
    void seek(Race &r,Scene &s,float to) {
        r.fx.clear(s,r.track);
        move(r,to,0);
        settle(r);
    }
    // After a jump the camera stands at once where it would have come to.
    void settle(Race &r) {
        const auto &c=r.me().car;
        trail=r.behind=c.yaw; r.pull=0; r.shake=0;
        frame(r,0);
        r.camera(2);
    }

    // Camera.
    float az=2.5f,el=.16f,away=6.5f,trail=0,over=0;
    View seen=Views;
    bool changed=false;
    void frame(Race &r,float passed) {
        const auto &c=r.me().car;
        View v=view;
        float a=-20,b=-20,u=0;
        bool line=false,jump=false;
        if(view==Auto) {
            int k=0;
            while(k+1<int(plan.size()) && plan[k+1].from<=t) k++;
            if(k!=cut) {cut=k; jump=true;}
            const float end=k+1<int(plan.size())?plan[k+1].from:last();
            v=plan[k].view; a=plan[k].a; b=plan[k].b; u=std::clamp((t-plan[k].from)/std::max(end-plan[k].from,.1f),0.f,1.f);
            line=v==Roadside && a==1;
        } else cut=-1;
        trail=wrapAngle(trail+wrapAngle(c.yaw-trail)*(1-expf(-5*passed)));
        // The shelter above the lake has a roof, and away from the road nothing says where the car goes next.
        const float s=r.track.lap(c.at.s);
        if((v==Aerial || v==Front) && (c.wild || (Map::alps() && s>3770 && s<4130))) v=Chase;
        if(v!=seen) {seen=v; jump=true;}
        // Nothing is blurred by the way from one place to the next.
        if(jump) {changed=true; r.cut=.18f;}
        r.outside={}; r.still={}; r.near_=false;
        const P at{float(c.x),c.y+.6f,float(c.z)};
        switch(v) {
        case Far_: r.view=Race::Far_; break;
        case Roll: r.view=Race::Roll; break;
        case Helmet: r.view=Race::Helmet; break;
        case Roadside:
            r.view=Race::Trackside;
            if(line) {
                const P eye=r.track.place(r.track.start+27,c.at.side<-1.2f?5.2f:-5.2f,.85f);
                r.outside={eye,at,std::clamp(2*atanf(4.2f/std::max(hypotf(at.x-eye.x,at.z-eye.z),3.f))*57.3f,16.f,64.f)}; r.near_=true;
            }
            break;
        case Aerial: r.outside={r.track.place(c.at.s+a+(b-a)*u,std::clamp(c.at.side*.5f+2.5f,-5.f,5.f),10.5f),at,46}; r.near_=true; break;
        case Front: {
            // Whoever drives between the camera and the car would fill the picture. It looks over them then.
            P eye=r.track.place(c.at.s+10.5f,std::clamp(c.at.side*.3f+2.6f,-4.f,4.4f),1.3f);
            const float dx=at.x-eye.x,dz=at.z-eye.z,l=std::max(hypotf(dx,dz),1.f);
            float want=0;
            for(auto &d:r.field) if(&d!=&r.me()) {
                const float x=float(d.car.x)-eye.x,z=float(d.car.z)-eye.z,along=(x*dx+z*dz)/l,beside=fabsf(x*dz-z*dx)/l;
                want=std::max(want,ramp(-9,-4,along)*(1-ramp(l-3.5f,l-1,along))*(1-ramp(1.6f,3.4f,beside)));
            }
            over=jump || passed<=0?want:over+(want-over)*(1-expf(-2.5f*passed));
            eye.y+=2.9f*over;
            r.outside={eye,at,43}; r.near_=true;
            break;
        }
        case Side: r.still={{2.7f,.66f,-3.7f},{.1f,.44f,.9f},50,true}; break;
        case Orbit: {
            const float way=trail+az;
            P eye{at.x+away*sinf(way)*cosf(el),at.y+away*sinf(el),at.z+away*cosf(way)*cosf(el)};
            eye.y=std::max(eye.y,r.track.under(eye.x,eye.z,c.y,c.wild,c.at.i)+.35f);
            r.outside={eye,at,48}; r.near_=true;
            break;
        }
        default: r.view=Race::Chase;
        }
        // Race::camera() counts this down only for the views it makes itself.
        if(r.outside.fov>0 || r.still.fov>0) r.cut=std::max(0.f,r.cut-passed);
    }

    bool scrubbing=false,swinging=false;
    void update(Race &r,Scene &s,runtime::Input &input,const Pointer &mouse,bool esc,float dt) {
        using namespace wi::input;
        wordAge+=dt;
        if(job.on) {std::fill_n(input.taps,256,false); film(r,s,esc); return;}
        const auto *hit=mouse.under();
        // A word below the picture is as good as its key.
        if(mouse.click && hit && hit->id==touchKey) {if(hit->value==VK_ESCAPE) esc=true; else input.taps[hit->value]=true;}
        auto tap=[&](int key,BUTTON pad) {return input.taps[key] || Press(pad);};
        idle=mouse.moved || mouse.click || esc || std::any_of(input.taps,input.taps+256,[](bool k) {return k;})?0:idle+dt;
        if(sheet) {
            choose(r,s,input,mouse,esc);
            std::fill_n(input.taps,256,false);
            if(!job.on) {r.passed=0; r.tempo=0;}
            return;
        }
        if(esc || Press(GAMEPAD_BUTTON_XBOX_B)) {if(leave) leave(); return;}
        bool turned=false;
        if(tap(VK_SPACE,GAMEPAD_BUTTON_XBOX_A) || input.taps['P']) {
            if(still && t>=last()-.01f) seek(r,s,first());
            still=!still;
        }
        if(tap(VK_UP,GAMEPAD_BUTTON_UP)) rate=std::min(rate+1,int(std::size(rates))-1);
        if(tap(VK_DOWN,GAMEPAD_BUTTON_DOWN)) rate=std::max(rate-1,0);
        if(tap('C',GAMEPAD_BUTTON_XBOX_Y)) {view=View((view+1)%Views); turned=true;}
        if(tap(VK_TAB,GAMEPAD_BUTTON_XBOX_L1) && r.field.size()>1) {r.ride((r.seat+1)%int(r.field.size())); turned=true;}
        if(input.taps['D']) {display=!display; show(r);}
        if(input.taps['T']) own=true;
        if(input.taps['I']) {from=t; if(until<=from) until=-1; tell("THE VIDEO BEGINS HERE");}
        if(input.taps['O']) {until=t; if(from>=until) from=-1; tell("THE VIDEO ENDS HERE");}
        if(input.taps['F'] && !file.empty()) reveal();
        if(tap('E',GAMEPAD_BUTTON_XBOX_X)) {open(); r.passed=0; r.tempo=0; return;}
        const float jump=input.keys[VK_SHIFT]?.5f:5.f;
        const int way=int(tap(VK_RIGHT,GAMEPAD_BUTTON_RIGHT))-int(tap(VK_LEFT,GAMEPAD_BUTTON_LEFT));
        if(way) seek(r,s,t+way*jump);
        if(input.taps[VK_HOME]) seek(r,s,first());
        // The bar follows the mouse. Dragging anywhere else swings the camera around the car.
        if(mouse.click) {scrubbing=hit && hit->id==touchBar; swinging=!hit;}
        if(!mouse.down) {
            if(scrubbing) seek(r,s,t);
            scrubbing=swinging=false;
        }
        if(scrubbing && hit && hit->id==touchBar) bar=*hit;
        const float pulled=float(input.mouseX*input.mouseX+input.mouseY*input.mouseY);
        if(swinging && pulled>0) {
            if(view!=Orbit) {
                const auto &c=r.me().car;
                const float x=r.eye.x-float(c.x),y=r.eye.y-c.y-.6f,z=r.eye.z-float(c.z);
                trail=c.yaw; az=atan2f(x,z)-trail; away=std::clamp(sqrtf(x*x+y*y+z*z),3.2f,24.f); el=std::clamp(atan2f(y,hypotf(x,z)),-.05f,1.35f);
                view=Orbit;
            }
            az+=input.mouseX*.0052f; el=std::clamp(el+input.mouseY*.0042f,-.05f,1.35f);
        }
        if(input.wheel!=0) {if(view!=Orbit) view=Orbit; away=std::clamp(away*powf(.88f,float(input.wheel)),2.6f,40.f);}
        if(scrubbing) move(r,first()+(last()-first())*std::clamp((mouse.x-bar.x)/bar.w,0.f,1.f),0);
        else {
            const float step=still?0:std::min(dt,.1f)*rates[rate];
            move(r,t+step,step);
            if(!still && t>=last()-.0005f) still=true;
        }
        r.tempo=r.passed>0?rates[rate]:0;
        if(turned || scrubbing) settle(r);
    }
    Pointer::Hit bar{};

    // The sheet before a video.
    bool sheet=false;
    int line=0,part=0;
    enum Line { Camera, Part, Words, Go, Lines };
    struct Piece { std::string name; float from,until; };
    std::vector<Piece> pieces;
    void open() {
        pieces={{"WHOLE RUN",first(),last()}};
        // The best lap of the car that is followed, if it was driven to its end.
        for(auto &e:tape.events) if(e.car==0 && e.last>0 && e.last==tape.head.best[0]) {
            const float end=e.clock,begin=std::max(first(),end-e.last);
            if(end-begin<last()-first()-8) pieces.push_back({"BEST LAP",begin,std::min(end+.6f,last())});
            break;
        }
        if(from>=0 || until>=0) pieces.push_back({"MARKED PART",from>=0?from:first(),until>=0?until:last()});
        part=from>=0 || until>=0?int(pieces.size())-1:0;
        sheet=true; line=Go;
    }
    void choose(Race &r,Scene &s,runtime::Input &input,const Pointer &mouse,bool esc) {
        using namespace wi::input;
        auto tap=[&](int key,BUTTON pad) {return input.taps[key] || Press(pad);};
        const auto *hit=mouse.under();
        const bool over=hit && hit->id>=touchSheet && hit->id<touchSheet+Lines;
        if(esc || tap(VK_BACK,GAMEPAD_BUTTON_XBOX_B)) {sheet=false; return;}
        if(tap(VK_UP,GAMEPAD_BUTTON_UP)) line=(line+Lines-1)%Lines;
        if(tap(VK_DOWN,GAMEPAD_BUTTON_DOWN)) line=(line+1)%Lines;
        if(over && (mouse.moved || mouse.click)) line=hit->id-touchSheet;
        const int step=int(tap(VK_RIGHT,GAMEPAD_BUTTON_RIGHT))-int(tap(VK_LEFT,GAMEPAD_BUTTON_LEFT)),pick=over && mouse.click?hit->value:-1;
        auto cycle=[&](int v,int n) {return pick>=0?pick%n:(v+step+n)%n;};
        if(step || pick>=0) {
            if(line==Camera) {view=View(cycle(view,Views)); settle(r);}
            if(line==Part) part=cycle(part,int(pieces.size()));
            if(line==Words) {display=cycle(display?0:1,2)==0; show(r);}
        }
        if((line==Go && over && mouse.click) || tap(VK_RETURN,GAMEPAD_BUTTON_XBOX_A)) make(r,s,{});
    }

    // The video. Every picture stands for exactly one sixtieth of a second however long it takes to draw, and the mixer plays the same sixtieth.
    struct Job {
        bool on=false,taking=false;
        float from=0,until=0;
        int lead=0,settle=0,frames=0,total=1;
        std::chrono::steady_clock::time_point began;
        LONG_PTR style=0;
        WINDOWPLACEMENT place{sizeof(WINDOWPLACEMENT)};
        RECT at{};
    } job;
    mutable Reel reel;
    Cinema cinema;
    std::filesystem::path file;
    static std::filesystem::path folder() {
        PWSTR found=nullptr;
        std::filesystem::path out=".";
        if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos,KF_FLAG_CREATE,nullptr,&found)) && found) out=found;
        CoTaskMemFree(found);
        return out/"Lac Serein";
    }
    static std::string day(int64_t date,const char *how) {
        const std::time_t at=date;
        std::tm when{};
        if(localtime_s(&when,&at)) return "";
        char text[40];
        std::strftime(text,sizeof text,how,&when);
        return text;
    }
    // Shows the finished video among the files of the computer.
    void reveal() const {
        const std::wstring words=L"/select,\""+std::filesystem::absolute(file).wstring()+L"\"";
        ShellExecuteW(nullptr,L"open",L"explorer.exe",words.c_str(),nullptr,SW_SHOWNORMAL);
    }
    bool make(Race &r,Scene &s,const std::filesystem::path &wanted) {
        const auto piece=pieces[part];
        std::error_code bad;
        auto path=wanted;
        if(path.empty()) {
            const auto where=folder();
            std::filesystem::create_directories(where,bad);
            const std::string name=std::string(Map::now().name)+" "+day(tape.head.date,"%Y-%m-%d %H-%M");
            path=where/(name+".mp4");
            for(int k=2;std::filesystem::exists(path,bad);k++) path=where/(name+" ("+std::to_string(k)+").mp4");
        }
        sheet=false;
        const auto room=std::filesystem::space(std::filesystem::absolute(path).parent_path(),bad);
        if(!bad && double(room.available)<Cinema::size(piece.until-piece.from)*1.3+3e8) {tell("NOT ENOUGH ROOM ON THE DISK"); return false;}
        if(!cinema.open(path.wstring())) {tell(cinema.trouble); cinema.close(false); return false;}
        file=path;
        job={};
        job.on=true; job.from=std::clamp(piece.from,first(),last()); job.until=std::clamp(piece.until,job.from,last());
        job.total=std::max(1,int((job.until-job.from)*Cinema::fps));
        job.began=std::chrono::steady_clock::now();
        // The picture of a video has its own size, whatever the window had.
        wi::graphics::GetDevice()->WaitForGPU();
        job.style=GetWindowLongPtrW(window,GWL_STYLE);
        GetWindowPlacement(window,&job.place); GetWindowRect(window,&job.at);
        MONITORINFO area{sizeof(MONITORINFO)};
        GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&area);
        SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE);
        SetWindowPos(window,HWND_TOP,area.rcMonitor.left,area.rcMonitor.top,Reel::width,Reel::height,SWP_FRAMECHANGED);
        tall(Reel::height);
        wi::eventhandler::SetVSync(false);
        SetThreadExecutionState(ES_CONTINUOUS|ES_SYSTEM_REQUIRED);
        reel.start([this](const uint8_t *data,uint32_t pitch) {cinema.picture(data,pitch);});
        r.sound.manual();
        rate=3; still=false; r.message=0;
        // Smoke and the camera need a run-up, light and detail a moment.
        const float lead=std::min(1.f,job.from-first());
        seek(r,s,job.from-lead);
        job.lead=int(lead*Cinema::fps+.5f); job.settle=110;
        r.passed=0; r.tempo=0;
        return true;
    }
    void film(Race &r,Scene &s,bool esc) {
        job.taking=false;
        r.passed=0; r.tempo=0;
        if(esc || !cinema.trouble.empty()) {finish(r,s,false); return;}
        if(job.settle>0) {job.settle--; return;}
        constexpr float step=1.f/Cinema::fps;
        if(job.lead==0 && (job.frames>=job.total || t>=last()-.0005f)) {finish(r,s,true); return;}
        changed=false;
        move(r,t+step,step);
        r.tempo=1;
        if(job.lead>0) {if(--job.lead==0) job.settle=50; return;}
        // Nobody sees how the picture comes together after a cut.
        if(changed) {job.settle=50; return;}
        job.taking=true;
        job.frames++;
    }
    // One sixtieth of a second of sound for a picture.
    void hear(Race &r) {
        if(!job.taking) return;
        auto &sound=r.sound.tape;
        sound.clear();
        r.sound.expose(Cinema::rate/Cinema::fps);
        const float loud=light();
        for(auto &v:sound) v=int16_t(v*loud);
        cinema.sound(sound.data(),sound.size()/2);
        sound.clear();
    }
    // The picture comes out of the dark and goes back there.
    float light() const {return job.on?std::clamp(std::min(job.frames/24.f,(job.total-job.frames)/44.f),0.f,1.f):1;}
    void finish(Race &r,Scene &s,bool good) {
        reel.rest();
        const std::string why=cinema.trouble;
        const bool made=cinema.close(good);
        const bool fallen=!made && (good || !why.empty());
        if(made) tell("VIDEO SAVED     "+nice(file));
        else tell(fallen?"NO VIDEO     "+(cinema.trouble.empty()?why:cinema.trouble):"VIDEO CANCELLED");
        if(!made) file.clear();
        end(r);
        still=true;
        seek(r,s,job.from);
    }
    void end(Race &r) {
        job.on=job.taking=false;
        SetThreadExecutionState(ES_CONTINUOUS);
        wi::eventhandler::SetVSync(true);
        r.sound.live();
        wi::graphics::GetDevice()->WaitForGPU();
        SetWindowLongPtrW(window,GWL_STYLE,job.style);
        const RECT &a=job.at;
        if(job.style&WS_CAPTION) SetWindowPlacement(window,&job.place);
        SetWindowPos(window,HWND_TOP,a.left,a.top,a.right-a.left,a.bottom-a.top,SWP_FRAMECHANGED|(job.style&WS_CAPTION?SWP_NOMOVE|SWP_NOSIZE:0));
        tall(0);
    }
    // Folder and name, in letters that the typeface has.
    static std::string nice(const std::filesystem::path &p) {
        std::string out="Videos / "+p.parent_path().filename().string()+" / "+p.filename().string();
        return out;
    }

    static std::string time(float v) {
        char text[24];
        const int s=std::max(0,int(v));
        snprintf(text,sizeof text,"%d:%02d",s/60,s%60);
        return text;
    }
    void draw(const Brush &b,const Race &r) const {
        if(!on) return;
        if(job.on) {making(b); return;}
        if(sheet) {ask(b); return;}
        saying(b);
        const float show=still?1.f:std::clamp((3.6f-idle)*2.5f,0.f,1.f);
        if(show<=0) return;
        Brush q=b;
        q.alpha=b.alpha*show;
        const float x=96,w=b.W-x-430,y=940;
        q.veil("haze",b.W/2-420,-90,840,240,.30f,.5f);
        q.veil("haze",-260,830,b.W-60,420,.36f,.62f);
        std::string head=view==Auto?std::string("AUTO   ")+views[seen]:views[view];
        if(r.seat) head+=std::string("     ")+Garage::liveries[r.me().team].name;
        if(rate!=3) head+=std::string("     ")+speeds[rate];
        q.text(b.W/2,30,16,still?"REPLAY PAUSED":"REPLAY",mint,Brush::Middle,.1f,5);
        q.text(b.W/2,56,24,head,white,Brush::Middle,.12f,1);
        // The bar of time with the laps of the car and the part for a video.
        const float all=std::max(last()-first(),.1f);
        auto at=[&](float v) {return x+w*std::clamp((v-first())/all,0.f,1.f);};
        q.rule(x,y,w,4,Brush::faded(white,.28f));
        if(from>=0 || until>=0) {
            const float a=at(from>=0?from:first()),e=at(until>=0?until:last());
            q.rule(a,y-7,std::max(e-a,2.f),4,amber);
            q.rule(a,y-7,2,18,amber); q.rule(e-2,y-7,2,18,amber);
        }
        q.rule(x,y,at(t)-x,4,mint);
        int lap=0;
        float old=-1;
        for(auto &e:tape.events) if(e.car==r.seat && e.began!=old) {
            old=e.began;
            if(e.began<=0) continue;
            lap++;
            const float p=at(e.began);
            const bool end=e.finish>0;
            q.rule(p,y-5,2,14,white);
            q.text(p,y-30,14,end?"FINISH":"LAP "+std::to_string(lap),dim,p>x+w-60?Brush::Right:Brush::Middle,.05f,1);
        }
        q.picture("glow",at(t)-26,y-24,52,52,Brush::faded(mint,.7f));
        q.picture("dot",at(t)-9,y-7,18,18,white);
        q.touch(x-10,y-24,w+20,48,touchBar);
        q.pointer.hits.back().x=x; q.pointer.hits.back().w=w;
        const float shift=tape.head.mode==Race::Duel?tape.head.lightsOut:first();
        q.text(x,y+22,22,time(t-shift),white,Brush::Left,.14f);
        q.text(x+w,y+22,22,time(last()-shift),dim,Brush::Right,.06f);
        float h=x;
        h=key(q,h,1010,{"SPACE"},still?"PLAY":"PAUSE",VK_SPACE);
        h=key(q,h,1010,{"LEFT","RIGHT"},"5 SECONDS",0);
        h=key(q,h,1010,{"UP","DOWN"},"SPEED",0);
        h=key(q,h,1010,{"C"},"CAMERA",'C');
        if(r.field.size()>1) h=key(q,h,1010,{"TAB"},"OTHER CAR",VK_TAB);
        h=key(q,h,1010,{"D"},"DISPLAY",'D');
        h=key(q,h,1010,{"I","O"},"MARK A PART",0);
        h=key(q,h,1010,{"E"},"SAVE VIDEO",'E');
        key(q,h,1010,{"ESC"},"BACK",VK_ESCAPE);
    }
    static float key(const Brush &q,float x,float y,std::initializer_list<const char*> keys,const char *what,int code) {
        const float until=q.hint(x,y,keys,what);
        if(code) q.touch(x-6,y-12,until-x-10,50,touchKey,code);
        return until;
    }
    void saying(const Brush &b) const {
        const float left=file.empty()?5.f:14.f;
        if(wordAge>=left || word.empty()) return;
        Brush q=b;
        q.alpha=b.alpha*std::min({1.f,wordAge/.15f,(left-wordAge)/.5f});
        const bool made=!file.empty() && word.rfind("VIDEO SAVED",0)==0;
        const float w=q.width(word,22,.12f,1);
        q.veil("haze",b.W/2-w/2-180,760,w+360,made?190.f:140.f,.4f,.6f);
        q.text(b.W/2,806,22,word,made?mint:white,Brush::Middle,.12f,1);
        if(made) key(q,b.W/2-90,846,{"F"},"SHOW THE FILE",'F');
    }
    void ask(const Brush &b) const {
        b.veil(nullptr,0,0,b.W,Brush::H,.52f,.9f);
        const float x=96;
        b.text(x,104,18,"REPLAY",mint,Brush::Left,.10f,6);
        b.text(x-4,126,88,"Save a video",white,Brush::Left,.10f);
        b.picture("ribbon",x,236,390,26,Brush::faded(white,.75f));
        static constexpr const char *names[]={"CAMERA","PART","DISPLAY"};
        float y=340;
        for(int k=0;k<Go;k++) {
            const bool mine=k==line;
            if(mine) {
                b.picture("fade",x-24,y-15,1200,54,Brush::faded(mint,.20f));
                b.rule(x-24,y-15,4,54,mint);
            }
            b.touch(x-24,y-15,b.W-2*x+48,54,touchSheet+k,-1);
            b.text(x,y+3,17,names[k],mine?white:dim,Brush::Left,.08f,1.5f);
            const float left=x+170;
            if(k==Camera) b.choice(left,y-1,21,{views,views+Views},view,mine,touchSheet+k);
            if(k==Part) {
                std::vector<std::string> list;
                for(auto &p:pieces) list.push_back(p.name);
                b.choice(left,y-1,21,list,part,mine,touchSheet+k);
            }
            if(k==Words) b.choice(left,y-1,21,{"ON","OFF"},display?0:1,mine,touchSheet+k);
            y+=66;
        }
        const auto &p=pieces[part];
        char text[120];
        snprintf(text,sizeof text,"%s long, 1920 x 1080 with 60 pictures a second, about %d MB",time(p.until-p.from).c_str(),std::max(1,int(Cinema::size(p.until-p.from)/1e6+.5)));
        b.text(x,y+14,20,text,white);
        b.text(x,y+46,19,"It goes to Videos / Lac Serein on this computer. Other programs can be used meanwhile.",dim);
        y+=110;
        const bool mine=line==Go;
        if(mine) b.picture("glow",x-70,y-40,500,144,Brush::faded(mint,.30f));
        b.round(mine?"pill":"frame",x,y,360,62,mine?mint:Brush::faded(white,.6f),13);
        b.text(x+30,y+18,24,"MAKE THE VIDEO",mine?Canvas::ink:white,Brush::Left,.24f,1,mine?0.f:.7f);
        b.key("ENTER",x+268,y+17,28,mine?white:Brush::faded(white,.75f));
        b.touch(x,y,360,62,touchSheet+Go);
        float h=x;
        h=b.hint(h,1006,{"UP","DOWN"},"SELECT");
        h=b.hint(h,1006,{"LEFT","RIGHT"},"CHANGE");
        key(b,h,1006,{"ESC"},"BACK",VK_ESCAPE);
    }
    void making(const Brush &b) const {
        const float done=float(job.frames)/job.total,x=96,w=b.W-2*x,y=952;
        b.veil("haze",-260,800,b.W+520,460,.5f,.8f);
        b.text(x,y-62,18,"MAKING THE VIDEO",mint,Brush::Left,.1f,5);
        char text[120];
        const float gone=std::chrono::duration<float>(std::chrono::steady_clock::now()-job.began).count();
        snprintf(text,sizeof text,"%s of %s",time(float(job.frames)/Cinema::fps).c_str(),time(float(job.total)/Cinema::fps).c_str());
        float h=x+b.text(x,y-34,22,text,white,Brush::Left,.14f)+40;
        if(job.frames>120) {
            const int left=int(gone/done*(1-done));
            snprintf(text,sizeof text,left<50?"less than a minute left":"about %d min left",(left+40)/60);
            b.text(h,y-34,22,text,dim);
        }
        b.rule(x,y,w,5,Brush::faded(white,.28f));
        b.rule(x,y,w*done,5,mint);
        b.hint(x,1010,{"ESC"},"CANCEL");
    }
};
}
