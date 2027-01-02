#pragma once
#include "Boats.h"
#include "Race.h"
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

namespace alpine {
// "film" records Build/film.mp4: one real race of a lap, driven by the computer, with every camera, all weather and a few views of the land.
// Every picture stands for exactly one sixtieth of a second however long it takes to draw, and the mixer plays the same sixtieth to it.
// "film draft" takes ten pictures a second, to look at the cuts. Needs ffmpeg on the PATH.
// "film patch" takes only the shots numbered in Build/film-shots.txt and runs through the rest without a picture, for a repair of an earlier film.
// The race is the same every time. The pictures go to film-patch.mp4 one shot after the other, the sound of the whole film to film-sound.wav,
// and film-cuts.txt says where everything belongs. film-cars.txt holds the place of every car, for finding a spot where they pass.
// "film cover" takes the single pictures listed in Build/cover.txt from the same race, without anything written on them, as cover-01.png and so on.
// A line holds the race clock in seconds, the mood, the camera and where it looks, each in metres to the right of the car, above the road and ahead,
// then the field of view and, if the train and the cable car matter, their clock.
struct Film {
    using P=DirectX::XMFLOAT3;
    static constexpr int width=1920,height=1080,ring=3;
    // The start lamps go out this long after the race has begun, and the race begins after a look at the place.
    static constexpr float opening=30,lamps=8.3f,go=opening+lamps,dip=.36f;
    // World: from a to b in metres. Road: metres along the lap, to the side and up, looking away from the road's heading by at.x and up by at.y.
    // Boat: along, up and across from the excursion boat.
    // Pass: a tripod in metres along the lap, to the side and up, with the race going by. at[1] is what stands behind it, in the same terms.
    // at[0] says how much the camera follows the car from 0 to 1, how many metres ahead of it, and how far above.
    // Fly: from the air, eye in metres ahead of the car, to the side of the road and up.
    enum Kind { Car,World,Road,Boat,Pass,Fly };
    struct Shot { float from; const char *mood; Kind kind; int view; P eye[2],at[2]; float fov,clock; };
    std::vector<Shot> shots;
    bool on=false,rolling=false,draft=false;
    int fps=60,settle=0,index=-1,frames=0;
    float now=0,over=-1;
    // Shots to take in a patch. An empty list with patch set only runs the race.
    bool patch=false;
    std::set<int> wanted;
    // A line of film-shots.txt is the number of a shot, alone or with eye, eye, at, at, field of view and clock to try instead.
    struct Try { int shot=0; std::vector<float> values; };
    std::vector<Try> trials;
    std::ofstream cuts,cars;
    struct Photo { float clock=0; std::string mood; P eye{},at{}; float fov=40,trains=-1; bool tied=false; };
    bool cover=false,posed=false,due=false;
    std::vector<Photo> photos;
    static constexpr int run_up=12;
    std::function<void(const std::string&)> weather;
    std::function<void(float)> trains;

    static Shot car(float from,const char *mood,int view) {return {from,mood,Car,view,{},{},0,-1};}
    void create(bool rough,bool some) {
        on=true; draft=rough; fps=rough?10:60; patch=some;
        if(cover) {
            std::ifstream in("cover.txt");
            for(std::string line;std::getline(in,line);) {
                std::istringstream words(line);
                Photo p;
                if(!(words>>p.clock>>p.mood>>p.eye.x>>p.eye.y>>p.eye.z>>p.at.x>>p.at.y>>p.at.z>>p.fov)) continue;
                // A last word "tied" lets the camera lean with the car.
                if(!(words>>p.trains)) p.trains=-1;
                else if(std::string word;words>>word) p.tied=word=="tied";
                photos.push_back(p);
            }
            if(photos.empty()) throw std::runtime_error("cover.txt is missing or empty");
            std::stable_sort(photos.begin(),photos.end(),[](const Photo &a,const Photo &b) {return a.clock<b.clock;});
            return;
        }
        if(patch) {
            std::ifstream in("film-shots.txt");
            for(std::string line;std::getline(in,line);) {
                std::istringstream words(line);
                Try t;
                if(!(words>>t.shot)) continue;
                wanted.insert(t.shot);
                for(float v;words>>v;) t.values.push_back(v);
                if(t.values.size()==14) trials.push_back(t);
            }
        }
        constexpr float g=go;
        shots={
            // The place before the race.
            {0,"mist",Boat,0,{{-22,3.6f,-25},{12,3.0f,-23}},{{2,1.6f,0},{4,1.4f,0}},46,-1},
            {5,"mist",World,0,{{-1812,105,-322},{-1801,112,-300}},{{-1986,125,-354},{-1986,125,-350}},50,11.5f},
            {10,"day",World,0,{{40,3.5f,-330},{95,52,-210}},{{230,70,900},{230,120,900}},56,-1},
            {15,"day",World,0,{{2000,338,-405},{2006,341,-409}},{{2098,334,-345},{2100,336,-345}},48,66.4f},
            {20,"day",World,0,{{632,90,-1172},{648,84,-1196}},{{684,60,-1272},{684,60,-1272}},50,-1},
            {25,"day",Road,0,{{205,4.6f,4.2f},{262,4.4f,2.6f}},{{-.42f,.05f,0},{-.36f,.05f,0}},58,-1},
            car(opening,"day",Race::Chase), car(g+8,"day",Race::Far_), car(g+14,"day",Race::Helmet), car(g+20,"day",Race::Trackside),
            car(g+27,"mist",Race::Chase), car(g+34,"mist",Race::Roll),
            {g+40.5f,"mist",Fly,0,{{45,-52,26},{10,-46,22}},{{1,0,1},{}},50,-1},
            {g+45.5f,"mist",Pass,0,{{3010,50,20},{2994,58,22}},{{.8f,0,2},{2970,-80,-20}},50,-1},
            car(g+50,"golden",Race::Far_), car(g+57,"golden",Race::Helmet),
            {g+63.5f,"golden",Pass,0,{{4207,-28,18},{4200,-28,19}},{{.8f,0,2},{4075,0,3}},44,-1},
            {g+68.5f,"golden",Pass,0,{{4531,-32,20},{4527,-33,20.5f}},{{.75f,0,3},{4495,9.6f,2}},46,-1},
            car(g+73,"storm",Race::Chase), car(g+81,"storm",Race::Trackside),
            {g+87,"storm",Fly,0,{{-25,-50,15},{30,-46,12}},{{1,5,8},{}},54,-1},
            {g+92,"storm",Pass,0,{{6450,-42,17},{6458,-42,18}},{{.8f,0,1},{6400,60,-10}},48,-1},
            car(g+97,"dusk",Race::Roll), car(g+104,"dusk",Race::Far_),
            {g+110,"dusk",Fly,0,{{38,-46,16},{14,-42,13}},{{1,0,11},{}},60,11.5f},
            {g+115,"dusk",Pass,0,{{7785,-26,11},{7780,-26,11}},{{.75f,0,1.5f},{7735,10,2}},46,-1},
            car(g+120,"night",Race::Chase), car(g+128,"night",-1), car(g+131,"night",Race::Helmet),
            {g+137,"night",Fly,0,{{-34,16,13},{-26,14,10}},{{1,30,1},{}},54,-1},
            car(g+141,"night",Race::Chase)};
        for(auto &t:trials) if(size_t(t.shot)<shots.size()) {
            auto &s=shots[t.shot];
            auto p=[&](int k) {return P{t.values[k],t.values[k+1],t.values[k+2]};};
            s.eye[0]=p(0); s.eye[1]=p(3); s.at[0]=p(6); s.at[1]=p(9); s.fov=t.values[12]; s.clock=t.values[13];
        }
        last={0,"night",Road,0,{{205,4.6f,5.2f},{246,4.4f,3.0f}},{{-.42f,.05f,0},{-.36f,.05f,0}},58,-1};
    }
    // Shown after the result.
    Shot last{};
    static constexpr float result=11,end=result+5.5f;

    // Loading leaves more than a gigabyte behind that nothing reads again.
    static void rest() {SetProcessWorkingSetSize(GetCurrentProcess(),SIZE_T(-1),SIZE_T(-1));}
    void start(Race &race,wi::scene::Scene &s) {
        race.automatic=true; race.muted=false; race.mode=Race::Duel; race.laps=0; race.records="records-test.bin";
        race.begin(s);
        race.lightsOut=lamps;
        race.quiet=.5f;
        race.sound.manual();
        launch();
        rolling=true;
        if(cover) {cars.open("cover-cars.txt"); index=0; race.quiet=0; return;}
        cuts.open("film-cuts.txt"); cars.open("film-cars.txt");
    }
    // Runs the race up to shortly before a picture, lets the view settle, and drives the last frames so that wheels and road have their speed.
    std::pair<float,float> pose(Race &race) {
        if(due) {due=false; posed=false; index++;}
        if(done()) return {0,0};
        const auto &p=photos[index];
        race.shown=2; race.guide=false; race.outside.fov=0;
        if(!posed && frames>=int((lamps+p.clock)*fps+.5f)-run_up) {
            if(p.trains>=0) trains(p.trains);
            const bool change=index==0 || photos[index-1].mood!=p.mood;
            if(change) weather(p.mood);
            race.still={p.eye,p.at,p.fov,p.tied};
            posed=true; settle=change?140:60; left=run_up;
            return {0,0};
        }
        frames++;
        if(posed && --left==0) {
            due=true;
            // How the wheels stand and the body leans, to find moments in which the car looks the same.
            const auto car=Garage::pose(race.me().car);
            cars<<index+1<<' '<<p.clock<<" steer "<<car.angle<<" pitch "<<car.pitch<<" roll "<<car.roll<<" heave "<<car.heave<<" road "<<car.roadPitch<<' '<<car.roadRoll<<std::endl;
        }
        return {1.f/fps,1.f/fps};
    }
    int left=0;
    bool shown() const {return !patch || wanted.count(index);}
    // True while the film runs through a shot that nobody asked for.
    bool hurry() const {return rolling && !done() && (cover?!posed:index<0 || !shown());}
    // Moves the film on by one picture. Gives the time that passes for everything that moves by itself, and for the race.
    std::pair<float,float> step(Race &race,const Boats &boats,runtime::Input &input) {
        if(!rolling) return {0,0};
        // After a cut the picture settles: detail streams in, and light and edges find their level. Nobody sees that.
        if(settle>0) {settle--; return {0,0};}
        if(cover) return pose(race);
        const float dt=1.f/fps;
        if(index>=0) now=float(++frames)/fps;
        int k=index;
        while(k+1<int(shots.size()) && shots[k+1].from<=now+1e-4f) k++;
        if(over<0 && race.phase==Race::Done) over=now;
        if(over>=0 && now>=over+result && last.from==0) {last.from=over+result; shots.push_back(last); k=int(shots.size())-1;}
        if(k!=index) {
            const bool change=index<0 || patch || std::string(shots[k].mood)!=shots[index].mood;
            index=k;
            if(shots[k].clock>=0) trains(shots[k].clock);
            if(shown()) {
                if(change) weather(shots[k].mood);
                settle=draft?24:change?110:60;
            }
            cuts<<k<<' '<<frames<<' '<<(shown()?taken:-1)<<std::endl;
            frame(race,boats,input);
            return {0,0};
        }
        frame(race,boats,input);
        return {dt,now>opening?dt:0};
    }
    void frame(Race &race,const Boats &boats,runtime::Input &input) {
        const auto &s=shots[index];
        race.shown=s.kind==Car || s.kind>=Pass?0:2;
        race.outside.fov=0;
        race.near_=s.kind>=Pass;
        // The arrows of the racing line are for the driver.
        race.guide=s.kind==Car;
        if(now<opening) race.quiet=.25f+.25f*now/opening;
        if(frames%(fps/5)==0) {
            cars<<now<<' '<<race.clock;
            for(auto &d:race.field) cars<<' '<<d.car.at.s<<' '<<d.car.at.side;
            cars<<'\n';
        }
        input.keys['V']=s.kind==Car && s.view<0;
        if(s.kind==Car) {race.view=Race::View(std::max(s.view,0)); return;}
        const float until=index+1<int(shots.size())?shots[index+1].from:over>=0?over+end:s.from+5;
        const float u=std::clamp((now-s.from)/std::max(until-s.from,.1f),0.f,1.f);
        auto mix=[u](P a,P b) {return P{a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u};};
        P eye=mix(s.eye[0],s.eye[1]),at=mix(s.at[0],s.at[1]);
        if(s.kind==Road) {
            const float way=race.track.heading(eye.x)+at.x,tall=at.y;
            eye=race.track.place(eye.x,eye.y,eye.z);
            at={eye.x+50*sinf(way),eye.y+50*tanf(tall),eye.z+50*cosf(way)};
        }
        if(s.kind>=Pass) {
            const auto &c=race.me().car;
            if(s.kind==Fly) eye.x+=c.at.s;
            eye=race.track.place(eye.x,eye.y,eye.z);
            // Close to the camera the car is fast. It turns with the car then, or it would lose it.
            const float w=std::clamp((95-hypotf(float(c.x)-eye.x,float(c.z)-eye.z))/60,0.f,1.f);
            const float follow=s.kind==Fly?1:s.at[0].x+(1-s.at[0].x)*w*w*(3-2*w);
            const P far_=race.track.place(s.at[1].x,s.at[1].y,s.at[1].z),me=race.track.place(c.at.s+s.at[0].y,c.at.side,s.at[0].z);
            at={far_.x+(me.x-far_.x)*follow,far_.y+(me.y-far_.y)*follow,far_.z+(me.z-far_.z)*follow};
        }
        if(s.kind==Boat) {
            const auto p=boats.place(),d=boats.heading();
            auto beside=[&](P o) {return P{p.x+d.x*o.x-d.z*o.z,o.y,p.z+d.z*o.x+d.x*o.z};};
            eye=beside(eye); at=beside(at);
        }
        race.outside={eye,at,s.fov};
    }
    // Weather changes behind a short dip to black. 1 is the full picture.
    float light() const {
        if(cover) return 1;
        float open=1;
        for(size_t k=0;k<shots.size();k++) if(k==0 || std::string(shots[k].mood)!=shots[k-1].mood) open=std::min(open,fabsf(now-shots[k].from)/dip);
        if(over>=0) open=std::min(open,std::max(0.f,over+end-now)/(2*dip));
        return open;
    }
    bool taking() const {return cover?due:rolling && settle==0 && index>=0 && shown();}
    bool done() const {return cover?index>=int(photos.size()):over>=0 && now>=over+end;}

    // The picture with everything that is written on it, copied to where the processor can read it two frames later.
    wi::graphics::Texture target,copies[ring];
    int taken=0,given=0;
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
        const auto &m=c.mapped_subresources[0];
        rows.resize(size_t(width)*4*height);
        for(int y=0;y<height;y++) std::memcpy(&rows[size_t(y)*width*4],(const uint8_t*)m.data_ptr+size_t(y)*m.row_pitch,size_t(width)*4);
        DWORD n=0;
        for(size_t at=0;at<rows.size();at+=n) if(!WriteFile(pipe,&rows[at],DWORD(rows.size()-at),&n,nullptr) || !n) throw std::runtime_error("ffmpeg stopped, see film.log");
        given++;
    }
    std::vector<uint8_t> rows;
    HANDLE pipe=nullptr,encoder=nullptr;
    static HANDLE run(std::string line,HANDLE input) {
        SECURITY_ATTRIBUTES open{sizeof open,nullptr,TRUE};
        HANDLE log=CreateFileA("film.log",FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,&open,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        STARTUPINFOA how{sizeof how};
        how.dwFlags=STARTF_USESTDHANDLES; how.hStdInput=input; how.hStdOutput=how.hStdError=log;
        PROCESS_INFORMATION p{};
        const BOOL fine=CreateProcessA(nullptr,line.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&how,&p);
        CloseHandle(log);
        if(!fine) throw std::runtime_error("Cannot start ffmpeg. It must be on the PATH");
        CloseHandle(p.hThread);
        return p.hProcess;
    }
    void launch() {
        DeleteFileA("film.log");
        SECURITY_ATTRIBUTES open{sizeof open,nullptr,TRUE};
        HANDLE in=nullptr;
        if(!CreatePipe(&in,&pipe,&open,1<<24)) throw std::runtime_error("No pipe for the film");
        SetHandleInformation(pipe,HANDLE_FLAG_INHERIT,0);
        if(cover) {
            encoder=run("ffmpeg -y -hide_banner -loglevel warning -f rawvideo -pix_fmt rgba -s 1920x1080 -r 60 -i - -pix_fmt rgb24 -fps_mode passthrough cover-%02d.png",in);
            CloseHandle(in);
            return;
        }
        encoder=run("ffmpeg -y -hide_banner -loglevel warning -f rawvideo -pix_fmt rgba -s 1920x1080 -r "+std::to_string(fps)+" -i - "
            "-vf scale=out_color_matrix=bt709:out_range=tv,format=yuv420p -c:v h264_nvenc -preset p6 -tune hq -rc vbr -b:v "+(patch?"40M":"14M")+" -maxrate 60M -bufsize 90M "
            "-color_primaries bt709 -color_trc bt709 -colorspace bt709 "+(patch?"film-patch.mp4":"film-picture.mp4"),in);
        CloseHandle(in);
    }
    // Waits for the pictures on their way and joins them with the sound.
    void finish(Race &race,std::ostream &log) {
        wi::graphics::GetDevice()->WaitForGPU();
        while(given<taken) give();
        CloseHandle(pipe); pipe=nullptr;
        WaitForSingleObject(encoder,120000); CloseHandle(encoder);
        if(cover) {
            DeleteFileA(race.records.c_str());
            on=rolling=false;
            log<<"cover "<<taken<<" pictures"<<std::endl;
            return;
        }
        race.sound.save("film-sound.wav");
        cuts<<"end "<<frames<<' '<<taken<<std::endl;
        cars.close();
        DeleteFileA(race.records.c_str());
        on=rolling=false;
        if(patch) {log<<"film-patch.mp4 "<<taken<<" pictures of "<<frames<<std::endl; return;}
        const char *name=draft?"film-draft.mp4":"film.mp4";
        HANDLE last_=run(std::string("ffmpeg -y -hide_banner -loglevel warning -i film-picture.mp4 -i film-sound.wav -af afade=t=out:st=")+std::to_string(std::max(0.f,float(taken)/fps-2*dip))+":d=0.72 -c:v copy -c:a aac -b:a 256k -shortest -movflags +faststart "+name,nullptr);
        WaitForSingleObject(last_,120000);
        DWORD code=1;
        GetExitCodeProcess(last_,&code);
        CloseHandle(last_);
        if(!code) DeleteFileA("film-picture.mp4");
        log<<name<<" "<<taken<<" pictures, "<<float(taken)/fps<<" s, "<<(code?"FAILED":"written")<<std::endl;
    }
};
}
