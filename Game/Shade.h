#pragma once
#include "Quality.h"

namespace alpine {
// The engine draws everything near enough into the shadow maps of the sun, and what is close to the camera into all of them.
// Most of these shadows fall where nobody looks, or on ground that reads a finer map. Shade keeps an object out of every map in which
// no point of the picture could find it, so the picture stays the same. Lamps are not affected.
struct Shade {
    using Scene=wi::scene::Scene;
    using V=DirectX::XMVECTOR;
    struct Spot { float x,y; };
    struct Edge { float x,y,far_; };
    // Outline of a part of the view as the sun sees it, with its greatest depth along the light. Without corners there is no such part.
    struct Outline {
        std::vector<Spot> corners;
        std::vector<Edge> edges;
        float low[2]{},high[2]{},deep=-FLT_MAX;
        // A box on the same plane, by its middle and half its size. near_ is where its shadow starts.
        bool meets(const float *c,const float *h,float near_) const {
            if(corners.size()<3 || near_>deep) return false;
            for(int k=0;k<2;k++) if(c[k]-h[k]>high[k] || c[k]+h[k]<low[k]) return false;
            for(auto &e:edges) if(e.x*c[0]+e.y*c[1]-fabsf(e.x)*h[0]-fabsf(e.y)*h[1]>e.far_) return false;
            return true;
        }
    };
    // One map of the sun. "reach" is all of the view that can read it, "above" and "below" what lies beyond the depth of the finer map.
    struct Map_ {
        float middle[3]{},radius=0,margin=0;
        std::vector<Outline> reach,above,below;
    };
    std::vector<Map_> maps;
    std::vector<std::pair<uint32_t,uint32_t>> changed;
    int kept=0,cut=0;

    static Outline outline(std::vector<DirectX::XMFLOAT3> points) {
        Outline o;
        if(points.size()<3) return o;
        std::sort(points.begin(),points.end(),[](auto &a,auto &b) {return a.x<b.x || (a.x==b.x && a.y<b.y);});
        for(auto &p:points) o.deep=std::max(o.deep,p.z);
        // Convex outline, counterclockwise.
        auto turn=[](const Spot &a,const Spot &b,const DirectX::XMFLOAT3 &c) {return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);};
        auto &h=o.corners;
        for(int pass=0;pass<2;pass++) {
            const size_t from=h.size();
            for(auto &p:points) {
                while(h.size()>=from+2 && turn(h[h.size()-2],h.back(),p)<=0) h.pop_back();
                h.push_back({p.x,p.y});
            }
            h.pop_back();
            std::reverse(points.begin(),points.end());
        }
        if(h.size()<3) return o;
        o.low[0]=o.low[1]=FLT_MAX; o.high[0]=o.high[1]=-FLT_MAX;
        for(size_t i=0;i<h.size();i++) {
            const auto &a=h[i],&b=h[(i+1)%h.size()];
            o.low[0]=std::min(o.low[0],a.x); o.high[0]=std::max(o.high[0],a.x);
            o.low[1]=std::min(o.low[1],a.y); o.high[1]=std::max(o.high[1],a.y);
            const float x=b.y-a.y,y=a.x-b.x;
            o.edges.push_back({x,y,x*a.x+y*a.y});
        }
        return o;
    }
    // The pyramid of the view between two depths along the light.
    static Outline slice(const DirectX::XMFLOAT3 (&tip)[5],float from,float to) {
        std::vector<DirectX::XMFLOAT3> points;
        for(auto &p:tip) if(p.z>=from && p.z<=to) points.push_back(p);
        auto side=[&](int a,int b) {
            for(float z:{from,to}) if((tip[a].z<z)!=(tip[b].z<z)) {
                const float t=(z-tip[a].z)/(tip[b].z-tip[a].z);
                points.push_back({tip[a].x+(tip[b].x-tip[a].x)*t,tip[a].y+(tip[b].y-tip[a].y)*t,z});
            }
        };
        for(int k=1;k<5;k++) {side(0,k); side(k,k%4+1);}
        return outline(std::move(points));
    }

    // After the scene has moved and before the engine records the picture.
    void begin(Scene &s,const wi::renderer::Visibility &view) {
        using namespace DirectX;
        changed.clear(); maps.clear(); kept=cut=0;
        if(!view.camera || !wi::renderer::IsShadowsEnabled() || !s.character_dedicated_shadows.empty() || s.weather.IsVolumetricClouds()) return;
        const wi::scene::LightComponent *sun=nullptr;
        for(size_t i=0;i<s.lights.GetCount();i++) {
            const auto &l=s.lights[i];
            if(l.GetType()!=wi::scene::LightComponent::DIRECTIONAL || !l.IsCastingShadow() || l.IsInactive()) continue;
            if(sun) return;
            sun=&l;
        }
        if(!sun || sun->cascade_distances.empty()) return;
        // The same as CreateDirLightShadowCams of the engine.
        auto camera=*view.camera;
        camera.jitter=XMFLOAT2(0,0);
        camera.UpdateCamera();
        const XMMATRIX turn=XMMatrixRotationQuaternion(XMLoadFloat4(&sun->rotation));
        const XMMATRIX light=XMMatrixLookToLH(XMVectorZero(),XMVector3TransformNormal(XMVectorSet(0,-1,0,0),turn),XMVector3TransformNormal(XMVectorSet(0,0,1,0),turn));
        const XMMATRIX back=camera.GetInvViewProjection();
        static constexpr float way[4][2]={{-1,-1},{-1,1},{1,1},{1,-1}};
        V near_[4],far_[4];
        for(int k=0;k<4;k++) {
            near_[k]=XMVector3TransformCoord(XMVectorSet(way[k][0],way[k][1],1,1),back);
            far_[k]=XMVector3TransformCoord(XMVectorSet(way[k][0],way[k][1],0,1),back);
        }
        const int count=int(sun->cascade_distances.size());
        for(int c=0;c<count;c++) {
            Map_ m;
            const float from=c?sun->cascade_distances[c-1]/camera.zFarP:0,to=sun->cascade_distances[c]/camera.zFarP;
            V spots[8],middle=XMVectorZero();
            for(int k=0;k<4;k++) for(int e=0;e<2;e++) {
                spots[k*2+e]=XMVector3Transform(XMVectorLerp(near_[k],far_[k],e?to:from),light);
                middle+=spots[k*2+e]/8;
            }
            for(auto &p:spots) m.radius=std::max(m.radius,XMVectorGetX(XMVector3Length(p-middle)));
            XMFLOAT3 at;
            XMStoreFloat3(&at,middle);
            m.middle[0]=at.x; m.middle[1]=at.y; m.middle[2]=at.z;
            // Shadows are blurred over a pixel or two of the map, and the wind bends trees out of their box.
            m.margin=2+8*m.radius/std::max(1,alpine::Quality::now().shadow);
            maps.push_back(std::move(m));
        }
        // What is seen in the lake is read from the same maps.
        for(int mirror=0;mirror<(view.planar_reflection_visible?2:1);mirror++) {
            const XMMATRIX flip=mirror?XMMatrixReflect(XMLoadFloat4(&view.reflectionPlane)):XMMatrixIdentity();
            const V eye=XMVector3Transform(camera.GetEye(),flip);
            for(int c=0;c<count;c++) {
                auto &m=maps[c];
                // The farthest point of the map, a corner of its square.
                const float middle=XMVectorGetX(XMVector3Length(XMVectorSet(m.middle[0],m.middle[1],m.middle[2],0)-XMVector3Transform(camera.GetEye(),light)));
                const float reach=(middle+1.75f*m.radius)/camera.zFarP;
                XMFLOAT3 tip[5];
                XMStoreFloat3(&tip[0],XMVector3Transform(eye,light));
                for(int k=0;k<4;k++) XMStoreFloat3(&tip[k+1],XMVector3Transform(XMVector3Transform(XMVectorLerp(near_[k],far_[k],reach),flip),light));
                m.reach.push_back(slice(tip,-FLT_MAX,FLT_MAX));
                if(!c) continue;
                // The finer map is read alone in the inner four fifths of its square and of its depth, which is four times as deep as it is wide.
                const auto &fine=maps[c-1];
                m.above.push_back(slice(tip,-FLT_MAX,fine.middle[2]-.78f*4*fine.radius));
                m.below.push_back(slice(tip,fine.middle[2]+.78f*4*fine.radius,FLT_MAX));
            }
        }
        XMFLOAT3X3 axes;
        XMStoreFloat3x3(&axes,light);
        for(size_t i=0;i<s.aabb_objects.size() && i<s.objects.GetCount();i++) {
            auto &o=s.objects[i];
            if(!o.IsRenderable() || !o.IsCastingShadow()) continue;
            const auto &b=s.aabb_objects[i];
            const float half[3]{(b._max.x-b._min.x)*.5f,(b._max.y-b._min.y)*.5f,(b._max.z-b._min.z)*.5f};
            const float mid[3]{b._min.x+half[0],b._min.y+half[1],b._min.z+half[2]};
            float at[3],size[3];
            for(int k=0;k<3;k++) {
                at[k]=mid[0]*axes.m[0][k]+mid[1]*axes.m[1][k]+mid[2]*axes.m[2][k];
                size[k]=half[0]*fabsf(axes.m[0][k])+half[1]*fabsf(axes.m[1][k])+half[2]*fabsf(axes.m[2][k]);
            }
            const uint32_t own=o.cascadeMask>uint32_t(count)?0:o.cascadeMask;
            int need=count-int(own);
            while(need>0 && !wanted(need-1,at,size)) need--;
            kept+=need; cut+=count-int(own)-need;
            if(need==count-int(own)) continue;
            changed.push_back({uint32_t(i),o.cascadeMask});
            o.cascadeMask=uint32_t(count-need);
        }
    }
    bool wanted(int c,const float *at,const float *size) const {
        const auto &m=maps[c];
        const float h[2]{size[0]+m.margin,size[1]+m.margin},start=at[2]-size[2]-m.margin;
        const auto any=[&](const std::vector<Outline> &list) {
            for(auto &o:list) if(o.meets(at,h,start)) return true;
            return false;
        };
        if(!any(m.reach)) return false;
        if(!c) return true;
        const auto &fine=maps[c-1];
        for(int k=0;k<2;k++) if(fabsf(at[k]-fine.middle[k])+h[k]>.78f*fine.radius) return true;
        return any(m.above) || any(m.below);
    }
    void end(Scene &s) {
        for(auto &[i,own]:changed) s.objects[i].cascadeMask=own;
        changed.clear();
    }
};
}
