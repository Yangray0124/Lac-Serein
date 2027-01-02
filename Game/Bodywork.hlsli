// Cars. Game/Car.h sets userdata.x to "CAR" and the finish, userdata.y to the place on the circuit in panoramas of Skyline.png.
// Everything is drawn in the axes of the moving part: +x right, +y up, +z nose, metres. Tools/car.py lists the finishes.
#if (defined(CLEARCOAT) || defined(TERRAINBLENDED) || defined(ENVMAPRENDERING)) && !defined(PREPASS) && !defined(DEPTHONLY) && defined(OBJECTSHADER_USE_INSTANCEINDEX) && defined(OBJECTSHADER_USE_UVSETS) && defined(OBJECTSHADER_USE_NORMAL)
[branch] if((material.userdata.x & 0xffffff00u)==0x43415200u) {
    rtNearer=1;
    const uint finish=material.userdata.x & 0xffu;
    const float4x4 frame=(float4x4)meshinstance.transformRaw.GetMatrix();
    const float3x3 turn=(float3x3)frame;
    const float3 own=mul(surface.P-float3(frame[0].w,frame[1].w,frame[2].w),turn);
    const float3 rim=normalize(input.nor), face=mul(rim,turn);
    // Width of a pixel on the car.
    const float px=2*dist/(abs(GetCamera().projection[1][1])*GetCamera().internal_resolution.y);
    // Coordinates along the body and around it, without a seam over the back.
    const float2 skin=float2(own.z,own.y-abs(own.x));
    const float light=surface.occlusion;
    // Light also comes back from the parts that hide the sky.
    surface.occlusion=pow(saturate(light),.58);
    float dirt=0;
    [branch] if(finish==0u || finish==1u || finish==2u) {
        // Metal flakes point everywhere below the lacquer. From far away they are only depth in the colour.
        float close_=saturate(1.7-px*900);
        float3 flake=rtHash(floor(skin*620)+floor(own.x*310)*17);
        float facing=saturate(dot(surface.N,surface.V));
        [branch] if(finish!=2u) {
            surface.N=normalize(surface.N+(flake-.5)*.15*close_);
            surface.baseColor.rgb*=(1+.55*(flake.x*flake.y-.25)*close_)*lerp(.66,1.12,pow(facing,.75));
        }
        // Lacquer never lies perfectly flat.
        float2 q=skin*38;
        float flat_=rtNoise(q)+.5*rtNoise(q*2.7+9);
        float2 bend=float2(rtNoise(q+float2(.3,0))+.5*rtNoise(q*2.7+float2(9.8,9)),rtNoise(q+float2(0,.3))+.5*rtNoise(q*2.7+float2(9,9.8)))-flat_;
        float3 along=normalize(mul(turn,float3(0,0,1))+1e-4), over=cross(rim,along);
        rtCoatBend=(along*bend.x+over*bend.y)*.030*saturate(1.3-px*160);
    }
    [branch] if(finish==0u) {
        // Bare carbon where nobody sees it from the stands: undersides, and the foot of the side pods.
        float pod=(own.z<.40 && own.z>-1.55 && abs(own.x)>.19)?1:0;
        float foot=pod*saturate(.5+(.258-.034*own.z-own.y)/max(px,.0008));
        float bare=max(foot,smoothstep(-.52,-.60,face.y));
        // Towards the tail the colour breaks up into hexagons.
        float tail=smoothstep(-.72,-1.62,own.z+.25*(own.y-.4))*step(own.z,-.5)*step(-1.76,own.z);
        const float cell=.034;
        float2 h=skin/cell, r=float2(1,1.7320508);
        float2 a=frac(h/r)*r-r*.5, b=frac(h/r+.5)*r-r*.5;
        float2 g=dot(a,a)<dot(b,b)?a:b;
        float hex=max(abs(g.x),dot(abs(g),r*.5));
        float grown=tail*.60;
        float cut=saturate(.5+(grown-hex)*cell/max(px,.0003));
        bare=max(bare,lerp(cut,saturate(tail*tail*1.3),smoothstep(.25,.6,px/cell)));
        [branch] if(bare>0) {
            const float facing=saturate(dot(surface.N,surface.V));
            // The weave of Car_carbon.png, laid along the body.
            float2 w=skin/.004;
            float2 k=floor(w);
            bool warp=fmod(abs(k.x+k.y),4)<2;
            float2 f=frac(w)-.5;
            float tow=warp?f.x:f.y;
            float near_=saturate(1.6-px*420);
            float arch=lerp(.8,sqrt(saturate(1-4*tow*tow)),near_);
            float3 weave=lerp(.017,warp?.026:.013,near_)*(.6+.55*arch);
            surface.baseColor.rgb=lerp(surface.baseColor.rgb,weave*(1+.3*facing),bare);
            surfaceMap.b=lerp(surfaceMap.b,.10,bare);
            surfaceMap.g=lerp(surfaceMap.g,.42,bare);
        }
        // Gaps between the panels: nose cone, cockpit, engine cover, side pods. Quick-release fasteners sit beside them.
        float gap=0, bolt=0;
        const float wide=.0026;
#define RT_SEAM(d,run,on) { float e=abs(d); if(on) { gap=max(gap,saturate(.5+(wide*.5-e)/max(px,.0005))*min(1,wide/px)); \
            float2 c=float2(abs(e-.013),(frac((run)/.105)-.5)*.105); bolt=max(bolt,saturate(.5+(.0052-length(c))/max(px,.0004))*step(d,0)); } }
        float round_=own.y-abs(own.x);
        RT_SEAM(own.z-1.46,round_,abs(own.x)<.36)
        RT_SEAM(own.z-.74,round_,abs(own.x)<.36 && own.y>.2)
        RT_SEAM(own.z+.60,round_,abs(own.x)<.17 && own.y>.44)
        RT_SEAM(own.z+1.22,round_,abs(own.x)<.17 && own.y>.44)
        RT_SEAM(own.z-.078,round_,pod>0)
        RT_SEAM(own.z+.93,round_,pod>0)
        RT_SEAM(own.y-.440-.010*own.z,own.z,pod>0 && own.z<.078 && own.z>-.93)
#undef RT_SEAM
        float slot=bolt*step(.5,frac(skin.x*260+skin.y*260));
        surface.baseColor.rgb=lerp(surface.baseColor.rgb*(1-.92*gap),float3(.34,.34,.35)*(1-.6*slot),bolt*.85);
        surfaceMap.b=lerp(surfaceMap.b,.9,bolt); surfaceMap.g=lerp(surfaceMap.g,.35,bolt);
        rtCoatShare=(1-gap)*(1-.8*bolt);
        // Grit has chipped whatever faces forward.
        float2 chip=skin*150;
        float3 dice=rtHash(floor(chip));
        float hit=step(.965,dice.x)*smoothstep(.25,.7,face.z)*saturate(1.5-px*500);
        hit*=saturate((.12+.22*dice.y-length(frac(chip)-.25-.5*dice.yz))/.08);
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,.30,hit*.7);
        rtCoatShare*=1-hit;
    }
    [branch] if(finish==0u || finish==2u || finish==3u) {
        // Dust and rubber thrown up by the wheels run back along the body in thin lines.
        float low=saturate((.44-own.y)*2.6);
        float run=rtNoise(float2(own.z*1.7,skin.y*46))*.6+rtNoise(float2(own.z*6,skin.y*13+4))*.4;
        dirt=smoothstep(.30,.95,run)*low*(.30+.70*smoothstep(1.25,.3,own.z))*(1+.8*saturate(-face.z));
        dirt=saturate(dirt*.62+.05*saturate(face.y)*rtNoise(skin*9));
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.088,.084,.077),dirt*(finish==3u?.22:.50));
        surfaceMap.g=saturate(surfaceMap.g+.30*dirt);
    }
    [branch] if(finish==3u) {
        surface.baseColor.rgb*=.82+.36*rtNoise(skin*5+own.x*3);
        // Browned by the exhaust.
        float hot=smoothstep(.30,.06,length(own-float3(0,.54,-2.05)));
        surface.baseColor.rgb*=lerp(float3(1,1,1),float3(1.25,.92,.70),hot);
    }
    [branch] if(finish==4u && own.z<-1.66 && abs(own.x)<.11 && own.y>.39 && own.y<.66) {
        // Heat has drawn straw, violet and blue over the pipe towards its end.
        float t=saturate((-own.z-1.70)/.46+.10*(rtNoise(own.zy*30)-.5));
        float3 heat=lerp(float3(1,.96,.90),float3(1.02,.74,.40),smoothstep(.10,.42,t));
        heat=lerp(heat,float3(.60,.36,.52),smoothstep(.42,.62,t));
        heat=lerp(heat,float3(.26,.36,.66),smoothstep(.60,.82,t));
        heat=lerp(heat,float3(.42,.40,.38),smoothstep(.90,1,t));
        // Soot inside.
        const float2 off=float2(own.x,own.y-.487+(own.z+1.68)*.1273);
        const float within=dot(face.xy,off)<-.25*length(off) || (face.z<-.7 && own.z>-2.05)?1:0;
        surface.baseColor.rgb=lerp(.72*heat,.035,within);
        surfaceMap.g=lerp(lerp(.24,.36,t)+.08*rtNoise(own.zy*60),.95,within);
        surfaceMap.b*=1-.8*within;
    }
    // How far this part turned since the last frame. Wheels at speed lose everything that is not a ring.
    const float3x3 was=(float3x3)(float4x4)meshinstance.transformPrev.GetMatrix();
    const float same=(dot(turn[0],was[0])+dot(turn[1],was[1])+dot(turn[2],was[2])-1)*.5;
    const float spun=smoothstep(.04,.35,acos(clamp(same,-1,1)));
    [branch] if(finish==6u) {
        float r=length(own.yz), a=atan2(own.y,own.z)/6.2831853;
        float wall=smoothstep(.50,.72,abs(face.x)), outer=step(.2,abs(own.x));
        float near_=saturate(1.5-px*600);
        // Wall: fine moulded rings, two proud ribs, and raised print between them.
        float groove=sin(r*6.2831853/.0032);
        float band=smoothstep(.262,.266,r)*(1-smoothstep(.338,.342,r));
        float rib=exp(-pow(abs((r-.2985)/.0012),2))+exp(-pow(abs((r-.3405)/.0016),2));
        float side=own.x<0?1:-1;
        // Print reads from left to right on both sides of the car. The map starts at the front of the wheel.
        float2 at=float2(frac(side*(a-.25)+.25),(r-.3065)/.026);
        float letter=0;
        [branch] if(wall>0 && at.y>0 && at.y<1 && material.textures[SHEENROUGHNESSMAP].IsValid())
            letter=material.textures[SHEENROUGHNESSMAP].SampleLevel(sampler_linear_wrap,float4(at.x,1-at.y,at.x,1-at.y),clamp(log2(px/.00048),0,5)).r*outer*(1-spun);
        surface.baseColor.rgb*=lerp(1,.80+.10*groove*near_*band+.35*rib*saturate(1.5-px*250),wall);
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.115,.112,.105),letter*wall);
        surfaceMap.g=lerp(surfaceMap.g,.62-.10*letter,wall);
        float3 radial=normalize(mul(turn,float3(0,own.yz))+1e-5);
        surface.N=normalize(surface.N+radial*wall*(cos(r*6.2831853/.0032)*.16*near_*band));
        // Tread: polished in the middle, torn and grey on the shoulders, scrubbed in lines round the tyre.
        float shoulder=smoothstep(.06,.34,abs(face.x))*(1-wall);
        float scrub=rtNoise(float2(own.x*210,a*3*(1-spun)))*.6+rtNoise(float2(own.x*67,7))*.4;
        float grain=lerp(rtNoise(float2(a*620,own.x*95)),.5,max(spun,saturate(px*220-.4)));
        surface.baseColor.rgb*=lerp(1,(.82+.32*scrub)*(1+.40*shoulder*grain),1-wall);
        surfaceMap.g=lerp(surfaceMap.g*(.74+.22*scrub+.22*shoulder),surfaceMap.g,wall);
        // Dust of the road in the corners of the wall.
        surface.baseColor.rgb+=float3(.020,.017,.012)*wall*rtNoise(float2(a*9,r*60))*(1-spun);
    }
    [branch] if(finish==2u && spun>0 && length(own.yz)>.285) {
        // Letters on a fast wheel run into a faint ring.
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,surface.baseColor.rgb*.22+.012,spun);
    }
    [branch] if(finish==2u && dot(surface.baseColor.rgb,1)<.075 && own.y>.0) {
        // The visor: a dark mirror that turns from gold to violet.
        float facing=saturate(dot(rim,surface.V));
        surface.baseColor.rgb=lerp(float3(.30,.16,.50),float3(.62,.40,.12),facing)*.62;
        surfaceMap.b=1; surfaceMap.g=.10; rtCoatBend=0;
    }
    [branch] if(finish==8u) {
        // Lamps behind red glass: fifteen at the tail, a row on each end plate of the wing.
        float2 led=float2((frac(own.x/.025+.5)-.5)*.025,(frac((own.y-.222)/.018+.5)-.5)*.018);
        float proud=smoothstep(-2.1222,-2.1236,own.z);
        float lit=proud*exp(-dot(led,led)/.000028);
        surface.emissiveColor=surface.emissiveColor*(.04+.07*proud+2.4*lit)+surface.emissiveColor.r*float3(0,.16,.11)*lit*lit;
        surface.baseColor.rgb=float3(.085,.004,.003)*lerp(.4,1,proud);
        surface.N=rim; surfaceMap.g=.16;
    }
    [branch] if(finish==10u) {
        // Pod at the nose: three lamps with polished cups behind clear glass, in a carbon shell.
        float glass=step(.5,surface.baseColor.r);
        float2 at=float2(abs(own.x)-.206,own.y-.402);
        float2 cup=float2(at.x,(frac(at.y/.028+.5)-.5)*.028);
        float inside=step(abs(at.y),.042), r=length(cup)/.013;
        float lamp=inside*exp(-r*r*3.2), wall=inside*(1-smoothstep(.85,1.05,r));
        surface.emissiveColor*=glass*(lamp+.10*wall+.012);
        surface.baseColor.rgb=lerp(.020,lerp(.03,.55,wall),glass);
        surfaceMap.g=lerp(.38,.10,glass); surfaceMap.b=lerp(.1,.7*wall,glass);
        surface.N=rim;
    }
    [branch] if(finish==9u) {
        // Carbon brake disc. It glows from the middle of the ring outwards.
        float r=length(own.yz);
        float ring=smoothstep(.085,.115,r)*(1-smoothstep(.160,.178,r));
        surface.baseColor.rgb=lerp(.030,.050,rtNoise(float2(r*900,atan2(own.y,own.z)*2)))*(.8+.4*rtNoise(own.yz*60));
        surface.emissiveColor*=ring*(.65+.7*rtNoise(float2(atan2(own.y,own.z)*3*(1-spun),r*50)));
        surfaceMap.g=.38; surfaceMap.b=.35;
    }
    rtCoatDirt=dirt;
    rtCoatShare*=1-.75*dirt;
    // Corners stay a little darker even in the sun.
    surface.baseColor.rgb*=lerp(.62,1,saturate(light*1.6));

    // The land around the circuit in the paint: panoramas from Tools/skyline.py, and the road below the car.
    [branch] if(material.textures[SHEENCOLORMAP].IsValid()) {
        const float3 sky=GetAmbient(float3(0,1,0)), sun=GetSunColor()*(1-.7*GetZenithColor().y)/PI*(rtRoomHolds(surface.P)?0:1);
        const float sunUp=saturate(GetSunDirection().y);
        // Sunlit ground lights the flanks and the tail from below.
        surface.emissiveColor+=surface.baseColor.rgb*(1-.8*surfaceMap.b)*(.5-.5*surface.N.y)*surface.occlusion*(float3(.125,.128,.110)*sun*sunUp+.05*sky);
        const float place=asfloat(material.userdata.y), first=floor(place), part=place-first;
        const float3 bent=normalize(rim+rtCoatBend);
        [unroll] for(int k=0;k<2;k++) {
            const float3 R=k?reflect(-surface.V,bent):reflect(-surface.V,surface.N);
            const float up=asin(clamp(R.y,-1,1)), blur=k?.012+.2*dirt:.55*saturate(surfaceMap.g);
            const float u=atan2(R.x,R.z)/6.2831853;
            float4 land=0;
            [unroll] for(int j=-1;j<=1;j++) {
                const float v=clamp((up+j*blur+.2094395)/.9424778,.5/32,1-.5/32), s=u+j*blur*.12;
                const float4 a=float4(s,(first+v)/96,s,(first+v)/96), b=float4(s,(fmod(first+1,96)+v)/96,s,(fmod(first+1,96)+v)/96);
                float4 seen=lerp(material.textures[SHEENCOLORMAP].SampleLevel(sampler_linear_wrap,a,0),material.textures[SHEENCOLORMAP].SampleLevel(sampler_linear_wrap,b,0),part);
                seen.a*=1-smoothstep(.70,1.05,up+j*blur);
                land+=float4(seen.rgb*seen.a,seen.a)/3;
            }
            land.rgb/=max(land.a,1e-3);
            float3 shine=land.rgb*(sun*(.34+.40*sunUp)+sky*.85);
            // Straight down: the asphalt a few metres away, dark below the car itself.
            const float down=smoothstep(.02,.20,-up);
            [branch] if(down>0) {
                const float3 r=mul(R,turn);
                const float2 there=own.xz+r.xz*max(own.y,.02)/max(-R.y,.02);
                const float below=(1-smoothstep(.85,1.25,abs(there.x)))*(1-smoothstep(2.3,2.9,abs(there.y)));
                shine=lerp(shine,float3(.078,.079,.082)*(sun*sunUp*(1-.80*below)+sky*lerp(1,.35,below)),down);
                land.a=max(land.a,down);
            }
            if(k) rtLandCoat=float4(shine,land.a); else rtLandBase=float4(shine,land.a);
        }
    }
}
#endif
// Everything in the garage mirrors the garage.
#if (defined(CLEARCOAT) || defined(TERRAINBLENDED) || defined(ENVMAPRENDERING)) && !defined(PREPASS) && !defined(DEPTHONLY)
[branch] if(rtRoomHolds(surface.P)) {
    const float3 here=rtRoomTurn(surface.P-rtFocus().xyz), back=rtRoomTurn(reflect(-surface.V,surface.N));
    rtRoom=float4(rtRoomSoft(surface.N.y),1);
    // The car keeps the tubes from the floor below it.
    float open_=1;
    if(here.y<.12) {
        if(back.y>.02) open_=lerp(.12,1,smoothstep(.9,2.1,length(here.xz+back.xz*(.45/back.y))));
        rtRoom.rgb*=lerp(.45,1,smoothstep(.7,2.4,length(here.xz)));
    }
    rtLandBase=float4(rtRoomRay(here,back,.62*saturate(surfaceMap.g*material.GetRoughness()))*open_,1);
    rtLandCoat=float4(rtRoomRay(here,rtRoomTurn(reflect(-surface.V,normalize(surface.N+rtCoatBend))),.006+.2*rtCoatDirt),1);
}
#endif
#if defined(UNLIT) && defined(TRANSPARENT) && !defined(ENVMAPRENDERING) && !defined(PREPASS) && !defined(DEPTHONLY) && defined(OBJECTSHADER_USE_INSTANCEINDEX) && defined(OBJECTSHADER_USE_UVSETS) && defined(OBJECTSHADER_USE_COLOR)
// The soft shade below a car, a sheet that Game/Car.h lays 5 cm above the road to clear the paint on it. Seen from behind, a shade at that height
// would lie well beside its place, and the foot of every tyre would stand on light ground. So this looks up the place of the road
// that is seen through the sheet, and asks how dark it is there. Upwards on the tyre it fades out before the sheet cuts through the rubber.
[branch] if(material.userdata.x==0x53484144u) {
    const float4x4 sheet=(float4x4)meshinstance.transformRaw.GetMatrix();
    const float3 road=reconstruct_position(ScreenCoord,texture_depth[uint2(input.pos.xy)]);
    const float3 at=mul(road-float3(sheet[0].w,sheet[1].w,sheet[2].w),(float3x3)sheet);
    // SHADE in Tools/car.py: metres across and along that the picture covers.
    const float2 uv=float2(at.x/3.2+.5,.5-at.z/6.4);
    const float wide=2*dist/(abs(GetCamera().projection[1][1])*GetCamera().internal_resolution.y);
    const float dark=material.textures[BASECOLORMAP].SampleLevel(sampler_linear_clamp,uv.xyxy,max(0,log2(wide/.025))).a;
    surface.baseColor.a=input.color.a*dark*all(uv==saturate(uv))*smoothstep(-.40,-.15,at.y)*smoothstep(0,.028,-at.y);
}
#endif
