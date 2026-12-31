#pragma once
#include "Boats.h"
#include "Race.h"
#include <functional>

namespace alpine {
// "film" records Build/film.mp4: one real race of a lap, driven by the computer, with every camera, all weather and a few views of the land.
// Every picture stands for exactly one sixtieth of a second however long it takes to draw, and the mixer plays the same sixtieth to it.
// "film draft" takes ten pictures a second, to look at the cuts. Needs ffmpeg on the PATH.
struct Film {
    using P=DirectX::XMFLOAT3;
    static constexpr int width=1920,height=1080,ring=3;
    // The start lamps go out this long after the race has begun, and the race begins after a look at the place.
    static constexpr float opening=10,lamps=8.3f,go=opening+lamps,dip=.36f;
    // World: from a to b in metres. Road: metres along the lap, to the side and up, looking away from the road's heading by at.x and up by at.y.
    // Boat: along, up and across from the excursion boat.
    enum Kind { Car,World,Road,Boat };
    struct Shot { float from; const char *mood; Kind kind; int view; P eye[2],at[2]; float fov,clock; };
    std::vector<Shot> shots;
    bool on=false,rolling=false,draft=false;
    int fps=60,settle=0,index=-1;
    float now=0,over=-1;
    std::function<void(const std::string&)> weather;
    std::function<void(float)> trains;

    static Shot car(float from,const char *mood,int view) {return {from,mood,Car,view,{},{},0,-1};}
    void create(bool rough) {
        on=true; draft=rough; fps=rough?10:60;
        constexpr float g=go;
        shots={
            {0,"day",World,0,{{40,3.5f,-330},{95,52,-210}},{{230,70,900},{230,120,900}},56,-1},
            {5,"day",Road,0,{{205,4.6f,4.2f},{262,4.4f,2.6f}},{{-.42f,.05f,0},{-.36f,.05f,0}},58,-1},
            car(opening,"day",Race::Chase), car(g+8,"day",Race::Far_), car(g+14,"day",Race::Helmet), car(g+20,"day",Race::Trackside),
            car(g+27,"mist",Race::Chase), car(g+34,"mist",Race::Roll),
            {g+40.5f,"mist",Boat,0,{{-22,3.6f,-25},{12,3.0f,-23}},{{2,1.6f,0},{4,1.4f,0}},46,-1},
            {g+45.5f,"mist",World,0,{{-1812,105,-322},{-1801,112,-300}},{{-1986,125,-354},{-1986,125,-350}},50,11.5f},
            car(g+50,"golden",Race::Far_), car(g+57,"golden",Race::Helmet),
            {g+63.5f,"golden",World,0,{{-520,330,-1720},{-380,300,-1590}},{{120,40,0},{180,40,0}},56,-1},
            {g+68.5f,"golden",World,0,{{2049.5f,352,-380.4f},{2056,354,-388}},{{2118,349,-341.7f},{2118,349,-341.7f}},50,66},
            car(g+73,"storm",Race::Chase), car(g+81,"storm",Race::Trackside),
            {g+87,"storm",World,0,{{-416,10.6f,-1124},{-411,11.4f,-1131}},{{-382,8.5f,-1190},{-378,8.5f,-1190}},54,-1},
            {g+92,"storm",Road,0,{{8918,-1,2.3f},{8940,0,2.0f}},{{.40f,.02f,0},{.62f,.02f,0}},52,-1},
            car(g+97,"dusk",Race::Roll), car(g+104,"dusk",Race::Far_),
            {g+110,"dusk",World,0,{{632,90,-1172},{648,84,-1196}},{{684,60,-1272},{684,60,-1272}},50,-1},
            {g+115,"dusk",World,0,{{1166,4.4f,657},{1172,3.6f,666}},{{1192,3.4f,695},{1192,3.4f,695}},52,-1},
            car(g+120,"night",Race::Chase), car(g+128,"night",-1), car(g+131,"night",Race::Helmet),
            {g+137,"night",World,0,{{60,7,-300},{105,30,-215}},{{240,60,900},{240,80,900}},52,-1},
            car(g+141,"night",Race::Chase)};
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
    }
    // Moves the film on by one picture. Gives the time that passes for everything that moves by itself, and for the race.
    std::pair<float,float> step(Race &race,const Boats &boats,runtime::Input &input) {
        if(!rolling) return {0,0};
        // After a cut the picture settles: detail streams in, and light and edges find their level. Nobody sees that.
        if(settle>0) {settle--; return {0,0};}
        const float dt=1.f/fps;
        if(index>=0) now+=dt;
        int k=index;
        while(k+1<int(shots.size()) && shots[k+1].from<=now+1e-4f) k++;
        if(over<0 && race.phase==Race::Done) over=now;
        if(over>=0 && now>=over+result && last.from==0) {last.from=over+result; shots.push_back(last); k=int(shots.size())-1;}
        if(k!=index) {
            const bool change=index<0 || std::string(shots[k].mood)!=shots[index].mood;
            index=k;
            if(change) weather(shots[k].mood);
            if(shots[k].clock>=0) trains(shots[k].clock);
            settle=draft?24:change?110:60;
            frame(race,boats,input);
            return {0,0};
        }
        frame(race,boats,input);
        return {dt,now>opening?dt:0};
    }
    void frame(Race &race,const Boats &boats,runtime::Input &input) {
        const auto &s=shots[index];
        race.shown=s.kind==Car?0:2;
        race.outside.fov=0;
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
        if(s.kind==Boat) {
            const auto p=boats.place(),d=boats.heading();
            auto beside=[&](P o) {return P{p.x+d.x*o.x-d.z*o.z,o.y,p.z+d.z*o.x+d.x*o.z};};
            eye=beside(eye); at=beside(at);
        }
        race.outside={eye,at,s.fov};
    }
    // Weather changes behind a short dip to black. 1 is the full picture.
    float light() const {
        float open=1;
        for(size_t k=0;k<shots.size();k++) if(k==0 || std::string(shots[k].mood)!=shots[k-1].mood) open=std::min(open,fabsf(now-shots[k].from)/dip);
        if(over>=0) open=std::min(open,std::max(0.f,over+end-now)/(2*dip));
        return open;
    }
    bool taking() const {return rolling && settle==0 && index>=0;}
    bool done() const {return over>=0 && now>=over+end;}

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
        encoder=run("ffmpeg -y -hide_banner -loglevel warning -f rawvideo -pix_fmt rgba -s 1920x1080 -r "+std::to_string(fps)+" -i - "
            "-vf scale=out_color_matrix=bt709:out_range=tv,format=yuv420p -c:v h264_nvenc -preset p6 -tune hq -rc vbr -b:v 14M -maxrate 36M -bufsize 56M "
            "-color_primaries bt709 -color_trc bt709 -colorspace bt709 film-picture.mp4",in);
        CloseHandle(in);
    }
    // Waits for the pictures on their way and joins them with the sound.
    void finish(Race &race,std::ostream &log) {
        wi::graphics::GetDevice()->WaitForGPU();
        while(given<taken) give();
        CloseHandle(pipe); pipe=nullptr;
        WaitForSingleObject(encoder,120000); CloseHandle(encoder);
        race.sound.save("film-sound.wav");
        const char *name=draft?"film-draft.mp4":"film.mp4";
        HANDLE last_=run(std::string("ffmpeg -y -hide_banner -loglevel warning -i film-picture.mp4 -i film-sound.wav -af afade=t=out:st=")+std::to_string(std::max(0.f,float(taken)/fps-2*dip))+":d=0.72 -c:v copy -c:a aac -b:a 256k -shortest -movflags +faststart "+name,nullptr);
        WaitForSingleObject(last_,120000);
        DWORD code=1;
        GetExitCodeProcess(last_,&code);
        CloseHandle(last_);
        if(!code) DeleteFileA("film-picture.mp4");
        DeleteFileA(race.records.c_str());
        log<<name<<" "<<taken<<" pictures, "<<float(taken)/fps<<" s, "<<(code?"FAILED":"written")<<std::endl;
        on=rolling=false;
    }
};
}
