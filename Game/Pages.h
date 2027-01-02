#pragma once
#include "Race.h"
#include <functional>

namespace alpine {
// The page behind Escape: what each key does, the settings, and the ways out. It pauses the race while it is open.
struct Pages {
    using Color=Canvas::Color;
    static constexpr Color white=Canvas::white,mint=Canvas::mint,amber=Canvas::amber,sky{.62f,.84f,1,1};
    static constexpr Color dim{.80f,.88f,.90f,.70f};
    enum Act { Resume, Begin, Restart, Controls, Settings, Lobby, Tour, Tapes, Quit, Acts };
    // One row of the settings. save rows keep their value in settings.txt.
    struct Setting {
        std::string icon,name,about;
        std::vector<std::string> options;
        std::function<int()> get;
        std::function<void(int)> set;
        bool slider=false,save=true;
    };
    std::vector<Setting> settings;
    std::function<void(Act)> act;
    Pointer pointer;
    bool open=false,inside=false,sure=false,quitting=false,readOnly=false;
    int item=0,row=0,sheet=0,answer=0;
    float show=0;
    // Escape as told by the window. The engine would close the program.
    static inline Pages *active=nullptr;
    static inline WNDPROC chain=nullptr;
    bool escape=false,hide=false;
    // While a video is made the program goes on behind other windows and keeps its size.
    bool busy=false;
    static constexpr const char *file="settings.txt";
    // The circuit of the next start.
    int land=Map::chosen;
    static constexpr int touchItem=100,touchRow=200,touchSheet=300,touchAnswer=320;

    static LRESULT CALLBACK listen(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto &me=*active;
        if(me.busy && (msg==WM_KILLFOCUS || (msg==WM_SYSKEYDOWN && w==VK_RETURN))) return 0;
        if(msg==WM_KEYDOWN && w==VK_ESCAPE) {
            if(!(l&(1<<30))) me.escape=true;
            return 0;
        }
        if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP) {
            RECT r{};
            GetClientRect(h,&r);
            const float k=1080.f/std::max<LONG>(1,r.bottom),x=short(LOWORD(l))*k,y=short(HIWORD(l))*k;
            if(fabsf(x-me.pointer.x)+fabsf(y-me.pointer.y)>1.5f) me.pointer.moved=true;
            me.pointer.x=x; me.pointer.y=y;
            if(msg==WM_LBUTTONDOWN) me.pointer.click=me.pointer.down=true;
            if(msg==WM_LBUTTONUP) me.pointer.down=false;
        }
        // No arrow in the middle of the road while driving.
        if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT && me.hide) {SetCursor(nullptr); return TRUE;}
        return CallWindowProcW(chain,h,msg,w,l);
    }
    void attach(HWND h) {
        if(chain) return;
        active=this;
        chain=WNDPROC(SetWindowLongPtrW(h,GWLP_WNDPROC,LONG_PTR(listen)));
    }
    void read() {
        if(readOnly) return;
        std::ifstream in(file);
        std::string name;
        for(int v;in>>name>>v;) for(auto &s:settings)
            if(s.save && key(s.name)==name && v>=0 && v<int(s.options.size())) s.set(v);
    }
    void write() const {
        if(readOnly) return;
        std::ofstream out(file);
        for(auto &s:settings) if(s.save) out<<key(s.name)<<' '<<s.get()<<'\n';
        // Read by Map::start() before anything is loaded.
        out<<"CIRCUIT "<<land<<'\n';
    }
    static std::string key(std::string name) {std::replace(name.begin(),name.end(),' ','_'); return name;}

    static std::vector<Act> items(const Race &r) {
        if(r.phase==Race::Off) return {Resume,Begin,Controls,Settings,Tapes,Quit};
        if(r.phase==Race::Menu) return {Resume,Controls,Settings,Tapes,Tour,Quit};
        return {Resume,Restart,Controls,Settings,Lobby,Quit};
    }
    static const char *title(Act a,const Race &r) {
        switch(a) {
        case Resume: return r.phase==Race::Off?"BACK TO TOUR":r.phase==Race::Menu?"BACK TO MENU":"RESUME";
        case Begin: return "RACE"; case Restart: return "RESTART"; case Controls: return "CONTROLS"; case Settings: return "SETTINGS";
        case Lobby: return "RACE MENU"; case Tour: return "LEAVE FOR TOUR"; case Tapes: return "REPLAYS"; default: return "QUIT GAME";
        }
    }
    static const char *icon(Act a) {
        static constexpr const char *names[]={"resume","race","restart","controls","settings","race","tour","film","quit"};
        return names[a];
    }
    void start(const Race &r) {
        open=true; inside=sure=false;
        item=0; row=0; answer=0;
        sheet=r.phase==Race::Off?1:0;
    }
    void stop() {open=inside=sure=false; write();}
    static bool tap(runtime::Input &input,int key,wi::input::BUTTON pad) {return input.taps[key] || wi::input::Press(pad);}

    // Returns whether the page is open. It then keeps all keys to itself.
    bool update(Race &r,runtime::Input &input,float dt) {
        using namespace wi::input;
        const bool esc=std::exchange(escape,false);
        show+=std::clamp((open?1.f:0.f)-show,-dt*6,dt*5);
        const bool pause=r.phase!=Race::Off && (input.taps['P'] || Press(GAMEPAD_BUTTON_XBOX_START));
        if(!open) {
            if(!esc && !pause) return false;
            start(r);
            r.paused=r.phase!=Race::Off;
            r.beep(660,.05f);
            std::fill_n(input.taps,256,false);
            return true;
        }
        const auto list=items(r);
        item=std::clamp(item,0,int(list.size())-1);
        const bool up=tap(input,VK_UP,GAMEPAD_BUTTON_UP),down=tap(input,VK_DOWN,GAMEPAD_BUTTON_DOWN),enter=tap(input,VK_RETURN,GAMEPAD_BUTTON_XBOX_A);
        const bool leave=esc || pause || tap(input,VK_BACK,GAMEPAD_BUTTON_XBOX_B);
        const int step=int(tap(input,VK_RIGHT,GAMEPAD_BUTTON_RIGHT))-int(tap(input,VK_LEFT,GAMEPAD_BUTTON_LEFT));
        const auto *hit=pointer.under();
        const bool look=pointer.moved || pointer.click;
        std::fill_n(input.taps,256,false);
        auto go=[&](Act a) {
            if(a==Controls) return;
            if(a==Settings) {inside=true; return;}
            if(a==Quit) {
                if(!sure) {sure=true; answer=0; return;}
                quitting=true; write();
                return;
            }
            stop();
            r.paused=false;
            if(act) act(a);
        };
        if(sure) {
            // Leave or stay.
            if(step || up || down) answer=1-answer;
            const int over=hit && hit->id==touchAnswer?hit->value:-1;
            if(over>=0 && look) answer=over;
            if(leave || (enter && answer==1) || (pointer.click && over==1)) sure=false;
            else if(enter || (pointer.click && over==0)) go(Quit);
            r.beep(990,up||down||step?.04f:0.f);
            return true;
        }
        if(hit && look && hit->id>=touchItem && hit->id<touchItem+int(list.size())) {item=hit->id-touchItem; inside=false;}
        if(hit && look && hit->id>=touchRow && hit->id<touchRow+int(settings.size())) {
            row=hit->id-touchRow; inside=true;
            for(int k=0;k<int(list.size());k++) if(list[k]==Settings) item=k;
        }
        const Act now=list[item];
        if(inside) {
            const int n=int(settings.size());
            if(up) row=(row+n-1)%n;
            if(down) row=(row+1)%n;
            auto &s=settings[row];
            const int most=int(s.options.size());
            const bool mine=hit && hit->id==touchRow+row;
            int want=s.get();
            if(step) want=s.slider?std::clamp(want+step,0,most-1):(want+step+most)%most;
            else if(enter && !s.slider) want=(want+1)%most;
            else if(mine && hit->value>=0 && pointer.click) want=hit->value;
            else if(mine && s.slider && pointer.down && hit->value==-2) want=int(std::clamp((pointer.x-hit->x-14)/(hit->w-28),0.f,1.f)*(most-1)+.5f);
            if(want!=s.get()) {s.set(want); r.beep(990,.04f);}
            if(up || down) r.beep(990,.03f);
            if(leave) {inside=false; write();}
            return true;
        }
        if(up || down) {
            item=(item+int(list.size())+(down?1:-1))%int(list.size());
            r.beep(990,.03f);
        }
        if(now==Settings && step>0) {inside=true; return true;}
        if(now!=Settings && step) sheet=(sheet+3+step)%3;
        if(hit && pointer.click && hit->id==touchSheet) {
            sheet=hit->value;
            return true;
        }
        const bool pressed=hit && pointer.click && hit->id==touchItem+item;
        if(leave) {stop(); r.paused=false; return true;}
        if(enter || pressed) go(now);
        return open || show>0;
    }
    // Presses last one frame.
    void settle() {pointer.moved=pointer.click=false;}

    struct Use { std::vector<const char*> keys; const char *what; int group; };
    // First what a hand does all the time, then the views, then the rest.
    static const std::vector<Use> &driving() {
        static const std::vector<Use> list={
            {{"W","UP"},"Throttle",0},{{"S","DOWN"},"Brake and reverse",0},{{"A","D"},"Steer",0},{{"LEFT","RIGHT"},"Steer",0},{{"SPACE"},"Drift, with the arrows",0},{{"R"},"Back to the track",0},
            {{"C"},"Next camera",1},{{"V"},"Look back",1},{{"L"},"Racing line",1},{{"T"},"Weather and time of day",1},{{"H"},"Headlights",1},{{"F1"},"Hide the display",1},
            {{"ESC","P"},"Pause and this page",2},{{"M"},"Sound on or off",2},{{"ENTER"},"Confirm",2},{{"ALT","ENTER"},"Full screen",2}};
        return list;
    }
    static const std::vector<Use> &touring() {
        static const std::vector<Use> list={
            {{"W","A","S","D"},"Fly",0},{{"Q","E"},"Down and up",0},{{"SHIFT"},"Faster",0},{{"R"},"Guided tour",0},{{"HOME"},"View from above",0},{{"mouse"},"Drag to look, wheel for speed",0},
            {{"T"},"Weather and time of day",1},{{"Y"},"Change it by itself",1},{{"B"},"Motion blur",1},{{"G"},"Colour grading",1},{{"F5","F6"},"Clouds, exposure",1},
            {{"ENTER"},"Race",2},{{"ESC"},"This page",2},{{"F1"},"Hide the text",2},{{"F2","F3"},"Mesh, height map",2},{{"F7","F9","F10"},"Plants, grass, trees",2},{{"F8","F4","F11"},"Lake, shore, north",2}};
        return list;
    }
    static const std::vector<Use> &pad() {
        static const std::vector<Use> list={
            {{"button.LS"},"Steer",0},{{"button.RT"},"Throttle",0},{{"button.LT"},"Brake",0},{{"button.RB"},"Drift",0},{{"button.X"},"Back to the track",0},
            {{"button.Y"},"Next camera",1},{{"button.LB"},"Look back",1},
            {{"button.START"},"Pause and this page",2},{{"button.A"},"Confirm",2},{{"button.B"},"Back",2}};
        return list;
    }
    // The mouse is a picture of its own and not on the keyboard.
    static bool art(const std::string &name) {return name!="mouse";}
    static Color tone(int group) {return group==0?mint:group==1?amber:sky;}
    static int code(const std::string &name) {
        if(name.size()==1) return name[0];
        static const std::map<std::string,int> list={{"UP",VK_UP},{"DOWN",VK_DOWN},{"LEFT",VK_LEFT},{"RIGHT",VK_RIGHT},{"SPACE",VK_SPACE},{"SHIFT",VK_SHIFT},{"HOME",VK_HOME},{"ENTER",VK_RETURN},{"ALT",VK_MENU},{"ESC",VK_ESCAPE}};
        if(auto it=list.find(name);it!=list.end()) return it->second;
        return name[0]=='F'?VK_F1-1+std::stoi(name.substr(1)):0;
    }
    void controls(const Brush &q,float x,float w,const runtime::Input &input) const {
        static constexpr const char *tabs[]={"DRIVING","TOUR","GAMEPAD"};
        float t=x;
        for(int k=0;k<3;k++) {
            const bool on=k==sheet;
            const float wide=q.width(tabs[k],21,.1f,2);
            q.text(t,128,21,tabs[k],on?white:dim,Brush::Left,on?.2f:.04f,2);
            if(on) q.rule(t,162,wide,3,mint);
            q.touch(t-14,112,wide+28,62,touchSheet,k);
            t+=wide+52;
        }
        q.key("LEFT",x+w-66,130,24,Brush::faded(white,.8f)); q.key("RIGHT",x+w-36,130,24,Brush::faded(white,.8f));
        const auto &list=sheet==0?driving():sheet==1?touring():pad();
        if(sheet<2) {
            const auto &board=q.art.at("keyboard");
            const float z=w/board.w,y=206;
            q.part(board,x,y,board.w*z,board.h*z,Brush::faded(white,.85f));
            for(auto &use:list) for(auto *name:use.keys) if(art(name)) {
                const auto &spot=q.art.at(std::string("at.")+name),&cap=q.art.at(std::string("key.")+name);
                const int c=code(name);
                // A key that is held goes down and lights up.
                const bool held=c>0 && c<256 && input.keys[c];
                const float px=x+spot.x*z,py=y+spot.y*z+(held?3:0);
                q.picture("glow",px-34,py-34,spot.w*z+68,spot.h*z+68,Brush::faded(tone(use.group),held?.8f:.22f));
                q.part(cap,px,py,spot.w*z,spot.h*z,held?white:tone(use.group));
            }
        } else {
            const auto &board=q.art.at("gamepad");
            const float z=.5f,px=x+(w-board.w*z)/2,py=170;
            q.part(board,px,py,board.w*z,board.h*z,white);
            for(auto &use:list) {
                const std::string name=std::string(use.keys[0]).substr(7);
                const auto &spot=q.art.at("pad."+name);
                const float high=name=="LS"?34.f:name=="START"?24.f:name.size()==1?34.f:30.f,wide=q.art.at(use.keys[0]).w/2*high/36-Canvas::edge*high/36;
                const float mx=px+spot.x*z,my=py+spot.y*z;
                q.picture("glow",mx-60,my-60,120,120,Brush::faded(tone(use.group),.28f));
                q.key(use.keys[0],mx-wide/2,my-high/2,high,tone(use.group));
            }
        }
        static constexpr const char *heads[3][3]={{"DRIVE","VIEW","GAME"},{"MOVE","LIGHT","SHOW"},{"DRIVE","VIEW","GAME"}};
        for(int g=0;g<3;g++) {
            const float left=x+g*(w/3);
            float y=sheet<2?666.f:640.f;
            q.text(left,y,16,heads[sheet][g],tone(g),Brush::Left,.16f,3);
            q.picture("fade",left,y+26,w/3-40,2,Brush::faded(tone(g),.7f));
            y+=46;
            for(auto &use:list) if(use.group==g) {
                float k=left;
                for(auto *name:use.keys) {
                    if(art(name)) k+=q.key(name,k,y,30,tone(g))+5;
                    else {q.picture(name,k,y-4,27,39,tone(g)); k+=32;}
                }
                q.text(std::max(k+10,left+112),y+5,19,use.what,white);
                y+=sheet<2?43.f:46.f;
            }
        }
    }
    void rows(const Brush &q,float x,float w) const {
        q.text(x,128,21,"SETTINGS",white,Brush::Left,.2f,2);
        q.rule(x,162,q.width("SETTINGS",21,.2f,2),3,mint);
        float y=206;
        const float pitch=std::min(70.f,710.f/settings.size());
        for(int k=0;k<int(settings.size());k++) {
            const auto &s=settings[k];
            const bool on=inside && k==row;
            if(on) {
                q.picture("fade",x-20,y-13,w+20,pitch-8,Brush::faded(mint,.20f));
                q.rule(x-20,y-13,4,pitch-8,mint);
            }
            q.touch(x-20,y-13,w+40,pitch-8,touchRow+k,-1);
            q.icon(s.icon,x,y,36,on?mint:white);
            q.text(x+58,y+7,20,s.name,on?white:Brush::faded(white,.85f),Brush::Left,on?.16f:.06f,1);
            const float left=x+330;
            if(s.slider) {
                const int most=int(s.options.size())-1,v=s.get();
                const float long_=400,t=float(v)/most;
                q.rule(left,y+16,long_,4,Brush::faded(white,.25f));
                q.rule(left,y+16,long_*t,4,on?mint:white);
                q.picture("dot",left+long_*t-11,y+7,22,22,on?mint:white);
                q.text(left+long_+34,y+7,20,s.options[v],on?mint:white,Brush::Left,.1f);
                q.touch(left-14,y-8,long_+28,52,touchRow+k,-2);
            } else q.choice(left,y+5,20,s.options,s.get(),on,touchRow+k);
            y+=pitch;
        }
        const auto &s=settings[row];
        if(inside) q.text(x,y+18,19,s.about,dim);
        // The licence of the engine recording asks for its author. All other sounds are in the public domain.
        q.text(x,Brush::H-66,15,"Engine sound recorded by EvanBoyerman, freesound.org/s/754775, CC BY 4.0, cut and evened out",dim);
    }
    void leaving(const Brush &q,float x) const {
        q.icon("quit",x,330,96,mint);
        q.text(x-2,452,54,"Leave the game?",white,Brush::Left,.12f);
        q.text(x,526,21,"Best laps and settings are kept.",dim);
        static constexpr const char *names[]={"QUIT GAME","STAY"};
        for(int k=0;k<2;k++) {
            const float left=x+k*290.f;
            const bool on=answer==k;
            if(on) q.picture("glow",left-60,560,390,150,Brush::faded(mint,.3f));
            q.round(on?"pill":"frame",left,600,266,62,on?mint:Brush::faded(white,.6f),13);
            q.text(left+133,618,24,names[k],on?Canvas::ink:white,Brush::Middle,.22f,1,on?0.f:.7f);
            q.touch(left,600,266,62,touchAnswer,k);
        }
    }
    void draw(const Brush &b,const Race &r,const runtime::Input &input) const {
        if(show<=.01f || (!open && show<=0)) return;
        const float t=ramp(0,1,show);
        b.veil(nullptr,0,0,b.W,Brush::H,.60f,t);
        Brush q=b;
        q.alpha=b.alpha*t;
        const float x=96,slide=-30*(1-t);
        const char *head=r.phase==Race::Off || r.phase==Race::Menu?Map::now().name:r.phase==Race::Done?"Finished":"Paused";
        q.text(x+slide,104,18,Map::now().head,mint,Brush::Left,.10f,5);
        q.text(x-3+slide,128,72,head,white,Brush::Left,.08f);
        q.picture("ribbon",x+slide,222,300,20,Brush::faded(white,.75f));
        const auto list=items(r);
        float y=300;
        for(int k=0;k<int(list.size());k++) {
            const bool on=k==item;
            if(on) {
                q.picture("fade",x-24+slide,y-13,400,60,Brush::faded(mint,inside?.12f:.26f));
                q.rule(x-24+slide,y-13,4,60,mint);
            }
            q.icon(icon(list[k]),x+slide,y-1,36,on?mint:white);
            q.text(x+58+slide,y+4,25,title(list[k],r),on?white:Brush::faded(white,.80f),Brush::Left,on?.2f:.05f,1);
            q.touch(x-24,y-13,390,60,touchItem+k);
            y+=70;
        }
        const float left=540,wide=b.W-left-96;
        if(sure) leaving(q,left);
        else if(list[std::min(item,int(list.size())-1)]==Settings) rows(q,left,wide);
        else controls(q,left,wide,input);
        float h=x;
        h=q.hint(h,1010,{"UP","DOWN"},"SELECT");
        h=q.hint(h,1010,{"ENTER"},"CONFIRM");
        q.hint(h,1010,{"ESC"},inside || sure?"BACK":r.phase==Race::Off?"BACK TO TOUR":"RESUME");
    }
};
}
