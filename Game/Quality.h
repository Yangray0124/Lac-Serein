#pragma once
#include "WickedEngine.h"
#include "Map.h"
#include <Utility/meshoptimizer/meshoptimizer.h>
#include <Utility/dds.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <unordered_set>
#pragma comment(lib,"dxgi.lib")
// Windows calls a char small.
#undef small
// Part of the engine, see its Utility folder.
extern "C" {
unsigned char *stbi_load_from_memory(const unsigned char *data,int size,int *x,int *y,int *parts,int wanted);
int stbi_info_from_memory(const unsigned char *data,int size,int *x,int *y,int *parts);
void stbi_image_free(void *data);
}

namespace alpine {
// Runs job(i) for every i below n on all processor cores and comes back when all of them are done. Jobs must not depend on each other.
// The first failure is thrown again here, because one that leaves a worker thread would end the program without a message.
template<class Job> inline void each(size_t n,Job job) {
    std::exception_ptr failure;
    std::mutex lock;
    wi::jobsystem::context work;
    wi::jobsystem::Dispatch(work,uint32_t(n),1,[&](wi::jobsystem::JobArgs args) {
        try {job(size_t(args.jobIndex));}
        catch(...) {std::scoped_lock hold(lock); if(!failure) failure=std::current_exception();}
    });
    wi::jobsystem::Wait(work);
    if(failure) std::rethrow_exception(failure);
}
// How much of the picture is drawn. HIGH is the game as it is meant to look: all of its shares are one and nothing below touches it.
// MEDIUM and LOW are for weaker computers. They give up sharpness, shadows, grass and detail far away, never anything a car can hit.
struct Quality {
    enum Level { Low, Medium, High };
    struct Share {
        float lines;            // Height of the picture before it is enlarged to the screen. Zero keeps the size of the screen.
        int shadow;             // Width of one shadow map.
        bool lake,corners;      // The lake mirrors the scene. Corners and the ground under things are darker.
        float turf,turfNear;    // Blades of grass, which are wider in return. turfNear is for the first metres.
        float bush,bough;       // Sprays of a shrub. Below one the last fifth of the boughs stays away.
        float swap,grove;       // Distance up to which trees are models, and the width of the groves that are one mesh further away.
        float coarse,land;      // Levels of detail that everything and the ground are moved by.
        float reach;            // How far small things are seen.
        float boulder;          // The same for boulders. Cars leave out their finest levels in LOW, see Game/Car.h.
        float ridge,lean;       // Largest error in metres of the mountains around the map, and what the direction of a slope counts.
        int picture;            // Largest width of a texture.
    };
    static constexpr Share shares[]={
        {720,1024,false,false,.24f,.42f,.55f,.8f,.42f,144,2.1f,1.5f,.6f,2.6f,14,.15f,1024},
        {720,1152,true,true,.66f,.82f,.72f,.8f,1,72,0,0,1,.8f,8,.3f,1<<20},
        {0,1536,true,true,1,1,1,1,1,72,0,0,1,0,0,0,1<<20}};
    // built is what the scene was made for at the start. level can change while the game runs.
    static inline Level level=High,built=High,fitting=High;
    static inline int chosen=0;     // 0 is automatic, then one more than the level.
    static const Share &now() {return shares[level];}
    static const Share &made() {return shares[built];}

    // LOW looks for the size that suits the computer. It begins with 720 lines, goes down when a race is slow and up when there is time
    // to spare. A size that turned out to be too much is not tried again.
    static constexpr float sizes[]={1080,864,720,600,500,400};
    static constexpr int usual=2,smallest=int(std::size(sizes))-1;
    static inline int size=usual,largest=0;
    static inline bool raised=false;
    static float lines() {return level==Low?sizes[size]:now().lines;}
    // The next size for the average of the last seconds, or the same one.
    static int fit(int pictures) {
        if(pictures<(raised?42:25)) return std::min(size+1,smallest);
        if(pictures<57) return size;
        // The next size takes up to 100 MB more, and a card that is full is slower than one that draws more.
        const auto use=wi::graphics::GetDevice()->GetMemoryUsage();
        return use.usage+150e6<use.budget?std::max(size-1,largest):size;
    }
    static void resize(int to) {
        raised=to<size;
        if(!raised) largest=to;
        size=to;
        std::ofstream("quality.txt",std::ios::app)<<(raised?"time to spare, larger":"too slow, smaller")<<" picture: "<<int(lines())<<" lines"<<std::endl;
    }
    static void choose(int value) {chosen=value; level=value>0?Level(value-1):fitting;}
    // Memory of the card in use, in GB. Built-in graphics have next to none of their own.
    static double memory() {
        Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
        if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return 0;
        Microsoft::WRL::ComPtr<IDXGIAdapter1> card;
        const auto &name=wi::graphics::GetDevice()->GetAdapterName();
        for(UINT i=0;factory->EnumAdapters1(i,card.ReleaseAndGetAddressOf())==S_OK;i++) {
            DXGI_ADAPTER_DESC1 d{};
            card->GetDesc1(&d);
            std::string title;
            wi::helper::StringConvert(d.Description,title);
            if(title==name) return d.DedicatedVideoMemory/1e9;
        }
        return 0;
    }
    // Once before anything is made. A word on the command line goes before the setting. Tests are drawn in full unless they say otherwise.
    static void start(bool test,const char *settings) {
        using wi::arguments::HasArgument;
        mend();
        const double room=memory();
        const bool own=wi::graphics::GetDevice()->GetAdapterType()==wi::graphics::AdapterType::DiscreteGpu;
        fitting=!own || room<4.6?Low:room<7?Medium:High;
        int value=0;
        if(!test) {
            std::ifstream in(settings);
            std::string name;
            for(int v;in>>name>>v;) if(name=="QUALITY" && v>=0 && v<=High+1) value=v;
        }
        if(test || HasArgument("high")) value=High+1;
        if(HasArgument("medium") || HasArgument("upscale")) value=Medium+1;
        if(HasArgument("low")) value=Low+1;
        choose(value);
        built=level;
        if(HasArgument("smallest")) size=smallest;
        std::ofstream("quality.txt")<<wi::graphics::GetDevice()->GetAdapterName()<<", "<<room<<" GB, fits "<<fitting<<", drawn in "<<built<<std::endl;
        if(made().picture<8192) shrink(made().picture);
    }
    // Graphics built into the processor share its memory. For those the engine puts all meshes into a kind of memory that shaders
    // may not write to, although it asks for writing, so the meshes are never made. Without this mark it treats them like any other card.
    static void mend() {
        struct Open : wi::graphics::GraphicsDevice {
            static auto marks() {return &Open::capabilities;}
        };
        auto &marks=wi::graphics::GetDevice()->*Open::marks();
        marks&=~wi::graphics::GraphicsDeviceCapability::CACHE_COHERENT_UMA;
    }
    // One channel of 16 pixels in 8 bytes: both ends and eight steps between them.
    static void squeeze(const uint8_t (&p)[16][4],int c,uint8_t *out) {
        int low=255,high=0;
        for(auto &q:p) {low=std::min<int>(low,q[c]); high=std::max<int>(high,q[c]);}
        uint64_t bits=0;
        for(int i=0;i<16 && high>low;i++) {
            const int step=((high-p[i][c])*14+(high-low))/(2*(high-low));   // 0 is the high end, 7 the low one.
            bits|=uint64_t(step==0?0:step==7?1:step+1)<<(3*i);
        }
        bits=bits<<16|uint64_t(low)<<8|uint64_t(high);
        memcpy(out,&bits,8);
    }
    // The colours of 16 pixels in 8 bytes: two ends on the line they scatter along and two steps between them.
    static void blend(const uint8_t (&p)[16][4],uint8_t *out) {
        float mean[3]{},spread[6]{},line[3]{1,1,1};
        for(auto &q:p) for(int c=0;c<3;c++) mean[c]+=q[c]/16.f;
        for(auto &q:p) {
            const float r=q[0]-mean[0],g=q[1]-mean[1],b=q[2]-mean[2];
            spread[0]+=r*r; spread[1]+=r*g; spread[2]+=r*b; spread[3]+=g*g; spread[4]+=g*b; spread[5]+=b*b;
        }
        for(int k=0;k<4;k++) {
            const float x=spread[0]*line[0]+spread[1]*line[1]+spread[2]*line[2],y=spread[1]*line[0]+spread[3]*line[1]+spread[4]*line[2],z=spread[2]*line[0]+spread[4]*line[1]+spread[5]*line[2];
            const float l=std::max({fabsf(x),fabsf(y),fabsf(z)});
            if(l<1e-3f) break;
            line[0]=x/l; line[1]=y/l; line[2]=z/l;
        }
        float low=1e9f,high=-1e9f;
        const float size=line[0]*line[0]+line[1]*line[1]+line[2]*line[2];
        for(auto &q:p) {
            const float d=((q[0]-mean[0])*line[0]+(q[1]-mean[1])*line[1]+(q[2]-mean[2])*line[2])/size;
            low=std::min(low,d); high=std::max(high,d);
        }
        const float inset=(high-low)/16;
        low+=inset; high-=inset;
        int ends[2][3];
        uint16_t word[2];
        for(int e=0;e<2;e++) {
            int v[3];
            for(int c=0;c<3;c++) {const int most=c==1?63:31; v[c]=int(std::clamp(mean[c]+(e?low:high)*line[c],0.f,255.f)*most/255+.5f);}
            word[e]=uint16_t(v[0]<<11|v[1]<<5|v[2]);
        }
        if(word[0]<word[1]) std::swap(word[0],word[1]);
        for(int e=0;e<2;e++) {const int r=word[e]>>11,g=word[e]>>5&63,b=word[e]&31; ends[e][0]=r<<3|r>>2; ends[e][1]=g<<2|g>>4; ends[e][2]=b<<3|b>>2;}
        uint32_t bits=0;
        for(int i=0;i<16 && word[0]!=word[1];i++) {
            int best=1<<30,pick=0;
            for(int k=0;k<4;k++) {
                const int a=k==0?3:k==1?0:k==2?2:1;     // Thirds of the first end.
                int away=0;
                for(int c=0;c<3;c++) {const int d=3*p[i][c]-a*ends[0][c]-(3-a)*ends[1][c]; away+=d*d;}
                if(away<best) {best=away; pick=k;}
            }
            bits|=uint32_t(pick)<<(2*i);
        }
        memcpy(out,word,4); memcpy(out+4,&bits,4);
    }
    // Loads textures compressed, and large ones in half or a quarter of their size. The engine keeps them under their names, so everybody who asks later gets these.
    static inline std::map<std::string,wi::Resource> kept;
    static void shrink(int widest) {
        namespace fs=std::filesystem;
        std::vector<std::string> names;
        std::vector<std::string> folders{"Surfaces","Serein","Vegetation"};
        if(Map::now().folder!=folders[1]) folders.push_back(Map::now().folder);
        for(const auto &folder:folders) for(auto &f:fs::directory_iterator(folder)) {
            const auto end=f.path().extension().string(),name=f.path().filename().string();
            // Letters and signs stay sharp. The second pair of surface pictures is only the source of the first.
            bool skip=end!=".png" && end!=".jpg";
            for(const char *word:{"Hud","Keyboard","Gamepad","Font","Minimap","Cover","Grade","-Diffuse","-nor_gl"}) skip|=name.find(word)!=std::string::npos;
            // Pictures of which this circuit has its own.
            skip|=folder!=Map::now().folder && fs::exists(Map::own(name));
            if(!skip) names.push_back(folder+"/"+name);
        }
        std::vector<wi::Resource> made(names.size());
        wi::jobsystem::context jobs;
        // The engine could compress them as well, but only after they have all been on the card in full, and the gaps they leave stay taken.
        wi::jobsystem::Dispatch(jobs,uint32_t(names.size()),1,[&](wi::jobsystem::JobArgs a) {
            wi::vector<uint8_t> file;
            int w=0,h=0,parts=0;
            if(!wi::helper::FileRead(names[a.jobIndex],file) || !stbi_info_from_memory(file.data(),int(file.size()),&w,&h,&parts)) return;
            if(parts==2 || std::min(w,h)<64 || w%4 || h%4) return;
            auto *data=stbi_load_from_memory(file.data(),int(file.size()),&w,&h,&parts,0);
            if(!data) return;
            std::vector<uint8_t> p(data,data+size_t(w)*h*parts);
            stbi_image_free(data);
            const auto halve=[&] {
                w/=2; h/=2;
                for(int y=0;y<h;y++) for(int x=0;x<w;x++) for(int c=0;c<parts;c++) {
                    const size_t from=(size_t(y)*4*w+2*x)*parts+c,row=size_t(w)*2*parts;
                    p[(size_t(y)*w+x)*parts+c]=uint8_t((p[from]+p[from+parts]+p[from+row]+p[from+row+parts]+2)/4);
                }
            };
            // The advertisements are read, not only seen, and the print on the cars is a long strip.
            const int most=names[a.jobIndex].find("Car_print")!=std::string::npos?4*widest:names[a.jobIndex].find("Boards")!=std::string::npos?2*widest:widest;
            while(std::max(w,h)>most && w%8==0 && h%8==0) halve();
            const int wide=w,high=h,block=parts==4?16:8;
            uint32_t levels=0;
            std::vector<uint8_t> out(sizeof(dds::Header));
            for(;;) {
                for(int y=0;y<h;y+=4) for(int x=0;x<w;x+=4) {
                    uint8_t q[16][4];
                    for(int i=0;i<16;i++) {
                        const uint8_t *from=&p[(size_t(y+i/4)*w+x+i%4)*parts];
                        for(int c=0;c<4;c++) q[i][c]=c<parts?from[c]:255;
                    }
                    out.resize(out.size()+block);
                    uint8_t *to=out.data()+out.size()-block;
                    if(parts==1) squeeze(q,0,to);
                    else {if(parts==4) squeeze(q,3,to); blend(q,to+block-8);}
                }
                levels++;
                if(w%8 || h%8) break;
                halve();
            }
            dds::write_header(out.data(),parts==1?dds::DXGI_FORMAT_BC4_UNORM:parts==3?dds::DXGI_FORMAT_BC1_UNORM:dds::DXGI_FORMAT_BC3_UNORM,wide,high,levels);
            // The engine goes by the end of the name, so it reads the packed picture under another one. What everybody asks for
            // is made from a picture of four by four and then given the packed one.
            const auto packed=wi::resourcemanager::Load(names[a.jobIndex]+".dds",wi::resourcemanager::Flags::NONE,out.data(),out.size());
            uint8_t tiny[18+64]{0,0,2};
            tiny[12]=tiny[14]=4; tiny[16]=32; tiny[17]=0x28;
            auto &held=made[a.jobIndex]=wi::resourcemanager::Load(names[a.jobIndex],wi::resourcemanager::Flags::NONE,tiny,sizeof tiny);
            if(!packed.IsValid() || !held.IsValid()) throw std::runtime_error("Could not pack "+names[a.jobIndex]);
            held.SetTexture(packed.GetTexture(),packed.GetTextureSRGBSubresource());
        });
        wi::jobsystem::Wait(jobs);
        for(size_t i=0;i<made.size();i++) if(made[i].IsValid()) kept[names[i]]=made[i];
    }
    // Unpacks the pictures that both circuits need while the land is being prepared. Later each of them is asked for by its name and is there.
    // One that is missing in this rule is read at that moment, one that is too many costs a moment here. In the lower qualities shrink() has done it.
    struct Early {
        std::vector<std::string> names;
        std::vector<wi::Resource> held;
        std::vector<std::thread> crew;
        std::atomic<size_t> next=0;
        void start() {
            namespace fs=std::filesystem;
            if(made().picture<8192) return;
            const auto has=[](const std::string &name,std::initializer_list<const char*> words) {
                return std::any_of(words.begin(),words.end(),[&](const char *w) {return name.find(w)!=std::string::npos;});
            };
            for(auto &f:fs::directory_iterator("Surfaces")) if(const auto n=f.path().filename().string();has(n,{"-ColorHeight","-NormalRA"})) names.push_back("Surfaces/"+n);
            for(auto &f:fs::directory_iterator("Serein")) if(const auto n=f.path().filename().string();has(n,{".jpg"}) && !has(n,{"Fabric030","Metal038","fir_tree","rock_face_01","Poster","Cover"}))
                names.push_back("Serein/"+n);
            for(const char *n:{"Boards.png","Rock.png","Relief.png"}) names.push_back(Map::any(n));
            for(const char *n:{"Serein/Blocks.png","Vegetation/Shrubs.png"}) names.push_back(n);
            // The largest first, so that none of them is left over at the end.
            std::sort(names.begin(),names.end(),[](auto &a,auto &b) {return fs::file_size(a)>fs::file_size(b);});
            held.resize(names.size());
            // Every thread leaves a buffer for its largest picture behind, so there are only a few.
            for(int k=0;k<4;k++) crew.emplace_back([this] {
                for(size_t i;(i=next++)<names.size();) held[i]=wi::resourcemanager::Load(names[i]);
            });
        }
        // Nobody else may ask for a picture while it is being read.
        void wait() {for(auto &t:crew) t.join(); crew.clear();}
        ~Early() {wait();}
    };
    // The mountains around the map are one mesh without levels of detail. Its edge meets the land and stays.
    static void pare(wi::scene::Scene &s,wi::ecs::Entity id) {
        if(made().ridge<=0) return;
        auto &m=*s.meshes.GetComponent(id);
        std::vector<uint32_t> out(m.indices.size());
        const float weights[]={made().lean,made().lean,made().lean};
        out.resize(meshopt_simplifyWithAttributes(out.data(),m.indices.data(),m.indices.size(),&m.vertex_positions[0].x,m.vertex_positions.size(),sizeof(DirectX::XMFLOAT3),
            &m.vertex_normals[0].x,sizeof(DirectX::XMFLOAT3),weights,3,nullptr,0,made().ridge,meshopt_SimplifyLockBorder|meshopt_SimplifyErrorAbsolute,nullptr));
        m.indices.assign(out.begin(),out.end());
        m.subsets[0].indexCount=uint32_t(out.size());
        m.CreateRenderData();
    }
    // Land and buildings are two thirds of all meshes in graphics memory. LOW leaves out their finest level. That has to wait until the
    // places a car can hit are measured, which must be the same in every quality, so these meshes are only sent to the card afterwards.
    static bool waits() {return built==Low;}
    // Pieces of the road, see Game/Sectors.h. They keep all levels: in the coarser ones the grain of the asphalt is drawn out into streaks.
    static inline std::unordered_set<wi::ecs::Entity> roads;
    // How many of the finest levels a mesh gives up.
    static int excess(wi::ecs::Entity id,const std::string &mesh) {return !waits() || roads.count(id)?0:mesh=="Village sector" || mesh=="Rock sector"?1:mesh=="boulder_01"?2:0;}
    static void trim(wi::scene::Scene &s) {
        if(!waits()) return;
        wi::jobsystem::context jobs;
        wi::jobsystem::Dispatch(jobs,uint32_t(s.meshes.GetCount()),1,[&](wi::jobsystem::JobArgs a) {
            auto *name=s.names.GetComponent(s.meshes.GetEntity(a.jobIndex));
            auto &m=s.meshes[a.jobIndex];
            const size_t n=name?m.subsets_per_lod*excess(s.meshes.GetEntity(a.jobIndex),name->name):0;
            if(!n) return;
            if(m.subsets.size()<=n) throw std::runtime_error("No level of detail is left of "+name->name);
            uint32_t from=~0u;
            for(size_t i=n;i<m.subsets.size();i++) from=std::min(from,m.subsets[i].indexOffset);
            m.subsets.erase(m.subsets.begin(),m.subsets.begin()+n);
            for(auto &part:m.subsets) part.indexOffset-=from;
            m.indices.erase(m.indices.begin(),m.indices.begin()+from);
            std::vector<uint32_t> place(m.vertex_positions.size(),~0u);
            uint32_t count=0;
            for(auto &i:m.indices) {if(place[i]==~0u) place[i]=count++; i=place[i];}
            auto pack=[&](auto &list) {
                if(list.empty()) return;
                std::decay_t<decltype(list)> out(count);
                for(size_t i=0;i<place.size();i++) if(place[i]!=~0u) out[place[i]]=list[i];
                list=std::move(out);
            };
            pack(m.vertex_positions); pack(m.vertex_normals); pack(m.vertex_tangents); pack(m.vertex_colors);
            pack(m.vertex_uvset_0); pack(m.vertex_uvset_1); pack(m.vertex_windweights);
        });
        wi::jobsystem::Wait(jobs);
        for(size_t i=0;i<s.meshes.GetCount();i++) {
            auto *name=s.names.GetComponent(s.meshes.GetEntity(i));
            if(name && excess(s.meshes.GetEntity(i),name->name)) s.meshes[i].CreateRenderData();
        }
    }
    // The engine draws a box around every object to see whether something hides it. For a patch of grass the box takes longer than the grass.
    // To be called between the update of a frame and its drawing.
    static void spare(const wi::scene::Scene &s,const wi::renderer::Visibility &seen) {
        if(built!=Low) return;
        // Every number that was handed out costs time when the answers are collected, so the rest close up.
        int count=0;
        for(auto i:seen.visibleObjects) if(int &number=s.occlusion_results_objects[i].occlusionQueries[s.queryheap_idx];number>=0) number=s.objects[i].draw_distance<grass?-1:count++;
        for(auto i:seen.visibleLights) if(int &number=s.lights[i].occlusionquery;number>=0) number=count++;
        if(int &number=s.ocean.occlusionQueries[s.queryheap_idx];number>=0) number=count++;
        s.queryAllocator.store(count);
    }
    static constexpr float grass=400;
    // After everything is made.
    static void finish(wi::scene::Scene &s) {
        const auto &q=made();
        for(size_t i=0;i<s.objects.GetCount();i++) {
            auto &o=s.objects[i];
            auto *name=s.names.GetComponent(s.objects.GetEntity(i));
            const std::string title=name?name->name:"";
            o.lod_bias+=title=="Outcrop"?q.boulder:title=="Car"?-2.f:title=="Rock sector"?q.land:roads.count(o.meshID)?0.f:q.coarse;
            // Without the finest levels the count starts later.
            if(auto *mesh=s.names.GetComponent(o.meshID)) o.lod_bias-=excess(o.meshID,mesh->name);
            if(o.draw_distance<1000) o.draw_distance*=q.reach;
        }
        if(built!=Low) return;
        // What nobody asked for can go. The shadows of the other moods are asked for later.
        for(auto it=kept.begin();it!=kept.end();) if(it->first.find("Sun-")==std::string::npos) it=kept.erase(it); else ++it;
    }
    // A smaller picture would also read smaller textures. What is put together from several pictures needs the grain of the full size.
    static void focus(float scale) {
        static const wi::graphics::SamplerDesc normal=wi::renderer::GetSampler(wi::enums::SAMPLER_OBJECTSHADER)->GetDesc();
        static bool changed=false;
        if(level==High && !changed) return;
        auto d=normal;
        if(level!=High && scale<1) d.mip_lod_bias+=log2f(scale)-.4f;
        if(level==Low) d.max_anisotropy=8;
        wi::renderer::ModifyObjectSampler(d);
        changed=true;
    }
    // Tells Game/SurfacePolicy.hlsli to spare the ground some of its texture reads. The bit is not part of the texture numbers beside it.
    static void mark(wi::scene::MaterialComponent &ground) {
        if(built==Low) {ground.userdata.y|=0x80000000u; ground.SetDirty();}
    }
};
}
