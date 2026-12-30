#if !defined(UNLIT) && !defined(WATER) && !defined(TRANSPARENT) && !defined(ANISOTROPIC) && !defined(CARTOON) && !defined(CLEARCOAT) && !defined(INTERIORMAPPING) && !defined(PARALLAXOCCLUSIONMAPPING) && !defined(PLANARREFLECTION) && !defined(SHEEN) && !defined(TERRAINBLENDED)
[branch] if(material.userdata.x==0x5241494cu) {
    float3 world=surface.P;
    float2 mark=world.xz+world.y*float2(.4,.8);
    float pit=rtNoise(mark*24);
    float grime=rtNoise(mark*.69);
    float paintMask=smoothstep(.56,.73,surface.baseColor.g);
    float wear=smoothstep(.36,.69,grime)*smoothstep(.52,.77,pit);
    surface.baseColor.rgb*=lerp(.75,1.07,pit)*lerp(.77,1.04,grime)*(1-.73*paintMask*wear);
    surfaceMap.g=lerp(.65,.98,abs(surface.N.y));
}
#ifdef OBJECTSHADER_USE_UVSETS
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
}
[branch] if (material.userdata.x==0x41535048u) {
    float2 roadP=surface.P.xz;
    float2 roadUV=float2(.81*roadP.x+.586*roadP.y,.81*roadP.y-.586*roadP.x)/4.64;
    roadUV+=.28*rtWarp(roadP/3.8);
    float wear=smoothstep(.25,.75,rtNoise(roadP/5.7)+.36*(rtNoise(roadP/1.6)-.5));
    float3 repair=material.textures[BASECOLORMAP].Sample(sampler_objectshader,roadUV.xyxy).rgb;
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,repair*.66,.14+.76*wear);
    float patch=smoothstep(.67,.705,rtNoise(roadP/6.8)+.09*rtNoise(roadP/.54));
    surface.baseColor.rgb*=1-.24*patch;
    surfaceMap.g=saturate(surfaceMap.g+.095*(wear-.5)-.07*patch);
}
#endif
[branch] if ((material.userdata.x & 0x80000000u) != 0) {
    float3 P=surface.P, N=normalize(surface.N), tint=surface.baseColor.rgb;
    float2 xy=P.xz+float2(.31,-.46)*P.y;
    float2 warp=rtWarp(xy/38);
    float regional=rtNoise(xy/155+warp*.35);
    float patchiness=rtNoise(xy/18+warp*.65);
    float fine=rtNoise(xy/3.6+warp);
    float variation=.48*regional+.34*patchiness+.18*fine;
    float3 q=P+float3(warp.x,patchiness-.5,warp.y)*1.6;
    float cliff=smoothstep(.13,.50,1-N.y+(patchiness-.5)*.19+(fine-.5)*.09);
    float shore=1-smoothstep(1.1,8,P.y+(variation-.5)*10);
    float snow=smoothstep(.32,.74,min(tint.r,tint.b)+(patchiness-.5)*.27)*smoothstep(80,265,P.y);
    float4 coverage=float4(cliff,1-cliff,0,0)*(1-shore)*(1-snow);
    coverage.z=shore*(1-snow);
    coverage.w=snow;
    float farMix=smoothstep(35,460,dist);
    // World-space features stay fixed as fine texture detail fades into mipmaps.
    float basin=rtNoise(P.xz/230+warp*.22);
    float drainage=rtNoise(P.xz/56+float2(basin,-basin)*1.6);
    float dry=saturate(.48*basin+.52*drainage+dot(N.xz,float2(.29,-.32))+.00025*P.y);
    // Independent oblique projections break up bands on steep walls.
    float2 faceA=float2(.8*P.x+.6*P.z, P.y+.24*P.z);
    float2 faceB=float2(.6*P.x-.8*P.z, P.y-.31*P.x);
    float mineral=.52*rtNoise(faceA/49+warp*.83)+.48*rtNoise(faceB/27-warp*.62);
    float macroMix=smoothstep(28,240,dist);
    // Derivatives must be taken before branching on material coverage.
    float3 dqdx=ddx(q),dqdy=ddy(q);
    LayerSample stone=(LayerSample)0, grass=(LayerSample)0, gravel=(LayerSample)0, ice=(LayerSample)0;
    [branch] if(cliff>0 || dist<155) stone=projectLayerGrad(material.userdata.x,q/2.7,N,dqdx/2.7,dqdy/2.7);
    [branch] if(cliff<1) grass=projectLayerGrad(material.userdata.y,q/15,N,dqdx/15,dqdy/15);
    [branch] if(shore>0 || dist<155) gravel=projectLayerGrad(material.userdata.z,q/2.5,N,dqdx/2.5,dqdy/2.5);
    [branch] if(snow>0) ice=projectLayerGrad(material.userdata.w,q/2,N,dqdx/2,dqdy/2);
    // Retain medium-sized fractures and drifts after the close maps mip out.
    // Two extra color reads, with no new texture allocations.
    float2 rockUV=float2(.79*P.x+.61*P.z,P.y+.38*P.x-.41*P.z)/87+warp*.075;
    float2 driftUV=float2(P.x+.47*P.z-.18*P.y,P.z-.47*P.x+.55*P.y)/61+warp*.12;
    float4 fracture=bindless_textures[NonUniformResourceIndex(descriptor_index(material.userdata.x & 65535u))].Sample(sampler_aniso_wrap,rockUV);
    float4 drift=bindless_textures[NonUniformResourceIndex(descriptor_index(material.userdata.w & 65535u))].Sample(sampler_aniso_wrap,driftUV);
    float mountain=smoothstep(115,670,dist);
    stone.albedo=lerp(stone.albedo,fracture.rgb*fracture.rgb,.46*mountain);
    ice.albedo=lerp(ice.albedo,drift.rgb*drift.rgb,.43*mountain);
    float breakup=(fracture.a-.5)*.52+(drift.a-.5)*.33+(mineral-.5)*.38;
    float deposit=saturate(snow+mountain*snow*(1-snow)*(breakup*3+N.y-.76));
    coverage.xy=float2(cliff,1-cliff)*(1-shore)*(1-deposit);
    coverage.w=deposit;
    float4 w=rtHeightWeights(coverage,float4(stone.height,grass.height,gravel.height,ice.height),lerp(.33,.75,farMix));
    float wetness=1-smoothstep(.1,2.1,P.y+(fine-.5)*.7);
    float3 meadow=grass.albedo*lerp(float3(.57,.91,.76),float3(1.05,1.02,.72),variation);
    meadow*=lerp(1,lerp(float3(.61,.80,.72),float3(1.44,1.13,.81),dry),macroMix);
    stone.albedo*=lerp(1,lerp(float3(.81,.86,.91),float3(1.14,1.12,1.09),mineral),macroMix);
    // Break up polished-looking cliffs with a second world-space fracture scale.
    LayerSample ledge=(LayerSample)0;
    [branch] if(cliff>0) ledge=projectLayerGrad(material.userdata.x,q/19.5,N,dqdx/19.5,dqdy/19.5);
    float cavity=saturate((.53-ledge.height)*1.65+(.47-stone.height)*.65);
    stone.albedo=lerp(stone.albedo,ledge.albedo,.24+.13*farMix)*(1-.32*cavity);
    stone.bump=stone.bump*1.21+ledge.bump*(.72+.53*farMix);
    stone.rough=clamp(.74+.24*stone.rough+.045*cavity,.78,1);
    stone.ao*=lerp(1,ledge.ao,.65)*(1-.48*cavity);
    // Reuse the oblique color projection for directional rock facets.
    float4 outcrop=bindless_textures[NonUniformResourceIndex(descriptor_index((material.userdata.x >> 16u) & 32767u))].Sample(sampler_aniso_wrap,rockUV);
    float2 slope=outcrop.xy*2-1;
    float3 facet=float3(.79*slope.x+.38*slope.y,slope.y,.61*slope.x-.41*slope.y);
    stone.bump+=mountain*(facet-dot(facet,N)*N)*1.15;
    float fissure=mountain*saturate((.52-fracture.a)*1.9+.58*(1-outcrop.a));
    stone.albedo*=1-.36*fissure;
    stone.ao*=1-.45*fissure;
    // Fine turf and exposed soil on low ground, fading before subpixel aliasing.
    float turf=(1-smoothstep(22,150,dist))*w.y;
    float grit=rtNoise(xy/.64+warp*.72);
    float worn=smoothstep(.55,.85,.52*fine+.28*patchiness+.2*grit);
    meadow*=1+turf*(.62*(grit-.5)+.42*(stone.height-.5));
    meadow=lerp(meadow,gravel.albedo*float3(.79,.69,.52),turf*worn*.54);
    grass.bump+=turf*(.48*gravel.bump+.32*stone.bump);
    grass.ao*=1-.32*turf*(1-grit);
    float gust=rtNoise(P.xz/float2(18,6)+GetTime()*float2(.24,.095)+warp);
    float mow=sin(dot(P.xz,float2(.32,.51))+3*warp.x);
    meadow*=1+.095*(gust-.5)+.041*mow*smoothstep(.45,.8,dry);
    float3 ground=stone.albedo*w.x+meadow*w.y+gravel.albedo*w.z*(.96-.45*wetness)+(ice.albedo*.78+.20)*w.w;
    float3 bump=stone.bump*w.x+grass.bump*w.y+gravel.bump*w.z+ice.bump*w.w;
    bump *= 1 + .32*w.x + .18*w.z;
    float3 relief=float3(warp.x,mineral-.5,warp.y);
    relief+=mountain*float3(fracture.a-.5,breakup,drift.a-.5)*.48;
    bump+=(relief-N*dot(N,relief))*macroMix*(.38*w.x+.12*w.y+.14*w.w);
    surface.N=normalize(N+bump*lerp(1.12,.62,farMix));
    surface.baseColor.rgb=lerp(ground,tint,lerp(.10,.22,farMix)*(1-shore))*(.76+.48*variation);
    // Broken shadows over pasture and ridges. No volumetric ray marching.
    float2 cloudP=(P.xz+P.y*float2(.63,-.41)-GetTime()*float2(6,1.4))/410;
    float shade=smoothstep(.48,.79,rtNoise(cloudP)*.77+.23*rtNoise(cloudP*3.4));
    surface.baseColor.rgb*=lerp(float3(1,1,1),float3(.68,.73,.81),shade);
    surfaceMap.g=clamp(dot(w,float4(stone.rough,grass.rough,gravel.rough,ice.rough))*(1-.57*wetness),.17,1);
    surfaceMap.r=lerp(1,dot(w,float4(stone.ao,grass.ao,gravel.ao,ice.ao)),.83);
}
#endif
