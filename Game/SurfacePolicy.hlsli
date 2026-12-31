#if !defined(UNLIT) && !defined(WATER) && !defined(TRANSPARENT) && !defined(ANISOTROPIC) && !defined(CARTOON) && !defined(CLEARCOAT) && !defined(INTERIORMAPPING) && !defined(PARALLAXOCCLUSIONMAPPING) && !defined(PLANARREFLECTION) && !defined(SHEEN) && !defined(TERRAINBLENDED)
// Mood values set by Game/Mood.h: x wetness, y cloud shadow strength, z night.
float3 rtMood=GetZenithColor();
// Baked masks cover the 5 km square around the lake. Row 0 is the northern edge.
float2 reliefUV=(float2(surface.P.x,-surface.P.z)/5000+.5)*(1023./1024.)+.5/1024.;
bool charted=all(abs(surface.P.xz)<2495);
[branch] if(material.userdata.x==0x524f434bu) {
    // Loose blocks match the walls they fell from.
    float tone=dot(surface.baseColor.rgb,float3(.30,.52,.18));
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,tone*float3(1.42,1.45,1.48),.9)*(1-.35*rtMood.x);
    float moss=smoothstep(.62,.9,surface.N.y+.35*(rtNoise(surface.P.xz*2.3)-.5));
    surface.baseColor.rgb*=lerp(float3(1,1,1),float3(.60,.74,.42),moss*.7);
}
[branch] if(material.userdata.x==0x5255424cu) {
    // Fresh talus has the pale grey of the scree below it.
    float tone=dot(surface.baseColor.rgb,float3(.30,.52,.18));
    surface.baseColor.rgb=tone*float3(1.36,1.38,1.40)*(1-.35*rtMood.x);
}
[branch] if(material.userdata.x==0x4e454544u) {
    // A waxy needle shines on its own. A few metres away they point everywhere, and the crown has no glare.
    // A flat spray of them would otherwise flash like a mirror against the light.
    // Every leaf keeps the outward normal of its crown. The engine turns back faces, which would darken half of them.
#if !defined(PREPASS) && !defined(DEPTHONLY)
    if(material.userdata.y==1 && !is_frontface) surface.N=-surface.N;
#endif
    surfaceMap.a*=lerp(.6,.05,smoothstep(3,30,dist));
    surfaceMap.g=max(surfaceMap.g,lerp(.6,.95,smoothstep(3,30,dist)));
}
[branch] if(material.userdata.x==0x54524545u) {
    surfaceMap.a*=.15;
    // Tools/trees.py baked the normals of the modelled tree into each view: along the card, up and towards the front.
    [branch] if(material.textures[ANISOTROPYMAP].IsValid()) {
        float3 bump=material.textures[ANISOTROPYMAP].Sample(sampler_objectshader,uvsets.xyxy).rgb*2-1;
        float2 along=normalize(surface.T.xz+1e-5), front=float2(-along.y,along.x);
        bump.z=abs(bump.z)*(dot(front,surface.V.xz)<0?-1:1);
        surface.N=normalize(float3(along.x*bump.x+front.x*bump.z,bump.y+.15,along.y*bump.x+front.y*bump.z));
    }
    // Far crowns merge into one canopy colour. Single trees two kilometres away are finer than the eye resolves.
    float blend=smoothstep(350,1400,dist);
    float light=dot(surface.baseColor.rgb,float3(.30,.52,.18))/.030;
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.036,.054,.028)*lerp(1,clamp(light,.4,1.8),.45),blend*.75);
    surface.N=normalize(lerp(surface.N,float3(0,1,0),blend*.5));
}
[branch] if(material.userdata.x==0x47524153u) {
#if !defined(PREPASS) && !defined(DEPTHONLY)
    if(!is_frontface) surface.N=-surface.N;
#endif
    // Blades follow the slow colour changes of the terrain below, so grass and ground meet without a border.
    float2 xy=surface.P.xz+float2(.31,-.46)*surface.P.y;
    float2 warp=rtWarp(xy/38);
    float variation=.58*rtNoise(xy/155+warp*.35)+.42*rtNoise(xy/18+warp*.65);
    surface.baseColor.rgb*=lerp(float3(.70,.90,.92),float3(1.26,1.10,.98),variation)*(.80+.40*variation);
    float basin=rtNoise(surface.P.xz/230+warp*.22);
    float dry=saturate(.48*basin+.52*rtNoise(surface.P.xz/56+float2(basin,-basin)*1.6)+.00025*surface.P.y);
    surface.baseColor.rgb*=lerp(1,lerp(float3(.61,.80,.72),float3(1.44,1.13,.81),dry),smoothstep(28,240,dist));
    [branch] if(charted) {
        float litter=smoothstep(.12,.75,material.textures[SHEENCOLORMAP].IsValid()?material.textures[SHEENCOLORMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0).b:0);
        surface.baseColor.rgb*=lerp(float3(1,1,1),float3(.62,.66,.70),litter);
    }
    // Wind shows as light bands that run across the field.
    surface.baseColor.rgb*=1+.034*min(GetWeather().wind.speed,8)*rtBreeze(surface.P.xz+warp*4,GetTime());
    surface.N=normalize(lerp(surface.N,float3(0,1,0),smoothstep(12,90,dist)*.8));
    surfaceMap.a*=lerp(1,.1,smoothstep(3,30,dist));
    surface.baseColor.rgb*=1-.25*rtMood.x;
}
[branch] if(material.userdata.x==0x464c4147u) {
#if !defined(PREPASS) && !defined(DEPTHONLY)
    // Thin cloth glows when the sun stands behind it. Light that comes through takes on more of the colour.
    float3 sun=GetSunDirection();
    float facing=dot(surface.N,sun);
    [branch] if(facing<0) {
        surface.N=normalize(surface.N-2*facing*sun);
        surface.baseColor.rgb*=.62*lerp(1,surface.baseColor.rgb/max(max(surface.baseColor.r,max(surface.baseColor.g,surface.baseColor.b)),.02),.35);
    }
#endif
    surface.baseColor.rgb*=1-.25*rtMood.x;
}
[branch] if(material.userdata.x==0x5241494cu) {
    float3 world=surface.P;
    // Lay the grain flat on walls. One slanted projection smears it into stripes on some headings.
    float2 along=normalize(float2(-surface.N.z,surface.N.x)+1e-5);
    float2 mark=abs(surface.N.y)>.7?world.xz:float2(dot(world.xz,along),world.y);
    // Grain in three sizes, each gone before it gets finer than a pixel. One size alone looks like a mosaic.
    float3 seen=1-smoothstep(.25,.9,dist*.0011*float3(21,67,190));
    float2 cross_=float2(.8*mark.x-.6*mark.y,.6*mark.x+.8*mark.y);
    float pit=.5+dot(float3(rtNoise(mark*21),rtNoise(cross_*67),rtNoise(mark.yx*190))-.5,float3(.38,.55,.55)*seen);
    float grime=rtNoise(mark*.69);
    float paintMask=smoothstep(.56,.73,surface.baseColor.g);
    float wear=smoothstep(.36,.69,grime)*smoothstep(.52,.77,pit);
    surface.baseColor.rgb*=lerp(.75,1.07,pit)*lerp(.77,1.04,grime)*(1-.26*paintMask*wear);
    surfaceMap.g=lerp(.65,.98,abs(surface.N.y));
}
#ifdef OBJECTSHADER_USE_UVSETS
[branch] if(material.userdata.x==0x434f4e43u) {
    // Rain runs down the face, so streaks keep their place along the wall however far it leans.
    float3 face=normalize(input.nor);
    float level=dot(face.xz,face.xz), wall=smoothstep(.25,.6,level), up=uvsets.y*2.71;
    float2 foot=surface.P.xz+face.xz*(face.y/max(level,.1))*up;
    float drip=.60*rtNoise(foot*1.7+up*.05)+.40*rtNoise(foot*5.9+up*.13);
    float cloud=.6*rtNoise(foot*.21+up*.27)+.4*rtNoise(foot*.83-up*.61);
    surface.baseColor.rgb*=lerp(.76,1.12,cloud);
    float rain=input.color.r/max(material.GetBaseColor().r,.01)>.98?.42:.12;
    surface.baseColor.rgb*=1-rain*wall*smoothstep(.50,.78,drip)*lerp(.35,1,saturate(up/3.4));
    // Splashed soil and algae above the ground.
    float soil=wall*(1-smoothstep(.05,1.1,up+1.1*(cloud-.5)+.5*(drip-.5)));
    surface.baseColor.rgb*=lerp(float3(1,1,1),float3(.50,.53,.40),soil);
    surface.baseColor.rgb*=1-.35*rtMood.x;
    surfaceMap.a*=.4;
}
[branch] if(material.userdata.x==0x4d41534fu) {
    // Masonry weathers in broad patches, with rain marks below ledges and lichen where it stays damp.
    float3 face=normalize(input.nor);
    float2 along=normalize(float2(-face.z,face.x)+1e-5), mark=float2(dot(surface.P.xz,along),surface.P.y);
    float wall=1-smoothstep(.5,.8,abs(face.y)), close_=1-smoothstep(70,240,dist);
    float cloud=.6*rtNoise(mark*.16)+.4*rtNoise(mark*.57+9);
    float drip=.62*rtNoise(mark*float2(1.1,.055))+.38*lerp(.5,rtNoise(mark*float2(3.9,.10)),close_);
    surface.baseColor.rgb*=lerp(.70,1.20,cloud)*(1-.36*wall*smoothstep(.50,.76,drip));
    float lichen=smoothstep(.58,.80,rtNoise(mark*.33+31))*lerp(.4,rtNoise(mark*6.1),close_);
    surface.baseColor.rgb*=lerp(float3(1,1,1),float3(.80,.86,.62),lichen*.8);
    surface.baseColor.rgb*=1-.38*rtMood.x;
}
[branch] if(material.userdata.x==0x434f4154u) {
    // Painted sheet and galvanised steel. Dust settles on top and rain leaves faint marks, so no face has one even colour.
    float3 face=normalize(input.nor);
    float2 along=normalize(float2(-face.z,face.x)+1e-5);
    // Vehicles use their own coordinates, or the dirt would slide over them.
    float2 mark=material.userdata.y==1?uvsets.xy*1.2:abs(face.y)>.7?surface.P.xz:float2(dot(surface.P.xz,along),surface.P.y);
    float wall=1-smoothstep(.5,.8,abs(face.y)), close_=1-smoothstep(50,170,dist);
    float cloud=.6*rtNoise(mark*.83)+.4*rtNoise(mark*3.3+5);
    float drip=lerp(.5,.62*rtNoise(mark*float2(4.7,.42))+.38*rtNoise(mark*float2(15,.9)),close_);
    // Vehicles are washed.
    float worn=material.userdata.y==1?.4:1;
    surface.baseColor.rgb*=lerp(1,lerp(.90,1.06,cloud)*(1-.13*wall*smoothstep(.54,.80,drip)),worn);
    float dust=worn*(.03+.20*saturate(face.y))*smoothstep(.35,.75,cloud);
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.29,.27,.235),dust);
    surfaceMap.g=saturate(surfaceMap.g*lerp(.82,1.22,cloud)+.2*dust);
    surface.baseColor.rgb*=1-.12*rtMood.x;
}
[branch] if(material.userdata.x==0x474c4153u) {
    // Recessed curtain plane behind the glass, offset by the view direction.
    float3 eyeRay=surface.V;
    float3 back=surface.P-eyeRay*.32/max(.27,abs(dot(surface.N,eyeRay)));
    float2 pane=uvsets.xy;
    float drape=1-smoothstep(.17,.29,pane.x+.15*dot(back.xz-surface.P.xz,float2(.74,.67)));
    float fold=.6+.26*sin((back.x+.63*back.z)*39);
    float ceiling=smoothstep(1.13,1.24,pane.y);
    float variation=rtNoise(back.xz*.51+floor(back.y/3));
    surface.baseColor.rgb=lerp(float3(.018,.028,.043),float3(.17,.112,.068),variation*ceiling);
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.51,.43,.34)*fold,drape);
    // Vertex red holds one random number per pane, so some rooms stay dark.
    float home=step(.42,input.color.r)*rtMood.z;
    surface.emissiveColor+=home*float3(1,.53,.21)*lerp(.9,2.6,frac(input.color.r*7.3))*(.35+.65*ceiling+.5*drape*fold);
}
[branch] if (material.userdata.x==0x41535048u) {
    float2 roadP=surface.P.xz;
    float2 roadUV=float2(.81*roadP.x+.586*roadP.y,.81*roadP.y-.586*roadP.x)/4.64;
    roadUV+=.28*rtWarp(roadP/3.8);
    float wear=smoothstep(.25,.75,rtNoise(roadP/5.7)+.36*(rtNoise(roadP/1.6)-.5));
    float3 repair=material.textures[BASECOLORMAP].Sample(sampler_objectshader,roadUV.xyxy).rgb;
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,repair*.66,.14+.76*wear);
    float patch=smoothstep(.67,.705,rtNoise(roadP/6.8)+.09*rtNoise(roadP/.54));
    // The scan is cracked everywhere. Keep that for old stretches and seal most of the road.
    // Car parks and forecourts are newer than the road.
    float old=material.userdata.y==1?0:smoothstep(.55,.70,rtNoise(roadP/33+7));
    float3 plain=material.textures[BASECOLORMAP].SampleLevel(sampler_objectshader,float4(.5,.5,.5,.5),9).rgb;
    surface.baseColor.rgb=max(surface.baseColor.rgb,plain*.74*(1-old));
    surface.baseColor.rgb*=1-.24*patch;
    surfaceMap.g=saturate(surfaceMap.g+.095*(wear-.5)-.07*patch);
    [branch] if(rtMood.x>0) {
        // Rain fills the wheel tracks and worn patches first.
        float pool=smoothstep(.52,.74,rtNoise(roadP/float2(7.4,5.1))*.72+.28*wear);
        surface.baseColor.rgb*=1-rtMood.x*lerp(.38,.55,pool);
        surfaceMap.g=lerp(surfaceMap.g,lerp(.42,.09,pool),rtMood.x);
        surface.N=normalize(lerp(surface.N,float3(0,1,0),rtMood.x*pool*.85));
    }
}
#endif
[branch] if ((material.userdata.x & 0x80000000u) != 0) {
    float3 P=surface.P, N=normalize(surface.N), tint=surface.baseColor.rgb;
    // Shares of the west, top and north projections. Rock structure uses these, so walls never stretch it.
    float3 side=pow(abs(N),6);
    side=max(side/(side.x+side.y+side.z)-.14,0);
    side/=side.x+side.y+side.z;
    float3 dPdx=ddx(P),dPdy=ddy(P);
    #define RT_SIDE(wide,tall) (side.x*rtNoise(P.zy/float2(wide,tall)+warp)+side.y*rtNoise(P.xz/float2(wide,wide)+warp)+side.z*rtNoise(P.xy/float2(wide,tall)-warp))
    float2 xy=P.xz+float2(.31,-.46)*P.y;
    float2 warp=rtWarp(xy/38);
    float regional=rtNoise(xy/155+warp*.35);
    float patchiness=rtNoise(xy/18+warp*.65);
    // Small grain must not come from the slanted plane above. On slopes that face its way it stretches into threads.
    float fine=RT_SIDE(3.6,3.6);
    float variation=.48*regional+.34*patchiness+.18*fine;
    float3 q=P+float3(warp.x,patchiness-.5,warp.y)*1.6;
    float4 chart=float4(.3,0,.3,.9);
    [branch] if(charted) chart=material.textures[SHEENCOLORMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0);
    // Distant walls take their shape from the baked map, because the mesh loses it to simplification.
    float2 cragUV=(float2(P.x,-P.z)/5000+.5)*(4095./4096.)+.5/4096.;
    float2 cragX=ddx(cragUV), cragY=ddy(cragUV);
    // It is a plan view, so the steepest faces rely on the side projections below instead.
    float carved=charted?smoothstep(110,360,dist)*(1-.7*smoothstep(.42,.72,1-N.y)):0;
    float4 crag=float4(.5,.5,.6,.5);
    [branch] if(carved>0 && material.textures[CLEARCOATNORMALMAP].IsValid()) {
        crag=material.textures[CLEARCOATNORMALMAP].SampleGrad(sampler_aniso_clamp,cragUV.xyxy,cragX.xyxy,cragY.xyxy);
        float2 lean=crag.rg*2-1;
        N=normalize(lerp(N,float3(lean.x,sqrt(saturate(1-dot(lean,lean))),lean.y),carved));
    }
    float cliff=smoothstep(.20,.46,1-N.y+(patchiness-.5)*.17+(fine-.5)*.09);
    float scree=saturate(chart.g*1.3+(patchiness-.5)*.55-.12)*(1-smoothstep(.40,.60,1-N.y))*smoothstep(12,40,P.y);
    float shore=1-smoothstep(1.1,8,P.y+(variation-.5)*10);
    float snow=smoothstep(.32,.74,min(tint.r,tint.b)+(patchiness-.5)*.27)*smoothstep(80,265,P.y)*(1-smoothstep(.44,.66,1-N.y+(fine-.5)*.16));
    float4 coverage=float4(cliff,1-cliff,0,0)*(1-shore)*(1-snow);
    coverage.xy*=1-scree;
    coverage.z=max(shore,scree)*(1-snow);
    coverage.w=snow;
    float farMix=smoothstep(35,460,dist);
    // World-space features stay fixed as fine texture detail fades into mipmaps.
    float basin=rtNoise(P.xz/230+warp*.22);
    float drainage=rtNoise(P.xz/56+float2(basin,-basin)*1.6);
    float dry=saturate(.48*basin+.52*drainage+dot(N.xz,float2(.29,-.32))+.00025*P.y);
    float mineral=RT_SIDE(38,38);
    float macroMix=smoothstep(28,240,dist);
    // Derivatives must be taken before branching on material coverage.
    float3 dqdx=ddx(q),dqdy=ddy(q);
    LayerSample stone=(LayerSample)0, grass=(LayerSample)0, gravel=(LayerSample)0, ice=(LayerSample)0;
    // Close maps repeat every three metres and average out far away. Read that average directly there.
    // The side-projected faces take over from there.
    float closeUp=1-smoothstep(150,260,dist);
    [branch] if(closeUp>0 && (cliff>0 || dist<155)) stone=projectLayerGrad(material.userdata.x,q/2.7,N,dqdx/2.7,dqdy/2.7);
    [branch] if(cliff<1) grass=projectLayerGrad(material.userdata.y,q/15,N,dqdx/15,dqdy/15);
    [branch] if(closeUp>0 && (shore>0 || scree>0 || dist<155)) gravel=projectLayerGrad(material.userdata.z,q/2.5,N,dqdx/2.5,dqdy/2.5);
    [branch] if(closeUp>0 && snow>0) ice=projectLayerGrad(material.userdata.w,q/2,N,dqdx/2,dqdy/2);
    LayerSample stoneMean=(LayerSample)0;
    [branch] if(closeUp<1) {
        uint3 ids=uint3(material.userdata.x,material.userdata.z,material.userdata.w);
        LayerSample means[3];
        [unroll] for(int k=0;k<3;++k) {
            float4 c=bindless_textures[NonUniformResourceIndex(descriptor_index(ids[k] & 65535u))].SampleLevel(sampler_linear_wrap,float2(.5,.5),16);
            float4 d=bindless_textures[NonUniformResourceIndex(descriptor_index((ids[k] >> 16u) & 32767u))].SampleLevel(sampler_linear_wrap,float2(.5,.5),16);
            means[k].albedo=c.rgb*c.rgb; means[k].bump=0; means[k].height=c.a; means[k].rough=d.b; means[k].ao=d.a;
        }
        stoneMean=means[0];
        #define RT_MEAN(a,b) a.albedo=lerp(b.albedo,a.albedo,closeUp); a.bump*=closeUp; a.height=lerp(b.height,a.height,closeUp); a.rough=lerp(b.rough,a.rough,closeUp); a.ao=lerp(b.ao,a.ao,closeUp);
        RT_MEAN(stone,means[0])
        RT_MEAN(gravel,means[1])
        RT_MEAN(ice,means[2])
    }
    // Retain medium-sized fractures and drifts after the close maps mip out.
    float2 driftUV=float2(P.x+.47*P.z-.18*P.y,P.z-.47*P.x+.55*P.y)/61+warp*.12;
    float4 fracture=float4(.45,.45,.45,.5);
    float3 broken=0;
    float hollow=0, shade=0, blocky=smoothstep(0,.45,cliff)*smoothstep(4,30,dist);
    float nearby=1-smoothstep(130,260,dist);
    [branch] if(blocky>0 && material.textures[SHEENROUGHNESSMAP].IsValid()) {
        fracture=0;
        [loop] for(int face=0;face<3;++face) {
            [branch] if(side[face]<=0) continue;
            float3 U=face==0?float3(0,0,1):float3(1,0,0), V=face==1?float3(0,0,1):float3(0,1,0);
            float2 at=float2(dot(P,U),dot(P,V)), ax=float2(dot(dPdx,U),dot(dPdx,V)), ay=float2(dot(dPdy,U),dot(dPdy,V));
            // The same tile twice, at different sizes and turned, so its repeat does not show.
            // Close by, a finer copy takes the place of the largest one.
            float4 large=0;
            [branch] if(nearby<1) large+=(1-nearby)*material.textures[SHEENROUGHNESSMAP].SampleGrad(sampler_aniso_wrap,(at/410+warp*.02+.37*face).xyxy,(ax/410).xyxy,(ay/410).xyxy);
            [branch] if(nearby>0) large+=nearby*material.textures[SHEENROUGHNESSMAP].SampleGrad(sampler_aniso_wrap,(at/23+warp*.1+.71*face).xyxy,(ax/23).xyxy,(ay/23).xyxy);
            float2 tilted=float2(.8*at.x-.6*at.y,.6*at.x+.8*at.y);
            float4 small=material.textures[SHEENROUGHNESSMAP].SampleGrad(sampler_aniso_wrap,(tilted/97-warp*.03).xyxy,
                (float2(.8*ax.x-.6*ax.y,.6*ax.x+.8*ax.y)/97).xyxy,(float2(.8*ay.x-.6*ay.y,.6*ay.x+.8*ay.y)/97).xyxy);
            float2 a=large.xy*4-2, b=small.xy*4-2;
            a+=.75*float2(.8*b.x+.6*b.y,.8*b.y-.6*b.x);
            broken+=side[face]*(U*a.x+V*a.y);
            hollow+=side[face]*(large.b-.6+.75*(small.b-.6));
            shade+=side[face]*(large.a-.5+.75*(small.a-.5));
            fracture+=side[face]*bindless_textures[NonUniformResourceIndex(descriptor_index(material.userdata.x & 65535u))].SampleGrad(sampler_linear_wrap,at/87+warp*.075,ax/87,ay/87);
        }
    }
    float4 drift=bindless_textures[NonUniformResourceIndex(descriptor_index(material.userdata.w & 65535u))].Sample(sampler_aniso_wrap,driftUV);
    float mountain=smoothstep(115,670,dist);
    stone.albedo=lerp(stone.albedo,fracture.rgb*fracture.rgb,.22*mountain);
    ice.albedo=lerp(ice.albedo,drift.rgb*drift.rgb,.43*mountain);
    float breakup=(fracture.a-.5)*.52+(drift.a-.5)*.33+(mineral-.5)*.38;
    float deposit=saturate(snow+mountain*snow*(1-snow)*(breakup*3+N.y-.76));
    coverage.xy=float2(cliff,1-cliff)*(1-shore)*(1-scree)*(1-deposit);
    coverage.z=max(shore,scree)*(1-deposit);
    coverage.w=deposit;
    // Bedding dips and folds like Tools/massif.py, so it crosses the skyline at an angle instead of ringing the mountain.
    float bed=P.y+.19*P.x-.11*P.z+150*rtNoise(P.xz/760)+34*rtNoise(P.xz/170)+1.6*fine;
    float pixel=max(fwidth(bed),.001);
    float thick=rtNoise(float2(bed/17,.37)), thin=rtNoise(float2(bed/3.7,P.x/310));
    float thinFade=1-smoothstep(.9,3.2,pixel);
    // Most faces are massive. Bedding shows on a few and fades with distance, or the range looks stacked.
    float bedded=smoothstep(.52,.86,rtNoise(P.xz/210+float2(P.y/160,0)+warp*.3))*lerp(1,.45,mountain);
    float layerTone=((thick-.5)*.30+(thin-.5)*.30*thinFade)*lerp(.12,1,bedded);
    float layerEdge=(rtNoise(float2((bed+.55)/3.7,P.x/310))-rtNoise(float2((bed-.55)/3.7,P.x/310)))*thinFade
                   +(rtNoise(float2((bed+2.6)/17,.37))-rtNoise(float2((bed-2.6)/17,.37)))*1.25;
    layerEdge*=lerp(.10,.8,bedded);
    float4 w=rtHeightWeights(coverage,float4(stone.height,grass.height,gravel.height,ice.height),lerp(.33,.75,farMix));
    float wetness=1-smoothstep(.1,2.1,P.y+(fine-.5)*.7);
    // The source photo is dry upland. Shift it toward lush alpine pasture.
    float turfTone=dot(grass.albedo,float3(.34,.46,.20));
    grass.albedo=lerp(grass.albedo,turfTone*float3(.78,1.16,.33),.72);
    float3 meadow=grass.albedo*lerp(float3(.66,.93,.80),float3(1.10,1.03,.80),variation);
    meadow*=lerp(1,lerp(float3(.61,.80,.72),float3(1.44,1.13,.81),dry),macroMix);
    // Turn the brown scan into pale limestone. Keep only its light and dark pattern.
    float stoneTone=dot(stone.albedo,float3(.30,.52,.18));
    stone.albedo=lerp(stone.albedo*1.25,stoneTone*float3(1.24,1.32,1.40),.95);
    // Slow regional shift between blue-grey and warm grey faces.
    stone.albedo*=lerp(float3(.82,.88,.95),float3(1.10,1.08,1.03),lerp(.5,mineral,macroMix)*.55+.45*regional);
    stone.albedo*=1+layerTone;
    // Ochre stains below overhangs and dark water streaks that follow the fall line.
    [branch] if(cliff>0) {
        float ochre=smoothstep(.60,.86,RT_SIDE(23,23)*.66+.34*thick)*cliff;
        stone.albedo*=lerp(float3(1,1,1),float3(1.17,.98,.70),ochre*.72);
        float streak=smoothstep(.55,.82,RT_SIDE(4.6,30));
        stone.albedo*=1-(.05+.42*chart.r)*streak*smoothstep(.42,.72,1-N.y);
    }
    // Break up polished-looking cliffs with a second world-space fracture scale.
    LayerSample ledge=(LayerSample)0;
    float ledgeUp=1-smoothstep(150,260,dist);
    [branch] if(cliff>0 && ledgeUp>0) ledge=projectLayerGrad(material.userdata.x,q/19.5,N,dqdx/19.5,dqdy/19.5);
    [branch] if(ledgeUp<1) {
        #define closeUp ledgeUp
        RT_MEAN(ledge,stoneMean)
        #undef closeUp
        #undef RT_MEAN
    }
    float cavity=saturate((.53-ledge.height)*1.65+(.47-stone.height)*.65);
    float ledgeTone=dot(ledge.albedo,float3(.30,.52,.18));
    stone.albedo=lerp(stone.albedo,lerp(ledge.albedo,ledgeTone*float3(.98,1.04,1.10),.8),.24+.13*farMix)*(1-.32*cavity);
    // The rock skin already carries metre-sized facets, so the maps only add grain.
    stone.bump=stone.bump*lerp(.82,.40,farMix)+ledge.bump*(.52+.10*farMix);
    stone.rough=clamp(.74+.24*stone.rough+.045*cavity,.78,1);
    stone.ao*=lerp(1,ledge.ao,.65)*(1-.48*cavity);
    // Light and shadow show the shape. Tone only darkens cracks, or far walls turn blotchy.
    stone.bump-=blocky*(broken-dot(broken,N)*N)*1.25;
    stone.albedo*=1+blocky*(clamp(.8*hollow,-.55,.10)+.22*shade);
    stone.ao*=1+blocky*clamp(.8*hollow,-.45,0);
    // Bedding planes catch light on their upper lip and shade the notch below.
    float3 lip=float3(0,1,0)-N*N.y;
    stone.bump-=lip*layerEdge*1.15;
    stone.ao*=1-.42*saturate(layerEdge*1.5);
    float fissure=mountain*saturate((.45-fracture.a)*1.6);
    stone.albedo*=1-.36*fissure;
    stone.ao*=1-.45*fissure;
    // Scree is a heap of blocks. Three sizes of them keep the slope rough from the kerb to the far shore.
    [branch] if(w.z>.02 && scree>.02 && material.textures[SHEENROUGHNESSMAP].IsValid()) {
        float3 lean=0; float hole=0, pale=0;
        static const float3 heap[3]={float3(5.3,1,0),float3(17,.75,.8),float3(63,.55,.6)};
        [unroll] for(int k=0;k<3;++k) {
            float2 turn=float2(cos(heap[k].z),sin(heap[k].z))/heap[k].x;
            float2 at=float2(dot(P.xz,turn),dot(P.xz,float2(-turn.y,turn.x)));
            float2 ax=float2(dot(dPdx.xz,turn),dot(dPdx.xz,float2(-turn.y,turn.x))), ay=float2(dot(dPdy.xz,turn),dot(dPdy.xz,float2(-turn.y,turn.x)));
            float4 rubble=material.textures[SHEENROUGHNESSMAP].SampleGrad(sampler_aniso_wrap,(at+warp*.04).xyxy,ax.xyxy,ay.xyxy);
            float2 tilt=(rubble.xy*4-2)*heap[k].y, dir=turn*heap[k].x;
            lean+=float3(dir.x*tilt.x-dir.y*tilt.y,0,dir.y*tilt.x+dir.x*tilt.y);
            hole+=(rubble.b-.6)*heap[k].y; pale+=(rubble.a-.5)*heap[k].y;
        }
        gravel.bump-=scree*(lean-dot(lean,N)*N)*.80;
        gravel.albedo*=1+scree*(clamp(.7*hole,-.60,.12)+.42*pale);
        gravel.ao*=1+scree*clamp(.8*hole,-.55,0);
    }
    // Fine turf and exposed soil on low ground, fading before subpixel aliasing.
    float turf=(1-smoothstep(22,150,dist))*w.y;
    float grit=.5;
    [branch] if(turf>0) grit=RT_SIDE(.64,.64);
    #undef RT_SIDE
    float worn=smoothstep(.55,.85,.52*fine+.28*patchiness+.2*grit);
    // Little light reaches the soil between the blades of Game/Meadow.h.
    float under=(1-smoothstep(150,350,dist))*smoothstep(.60,.77,N.y)*smoothstep(2,5,P.y);
    worn*=1-under;
    meadow*=1+turf*(.62*(grit-.5)+.42*(stone.height-.5));
    meadow=lerp(meadow,gravel.albedo*float3(.79,.69,.52),turf*worn*.54);
    meadow*=1-under*lerp(.46,.24,smoothstep(8,60,dist));
    grass.bump+=turf*(.48*gravel.bump+.32*stone.bump);
    grass.ao*=1-.32*turf*(1-grit);
    // Blades cover a grassy bank. With the sun low over it, the relief of the soil would show between them as fine slanting lines.
    grass.bump*=lerp(1,.3,under*smoothstep(.03,.14,1-N.y));
    float gust=rtNoise(P.xz/float2(18,6)+GetTime()*float2(.24,.095)+warp);
    float mow=sin(dot(P.xz,float2(.32,.51))+3*warp.x);
    meadow*=1+.095*(gust-.5)+.041*mow*smoothstep(.45,.8,dry)*smoothstep(.93,.98,N.y);
    // Needle litter and shade under closed forest, so distant stands read as one mass.
    meadow=lerp(meadow,dot(meadow,float3(.33,.34,.33))*float3(.46,.50,.33),smoothstep(.12,.75,chart.b)*.86);
    // Lake pebbles and scree are washed limestone, not orange sand.
    float pebble=dot(gravel.albedo,float3(.30,.52,.18));
    gravel.albedo=lerp(gravel.albedo,pebble*lerp(float3(1.32,1.27,1.16),float3(1.62,1.65,1.68),scree),.85);
    // Cracks stay dark and runnels stained even when the sun is straight behind the viewer.
    float carving=(.34+1.10*crag.b)*(.46+1.08*crag.a);
    stone.albedo*=lerp(1,carving,carved);
    gravel.albedo*=lerp(1,lerp(1,carving,.45),carved);
    float3 ground=stone.albedo*w.x+meadow*w.y+gravel.albedo*w.z*(.96-.45*wetness)+(ice.albedo*.78+.20)*w.w;
    // Distant forest is a surface of its own: one carpet of crowns that hides the ground beneath it.
    float canopy=smoothstep(.14,.44,chart.b+(patchiness-.5)*.20+(fine-.5)*.14)*farMix;
    float crownScale=lerp(1,2.1,smoothstep(900,2600,dist));
    float crowns=.62*rtNoise(P.xz/(6.1*crownScale)+warp)+.38*rtNoise(P.xz/(2.7*crownScale)-warp);
    ground=lerp(ground,float3(.036,.054,.028)*(.45+1.10*crowns)*lerp(float3(.86,.92,1.10),float3(1.16,1.06,.84),regional),canopy);
    float3 bump=stone.bump*w.x+grass.bump*w.y+gravel.bump*w.z+ice.bump*w.w;
    bump *= 1 + .10*w.x + .10*w.z;
    float2 tops=rtWarp(P.xz/(5.3*crownScale)+warp);
    bump=lerp(bump,float3(tops.x,0,tops.y)*1.5,canopy);
    N=normalize(lerp(N,float3(0,1,0),canopy*.28));
    float3 relief=float3(warp.x,mineral-.5,warp.y);
    relief+=mountain*float3(fracture.a-.5,breakup,drift.a-.5)*.48;
    bump+=(relief-N*dot(N,relief))*macroMix*(.38*w.x+.12*w.y+.14*w.w);
    surface.N=normalize(N+bump*lerp(1.12,.62,farMix));
    surface.baseColor.rgb=lerp(ground,tint,lerp(.08,.16,farMix)*(1-shore)*(1-w.x)*(1-scree)*(1-canopy))*(.80+.40*variation);
    surfaceMap.g=clamp(dot(w,float4(stone.rough,grass.rough,gravel.rough,ice.rough))*(1-.57*wetness),.17,1);
    surfaceMap.r=lerp(1,dot(w,float4(stone.ao,grass.ao,gravel.ao,ice.ao)),.83)*lerp(1,chart.a,.8);
    // Limestone is matt. Sun glints on normal-mapped grain would shimmer.
    surfaceMap.g=lerp(surfaceMap.g,1,.85*max(w.x,w.z)*(1-rtMood.x));
    surface.baseColor.rgb*=1-.30*rtMood.x*(1-w.w);
    surfaceMap.g*=1-.34*rtMood.x*(1-w.w);
}
// Mountain shadows beyond the last shadow map, plus drifting cloud shadows on everything outdoors.
[branch] if(material.textures[CLEARCOATMAP].IsValid()) {
    float sunlit=1;
    [branch] if(charted) sunlit=lerp(1,material.textures[CLEARCOATMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0).r,smoothstep(560,700,dist));
    float2 cloudP=(surface.P.xz+surface.P.y*float2(.63,-.41)-GetTime()*float2(6,1.4))/430;
    float overcast=smoothstep(.47,.77,rtNoise(cloudP)*.74+.26*rtNoise(cloudP*3.1));
    sunlit*=1-.52*rtMood.y*overcast;
    // Shade is lit by the blue sky, so it loses more red than blue.
    surface.baseColor.rgb*=lerp(float3(.13,.17,.25),float3(1,1,1),sunlit);
}
#endif
