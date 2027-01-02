#if !defined(UNLIT) && !defined(WATER) && !defined(TRANSPARENT) && !defined(ANISOTROPIC) && !defined(CARTOON) && !defined(CLEARCOAT) && !defined(INTERIORMAPPING) && !defined(PLANARREFLECTION) && !defined(SHEEN)
// The maple pass and the garage have a shader of their own, so that the lake circuit does not carry what it never shows. It is the kind of the
// engine for objects that blend into terrain, which is not used otherwise. Game/Mood.h chooses the materials, Tools/bodywork.cmake clears the kind.
#if defined(TERRAINBLENDED) || defined(ENVMAPRENDERING)
#define RT_GUEST
#endif
// Ground and roads have shaders of their own as well, in two more kinds that the engine offers and nothing uses. The block of the ground is by
// far the longest here, and grass, trees and buildings would pay for it in every pixel. Tools/bodywork.cmake turns those kinds into RT_GROUND.
#if !defined(RT_GROUND) || defined(ENVMAPRENDERING)
#define RT_THINGS
#endif
#if defined(RT_GROUND) || defined(ENVMAPRENDERING) || defined(PREPASS) || defined(DEPTHONLY)
#define RT_LAND
#endif
// Mood values set by Game/Mood.h: x wetness, y cloud shadow strength, z night.
float3 rtMood=GetZenithColor();
#ifdef RT_GUEST
// Inside the garage it is dry, and no cloud and no lamp of the road reaches in.
bool rtInside=rtRoomHolds(surface.P);
if(rtMood.x>3.5) rtMood.x-=4;
// The maple pass adds two to the wetness. Its leaves have turned.
float rtAutumn=step(1.5,rtMood.x);
rtMood.x-=2*rtAutumn;
if(rtInside) {rtMood=0; rtRoom=float4(rtRoomSoft(surface.N.y),1);}
#else
static const bool rtInside=false;
static const float rtAutumn=0;
#ifdef PARALLAXOCCLUSIONMAPPING
// Panes are the same on every circuit.
if(rtMood.x>3.5) rtMood.x-=4;
if(rtMood.x>1.5) rtMood.x-=2;
#endif
#endif
// Autumn colours of a wood from above: dark cedars, then gold, orange and red. v runs from 0 to 1.
#define RT_FOLIAGE(v) lerp(lerp(lerp(float3(.026,.040,.016),float3(.165,.100,.021),smoothstep(.33,.45,v)),float3(.175,.060,.012),smoothstep(.47,.57,v)),float3(.115,.019,.010),smoothstep(.60,.70,v))
// Baked masks cover the 5 km square around the lake. Row 0 is the northern edge.
float2 reliefUV=(float2(surface.P.x,-surface.P.z)/5000+.5)*(1023./1024.)+.5/1024.;
bool charted=all(abs(surface.P.xz)<2495) && !rtInside;
#ifdef RT_THINGS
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
[branch] if(material.userdata.x==0x50454f50u) {
    // Shirt and cap are grey in the picture and take the colour of the object. Skin, hair, trousers and shoes keep theirs.
    // The cells are laid out in Tools/figures.py.
    float2 cell=uvsets.xy;
    bool dyed=all(cell<.5) || (cell.x>.875 && cell.y>.75 && cell.y<.875);
    if(!dyed) surface.baseColor.rgb/=max(input.color.rgb,.02);
    surface.baseColor.rgb*=1-.25*rtMood.x;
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
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.036,.054,.028)*lerp(1,clamp(light,.4,1.8),.45),blend*.75*(1-rtAutumn));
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
    // Here and below: noise that is multiplied by nothing is not worked out. Patterns are the costliest part of this file.
    [branch] if(dist>28) {
        float basin=rtNoise(surface.P.xz/230+warp*.22);
        float dry=saturate(.48*basin+.52*rtNoise(surface.P.xz/56+float2(basin,-basin)*1.6)+.00025*surface.P.y);
        surface.baseColor.rgb*=lerp(1,lerp(float3(.61,.80,.72),float3(1.44,1.13,.81),dry),smoothstep(28,240,dist));
    }
    // Withered blades between green ones.
    surface.baseColor.rgb*=lerp(float3(1,1,1),lerp(float3(1.20,.98,.66),float3(1.95,1.22,.62),smoothstep(.35,.7,variation)),rtAutumn);
    [branch] if(charted) {
        float litter=smoothstep(.12,.75,material.textures[SHEENCOLORMAP].IsValid()?material.textures[SHEENCOLORMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0).b:0);
        surface.baseColor.rgb*=lerp(float3(1,1,1),lerp(float3(.62,.66,.70),float3(1.35,.66,.40),rtAutumn),litter);
    }
    // Wind shows as light bands that run across the field.
    surface.baseColor.rgb*=1+.034*min(GetWeather().wind.speed,8)*rtBreeze(surface.P.xz+warp*4,GetTime());
    surface.N=normalize(lerp(surface.N,float3(0,1,0),smoothstep(12,90,dist)*.8));
    surfaceMap.a*=lerp(1,.1,smoothstep(3,30,dist));
    surface.baseColor.rgb*=1-.25*rtMood.x;
}
#ifdef RT_GUEST
[branch] if(material.userdata.x==0x4c454146u) {
    // A falling leaf turns too fast for the normals of its mesh.
#if !defined(PREPASS) && !defined(DEPTHONLY)
    float3 flat=cross(ddx(surface.P),ddy(surface.P));
    flat=dot(flat,flat)>1e-16?normalize(flat):float3(0,1,0);
    if(dot(flat,surface.V)<0) flat=-flat;
    float behind=material.userdata.z==0?saturate(-dot(flat,GetSunDirection())):0;
    surface.baseColor.rgb*=1+1.1*behind;
    surface.N=behind>0?normalize(lerp(flat,GetSunDirection(),.7)):flat;
#endif
    surface.baseColor.rgb*=1-.2*rtMood.x;
}
#endif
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
#ifdef RT_GUEST
[branch] if(material.userdata.x==0x5052494eu) {
    // Printed and written things of Signs.png. Alpha marks paper and glass with a lamp behind it. Blue vertex colour marks a mirror.
    float lit=material.textures[BASECOLORMAP].IsValid()?material.textures[BASECOLORMAP].Sample(sampler_objectshader,uvsets.xyxy).a:0;
    [branch] if(input.color.r<.75) {
        surface.baseColor.rgb=.86;
        surfaceMap.g=.05; surfaceMap.b=1;
    } else {
        // Light from behind shines through thin paper by day.
        surface.baseColor.rgb*=1-.25*rtMood.x*(1-lit);
        surfaceMap.b=0;
        surface.emissiveColor+=surface.baseColor.rgb*lit*step(.001,rtMood.z)*float3(1,.62,.30)*5.2;
    }
}
[branch] if(material.userdata.x==0x43524942u) {
    // Concrete that has held a slope for decades, see Game/Cribs.h. q counts metres along the road and up the slope.
    const float tall=input.color.b, rust=input.color.g, close_=1-smoothstep(35,120,dist), rise=normalize(input.nor).y;
    const bool level=input.color.r>.5;
    const float tone=saturate((input.color.r-(level?.54:.06))/.40);
    const float2 q=uvsets.zw;
    const float grain=lerp(1,dot(material.textures[BASECOLORMAP].Sample(sampler_objectshader,uvsets.xyxy).rgb,float3(.30,.55,.15))/.245,.9);
    const float broad=.6*rtNoise(q*float2(.23,.37)+3)+.4*rtNoise(q*float2(.95,1.2)+17);
    float speck=.5, thread=.5, fleck=.5;
    [branch] if(close_>0) {
        speck=lerp(.5,rtNoise(q*23+5),close_);
        fleck=lerp(.5,rtNoise(q*7.3+7),close_);
        thread=lerp(.5,rtNoise(float2(q.x*13.7,q.y*1.3+5)),close_);
    }
    // Some stretches of the wall lie in the shade of the wood and never dry.
    const float wet=rtNoise(float2(q.x*.043,q.y*.07+3))-.5, damp=.52*rtNoise(q*.83+41)+.27*rtNoise(q*2.9+13)+.21*fleck;
    const float3 moss=lerp(float3(.046,.056,.012),float3(.138,.146,.026),.55*speck+.45*fleck)*(.60+.45*grain);
    float cushion=0;
    [branch] if(input.color.r<.02 && rust>.5) {
        // Ferns, some of them already turning.
        const float turn=smoothstep(.56,.74,rtNoise(q*1.7+53));
        surface.baseColor.rgb=lerp(float3(.045,.078,.018),float3(.155,.225,.046),tall)*lerp(1,float3(1.9,1.10,.8),turn);
        // From the road one looks at the undersides, which the engine turns away from the sky. Thin leaves are as bright below as above.
        // They must not shine: seen from behind such a surface would mirror the sky.
        surfaceMap=float4(1,1,0,0);
        surface.N=normalize(input.nor)*(input.nor.y<0?-1:1);
        surface.N=normalize(surface.N-surface.V*min(dot(surface.N,surface.V)-.05,0));
    } else [branch] if(input.color.r<.02) {
        // Earth, moss and the leaves of this autumn.
        surface.baseColor.rgb=lerp(float3(.040,.030,.021),float3(.092,.071,.048),.5*broad+.5*speck)*grain;
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,moss*.75,smoothstep(.52,.66,damp+.3*wet)*.8);
        [branch] if(close_>0) {
            [unroll] for(int k=0;k<2;++k) {
                const float2 place=q*(k?11.3:15.7)+k*float2(5.3,2.9), id=floor(place);
                const float2 off=frac(place)-.5-.34*(float2(rtNoise(id*3.17+5),rtNoise(id*5.71+2))-.5);
                const float luck=rtNoise(id*7.31+11), turn=luck*40;
                const float2 lie=float2(off.x*cos(turn)-off.y*sin(turn),(off.x*sin(turn)+off.y*cos(turn))*1.7);
                const float3 leaf=lerp(float3(.105,.058,.028),RT_FOLIAGE(.34+.34*rtNoise(id*2.3+61)),step(.52,rtNoise(id*4.9+31)));
                surface.baseColor.rgb=lerp(surface.baseColor.rgb,leaf*(.70+.5*grain),(1-smoothstep(.25,.33,length(lie)))*step(.50,luck)*close_*.9);
            }
        }
    } else [branch] if(rust>.95) {
        // Plate and nut, once galvanised.
        surface.baseColor.rgb=lerp(float3(.155,.153,.148),lerp(float3(.045,.026,.018),float3(.105,.052,.027),speck),smoothstep(.28,.52,.5*broad+.5*rtNoise(q*17+9)));
        surfaceMap.g=.80;
    } else {
        // Rain draws a dark film down from every crown and crossing. Faces that look down the slope stay damp and turn nearly black.
        const float streak=.60*rtNoise(float2(q.x*3.1,q.y*.55+1))+.40*thread;
        surface.baseColor.rgb=lerp(float3(.176,.163,.142),float3(.262,.248,.220),tone)*lerp(.72,1.20,broad)*grain;
        const float film=smoothstep(.34,.72,.52*streak+.48*broad+.10*wet);
        surface.baseColor.rgb*=lerp(1,float3(.40,.385,.355),film*(rise<.05?.28:.80));
        surface.baseColor.rgb*=lerp(1,float3(.86,.84,.80),smoothstep(.05,-.45,rise));
        // Lime that water has washed out of cracks.
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.40,.39,.36)*grain,smoothstep(.68,.84,rtNoise(float2(q.x*4.1+9,q.y*.7+31)))*(1-film)*step(tall,.9)*.40);
        // Hair cracks, old brown growth on the upright beams, rust below the bolts, splashed earth at the foot.
        [branch] if(close_>0) {
            const float crack=abs(rtNoise(q*float2(1.3,1.9)+.05*fleck+23)-.5);
            surface.baseColor.rgb*=1-.42*close_*(1-smoothstep(.002,.008,crack))*smoothstep(.46,.60,broad);
            surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.118,.072,.034)*(.6+.5*grain),smoothstep(.58,.70,.6*rtNoise(q*5.3+83)+.4*fleck)*close_*(level?.2:.45));
        }
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.120,.064,.032)*grain,saturate(rust*1.5)*smoothstep(.42,.70,.65*thread+.35*streak)*.70);
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.070,.055,.037)*grain,(1-smoothstep(.0,.50,tall+.45*(broad-.5)))*.70);
        // Moss covers whatever looks at the sky. Beams along the road hold the water and carry it nearly everywhere, upright ones in patches.
        cushion=smoothstep(.525,.575,damp+(level?.065:-.045)+.36*wet+.20*(speck-.5))*smoothstep(-.10,.42,rise);
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,moss*lerp(.62,1.08,smoothstep(.2,1,cushion)),cushion*.93);
    }
    surfaceMap.r*=lerp(.55,1,smoothstep(0,.7,tall));
    surface.baseColor.rgb*=1-.38*rtMood.x;
    surfaceMap.g=saturate(surfaceMap.g)*lerp(1,lerp(.55,.85,cushion),rtMood.x);
    surfaceMap.a*=.4;
}
#endif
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
[branch] if(material.userdata.x==0x504c4153u) {
    // Render. The scan repeats every 2.4 m, so its large stains give way to broad ones that do not repeat.
    float3 face=normalize(input.nor);
    float2 along=normalize(float2(-face.z,face.x)+1e-5), mark=float2(dot(surface.P.xz,along),surface.P.y);
    float wall=1-smoothstep(.5,.8,abs(face.y)), close_=1-smoothstep(40,150,dist);
    float3 even=material.textures[BASECOLORMAP].SampleLevel(sampler_objectshader,float4(.5,.5,.5,.5),7).rgb*input.color.rgb;
    float grain=rtNoise(mark*7.3)*.5+rtNoise(mark*23)*.5;
    surface.baseColor.rgb=lerp(even,surface.baseColor.rgb,.34)*lerp(1,lerp(.90,1.08,grain),close_);
    float cloud=.62*rtNoise(mark*.23+3)+.38*rtNoise(mark*.81+11);
    float drip=.6*rtNoise(mark*float2(2.3,.11))+.4*lerp(.5,rtNoise(mark*float2(8.7,.21)),close_);
    surface.baseColor.rgb*=lerp(.80,1.08,cloud)*(1-.20*wall*smoothstep(.54,.80,drip));
    surface.baseColor.rgb*=1-.30*rtMood.x;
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
// Windows are drawn by a shader of their own, the one for parallax mapping, which nothing else uses. All others would pay for this block.
#if defined(OBJECTSHADER_USE_TANGENT) && defined(PARALLAXOCCLUSIONMAPPING)
[branch] if(material.userdata.x==0x474c4153u) {
    float3 outward=normalize(input.nor);
    if(dot(outward,surface.V)<0) outward=-outward;
    // Sheets of glass are never quite flat, so mountains and clouds bend a little in them.
    float2 bend=float2(rtNoise(surface.P.xy*1.7+surface.P.z)-.5,rtNoise(surface.P.zy*1.9+surface.P.x)-.5);
    float3 along=normalize(input.tan.xyz-outward*dot(input.tan.xyz,outward)+1e-5);
    surface.N=normalize(outward+.010*(along*bend.x+float3(0,bend.y,0)));
    [branch] if(input.color.g>.995) {
        // Tinted panes of trains and cabins.
        surface.baseColor.rgb=float3(.016,.020,.024);
        surface.emissiveColor+=step(.001,rtMood.z)*float3(1,.80,.52)*.9;
    } else {
        // The room behind the pane, found by following the view into a box. Carpentry::pane() packs the size of the window
        // into green and a number of its own into red. The texture coordinates are metres from the upper left corner.
        uint code=uint(input.color.g*255+.5);
        float2 size=float2(code>>4,code&15)*.2, pane=uvsets.xy;
        float seed=input.color.r;
        float3 luck=frac(seed*float3(7.31,13.7,29.3)+float3(.13,.41,.73));
        bool office=(code>>4)==15, shop=size.x>2 && !office;
        if(office) size.x=9.6;
        float3 ray=float3(dot(-surface.V,along),surface.V.y,max(.03,dot(surface.V,outward)));
        ray.xy=float2(abs(ray.x)<1e-4?1e-4:ray.x,abs(ray.y)<1e-4?1e-4:ray.y);
        float wide=max(size.x+1.4,shop?6:3.2+1.6*luck.x), left=-(wide-size.x)*(.25+.5*luck.y), top=-.34, ground=size.y+(size.y<1.7?.86:.30), deep=(shop?4.2:3)+1.6*luck.z;
        float3 end=float3(ray.x>0?left+wide:left,ray.y>0?ground:top,deep), way=(end-float3(pane,0))/ray;
        float reach=min(way.x,min(way.y,way.z));
        float3 at=float3(pane,0)+ray*reach;
        float close_=1-smoothstep(35,110,dist);
        // Plaster, pale wood or a painted wall.
        float3 wall=luck.x>.62?float3(.46,.31,.18):luck.y>.72?float3(.44,.52,.48):float3(.64,.58,.48);
        float edge=min(min(at.x-left,left+wide-at.x),min(at.y-top,ground-at.y));
        float3 tone;
        float through=0;
        if(reach==way.y) {
            float plank=frac(at.x/.17);
            tone=ray.y>0?float3(.27,.16,.085)*(.82+.3*frac(floor(at.x/.17)*.37))*(1-.5*close_*smoothstep(.93,.98,plank)):float3(.68,.66,.61);
            edge=min(at.x-left,left+wide-at.x);
        } else {
            float across=reach==way.z?at.x:at.z;
            tone=wall;
            if(office) {
                // Glass on all sides: the daylight behind the room shows between the mullions.
                tone=float3(.56,.57,.57);
                float up=ground-at.y;
                through=step(.84,up)*step(up,2.12)*step(abs(frac(across/1.6)-.5),.465);
            }
            else if(luck.x>.62) tone*=1-.45*close_*smoothstep(.90,.96,frac(at.y/.16));
            [branch] if(reach==way.z) {
                float up=ground-at.y, x=at.x-left;
                if(office) {
                    // Cabinets below the windows on the far side.
                    if(up<.82) tone=float3(.30,.31,.32)*(1-.4*step(.47,abs(frac(x/1.02)-.5)));
                } else if(shop) {
                    // Shelves full of goods.
                    float2 cell=floor(float2(x/.13,up/.37));
                    float3 goods=lerp(float3(.62,.47,.27),float3(.55,.16,.10),frac(cell.x*.618))*.45+.42*frac(sin(dot(cell,float2(12.9898,78.233))+seed*40)*float3(4375.85,2911.3,7331.7));
                    float2 in_=frac(float2(x/.13,up/.37));
                    float item=step(.10,in_.x)*step(in_.y,.45+.4*frac(cell.x*.37+cell.y*.71))*step(.06,in_.y);
                    if(up<2.1 && frac(x/2.3)>.06) tone=lerp(float3(.10,.07,.05),goods,item*lerp(.55,1,close_));
                } else {
                    // A cupboard, and a picture above or beside it.
                    float2 chest=float2(wide*(.08+.42*luck.y),.92+1.05*step(.5,luck.z));
                    if(x>chest.x && x<chest.x+1.15 && up<chest.y) {
                        tone=float3(.21,.115,.055)*(.8+.5*luck.x);
                        float2 leaf=abs(frac(float2((x-chest.x)/.575,up/chest.y))-.5);
                        tone*=1-.5*close_*step(.462,max(leaf.x,leaf.y));
                    }
                    float2 frame=abs(float2(x-wide*(.72-.3*luck.z),up-1.62));
                    if(frame.x<.31 && frame.y<.23) tone=max(frame.x-.08,frame.y)>.19?float3(.16,.10,.05):lerp(float3(.22,.34,.42),float3(.50,.46,.30),step(at.y,ground-1.6+.05*sin(x*9)));
                }
            } else edge=min(edge,deep-at.z);
        }
        // Daylight falls off into the room, and corners get less of it.
        float light=(.62*exp(-.42*at.z)+.10)*lerp(.62,1,smoothstep(0,.55,edge));
        float3 lampAt=float3(size.x*.5+.5*(luck.y-.5),top+.78,1.5);
        float glow=.35+1.5/(1+1.6*dot(at-lampAt,at-lampAt));
        [branch] if(office) {
            // Strip lights, and desks with screens along the window.
            if(reach==way.y && ray.y<0 && abs(frac(at.x/2.4)-.5)<.24 && abs(at.z-2)<.12) {tone=1; light=2.2; glow=6;}
            float2 q=pane+ray.xy*(.75/ray.z);
            float up=ground-q.y, s=abs(frac(q.x/.92)-.5)*.92;
            if(.75/ray.z<reach && up<.74) {tone=float3(.30,.30,.29); light=.45; glow=.8; through=0;}
            if(.75/ray.z<reach && ((up>.86 && up<1.22 && s<.30) || (up>.70 && up<.9 && s<.03))) {tone=.035; light=.6; glow=.5; through=0;}
            surface.emissiveColor+=through*GetAmbient(-surface.V)*float3(.50,.54,.52);
            if(through>0) {tone=.02; glow=.1;}
        }
        // Table and lamp stand in planes of their own.
        [branch] if(!shop && !office) {
            float2 q=pane+ray.xy*(1.15/ray.z);
            float x=abs(q.x-size.x*(.3+.4*luck.x)), up=ground-q.y;
            if(1.15/ray.z<reach && ((x<.62 && up>.71 && up<.75) || (x>.54 && x<.59 && up<.75) || (abs(x-.32)<.17 && up<.98 && up>.45 && frac(up*9)>.3))) {tone=float3(.30,.17,.08); light=.30; glow=1;}
            q=pane+ray.xy*(lampAt.z/ray.z)-lampAt.xy;
            if(lampAt.z/ray.z<reach) {
                if(q.y<0 && abs(q.x)<.006) {tone=.05; light=.2; glow=.3;}
                if(q.y>0 && q.y<.2 && abs(q.x)<.09+.55*q.y) {tone=float3(.78,.68,.50); light=.42; glow=5;}
            }
            // Pots with herbs on the sill.
            q=pane+ray.xy*(.10/ray.z);
            float pot=size.y-q.y, spot=(frac(q.x/.36+luck.y)-.5)*.36;
            if(luck.z>.60 && q.x>.12 && q.x<size.x-.12) {
                float leafy=.17+.10*rtNoise(q*31+seed*50)+.05*sin(floor(q.x/.36+luck.y)*2.7);
                if(pot<.12 && abs(spot)<.055+.12*pot) {tone=float3(.36,.13,.06); light=.55; glow=.5;}
                else if(pot<leafy && pot>=.10 && abs(spot)<.13-.5*abs(pot-.17)) {tone=float3(.07,.13,.035)*(.6+.9*rtNoise(q*57)); light=.6; glow=.4;}
            }
            // Curtains hang just behind the glass, drawn back to both sides or closed.
            q=pane+ray.xy*(.13/ray.z);
            float side=min(q.x,size.x-q.x), open=luck.y>.88?9:size.x*(.11+.12*luck.x)+.03*sin(q.y*2.3+seed*30)-.05*smoothstep(size.y*.45,size.y*.7,q.y);
            float net=luck.z<.27?step(size.y*.46,q.y):0;
            float fold=.74+.26*sin(q.x*47+2.2*sin(q.y*1.3+seed*20))*lerp(.3,1,close_);
            float3 cloth=luck.z>.75?float3(.42,.085,.06):luck.x<.3?float3(.42,.47,.50):float3(.70,.66,.56);
            float drape=side<open?1:.72*net;
            float3 hang=side<open?cloth:float3(.74,.73,.69);
            tone=lerp(tone,hang*fold,drape);
            light=lerp(light,.82,drape);
            glow=lerp(glow,1.1,drape);
        }
        // Shops and offices are lit by day as well.
        surface.baseColor.rgb=tone*light*(shop || office?1.35:.92);
        // Some rooms stay dark at night.
        float home=shop || office?1:step(.42,seed);
        surface.emissiveColor+=home*step(.001,rtMood.z)*tone*glow*(shop || office?float3(.46,.41,.33):float3(1,.60,.29))*lerp(1.2,3.6,frac(seed*7.3));
        // The land around the circuit in the glass, from the closest panorama of Tools/skyline.py.
        [branch] if(material.textures[SHEENROUGHNESSMAP].IsValid()) {
            float3 mirror=reflect(-surface.V,surface.N);
            float up=asin(clamp(mirror.y,-1,1)), v=clamp((up+.2094395)/.9424778,.5/32,1-.5/32), u=atan2(mirror.x,mirror.z)/6.2831853;
            float place=round(input.color.b*255)*.5;
            float4 land=material.textures[SHEENROUGHNESSMAP].SampleLevel(sampler_linear_wrap,float4(u,(place+v)/96,u,(place+v)/96),0);
            land.a*=1-smoothstep(.70,1.05,up);
            float3 sky=GetAmbient(float3(0,1,0)), sun=GetSunColor()*(1-.7*rtMood.y)/PI;
            float sunUp=saturate(GetSunDirection().y);
            rtLandBase=float4(land.rgb*(sun*(.34+.40*sunUp)+sky*.85),land.a);
        }
    }
}
#endif
#endif
#endif
#ifdef RT_LAND
#ifdef OBJECTSHADER_USE_UVSETS
[branch] if (material.userdata.x==0x41535048u) {
    float2 roadP=surface.P.xz;
    float2 roadUV=float2(.81*roadP.x+.586*roadP.y,.81*roadP.y-.586*roadP.x)/4.64;
    roadUV+=.28*rtWarp(roadP/3.8);
    float wear=smoothstep(.25,.75,rtNoise(roadP/5.7)+.36*(rtNoise(roadP/1.6)-.5));
    float3 repair=material.textures[BASECOLORMAP].Sample(sampler_objectshader,roadUV.xyxy).rgb;
    surface.baseColor.rgb=lerp(surface.baseColor.rgb,repair*.66,.14+.76*wear);
    float patch=rtNoise(roadP/6.8);
    [branch] if(patch>.58) patch=smoothstep(.67,.705,patch+.09*rtNoise(roadP/.54)); else patch=0;
    // The scan is cracked everywhere. Keep that for old stretches and seal most of the road.
    // Car parks and forecourts are newer than the road.
    float old=material.userdata.y==1?0:smoothstep(.55,.70,rtNoise(roadP/33+7));
    float3 plain=material.textures[BASECOLORMAP].SampleLevel(sampler_objectshader,float4(.5,.5,.5,.5),9).rgb;
    surface.baseColor.rgb=max(surface.baseColor.rgb,plain*.74*(1-old));
    surface.baseColor.rgb*=1-.24*patch;
    surfaceMap.g=saturate(surfaceMap.g+.095*(wear-.5)-.07*patch);
#ifdef OBJECTSHADER_USE_UVSETS
    // Rubber on the line that everybody drives, see Circuit::wear(). It fills the grain, so the road gets darker and smoother there.
    // zw holds the metres from the middle of that line and how much has been laid down.
    [branch] if(material.userdata.y==0) {
        float aside=uvsets.z+1.2*(rtNoise(roadP/13+3)-.5), off=abs(aside);
        float streak=.5;
        [branch] if(dist<150 && off<4.6 && uvsets.w>0)
            streak=lerp(.5,rtNoise(float2(aside*5.3+2*rtNoise(roadP/19),4*rtNoise(roadP/43)))*.6+rtNoise(float2(aside*15+rtNoise(roadP/9),3*rtNoise(roadP/31)))*.4,1-smoothstep(45,150,dist));
        float wide=off/1.95, rut=(off-.78)/.34;
        float laid=saturate(uvsets.w*(exp(-wide*wide*wide*wide)*(.50+.70*streak)+.40*exp(-rut*rut)));
        surface.baseColor.rgb*=lerp(float3(1.10,1.09,1.06),float3(.34,.34,.36),laid);
        surfaceMap.g=saturate(surfaceMap.g-.24*laid);
        surface.N=normalize(lerp(surface.N,normalize(input.nor),.45*laid));
        // Off the line the wind leaves grit and dust, most of it near the edges.
        [branch] if(off>2.4) {
            float grit=smoothstep(2.4,4.6,off)*smoothstep(.35,.75,rtNoise(roadP/2.7)*.6+rtNoise(roadP/.9)*.4);
            surface.baseColor.rgb=lerp(surface.baseColor.rgb,float3(.135,.126,.108),.34*grit);
        }
    }
#endif
#ifdef RT_GUEST
    [branch] if(rtAutumn>0 && material.userdata.y==0) {
        // Fallen leaves. Cars sweep them off their line, and the wind gathers them along the edges.
#ifdef OBJECTSHADER_USE_UVSETS
        float swept=smoothstep(1.3,4.2,abs(uvsets.z));
#else
        float swept=.5;
#endif
        float trees=charted && material.textures[SHEENCOLORMAP].IsValid()?material.textures[SHEENCOLORMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0).b:.4;
        float heap=smoothstep(.30,.72,.55*rtNoise(roadP/3.1+5)+.45*rtNoise(roadP/.83));
        float amount=(.05+.60*heap*swept*swept)*lerp(.45,1.15,smoothstep(.1,.55,trees))*(.25+.75*swept);
        float hue=.50+.34*(rtNoise(roadP/41+13)-.5);
        float3 mean=RT_FOLIAGE(max(hue,.45))*1.15;
        float fade=smoothstep(14,42,dist);
        surface.baseColor.rgb=lerp(surface.baseColor.rgb,mean,amount*.42*fade);
        [branch] if(fade<1) [unroll] for(int layer=0;layer<3;++layer) {
            float2 at=mul(float2x2(cos(layer*1.9),-sin(layer*1.9),sin(layer*1.9),cos(layer*1.9)),roadP)/(.115-.014*layer)+layer*17.3;
            float2 cell=floor(at), q=at-cell-.5;
            float3 luck=frac(sin(float3(dot(cell,float2(127.1,311.7)),dot(cell,float2(269.5,183.3)),dot(cell,float2(419.2,371.9))))*43758.5453);
            if(luck.x<amount*.62) {
                q-=(luck.yz-.5)*.26;
                // Seven pointed fingers, the middle one the longest, and a stalk.
                float turn=luck.z*43, c=cos(turn), s=sin(turn), far_=length(q);
                q=float2(c*q.x-s*q.y,s*q.x+c*q.y);
                float angle=atan2(q.x,q.y), finger=saturate(1-2*abs(frac(angle/.80+.5)-.5)), open=1-smoothstep(2.3,2.9,abs(angle));
                float rim=(.33+.14*luck.x/max(amount*.62,.01))*lerp(.24,1-.11*abs(angle),finger*finger*(1.45-.45*finger)*open);
                float soft=max(fwidth(far_),.012);
                float leaf=max(1-smoothstep(rim-soft,rim+soft,far_),step(q.y,0)*step(-.44,q.y)*(1-smoothstep(.010,.010+soft,abs(q.x+.15*q.y*q.y))))*(1-fade);
                float3 tone=RT_FOLIAGE(clamp(hue+.52*(luck.y-.5),.42,1))*(1.0+.8*luck.z)*(1-.30*smoothstep(.72,1,finger));
                surface.baseColor.rgb=lerp(surface.baseColor.rgb*(1-.22*(1-smoothstep(rim,rim+.10,far_))*(1-fade)),tone,leaf);
                surfaceMap.g=lerp(surfaceMap.g,.62,leaf);
                surface.N=normalize(lerp(surface.N,float3(.35*(luck.y-.5),1,.35*(luck.z-.5)),leaf*.8));
            }
        }
    }
#endif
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
    // Low quality (Game/Quality.h) reads the close maps over a third of the distance only. Otherwise reach is one.
    bool plain=(material.userdata.y & 0x80000000u)!=0;
    float reach=plain?.3:1;
    // Shares of the west, top and north projections. Rock structure uses these, so walls never stretch it.
    float3 side=pow(abs(N),6);
    side=max(side/(side.x+side.y+side.z)-.14,0);
    side/=side.x+side.y+side.z;
    float3 dPdx=ddx(P),dPdy=ddy(P);
    #define RT_SIDE(wide,tall) rtSide(P,side,warp,wide,tall)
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
#ifdef RT_GUEST
    // The volcano of the maple pass. Above its trees the channel of the crowns holds the snow, see Tools/momiji.py: one half is the edge of it.
    // Tongues of snow and ribs of cinder run straight down from the crater, much finer than the map could hold them.
    float cinder=0, capped=0, streak=.5;
    [branch] if(rtAutumn>0 && P.y>350) {
        float2 from=P.xz-float2(-760,2080);
        float away=length(from), turn=atan2(from.x,-from.y), upper=smoothstep(505,515,P.y)*step(away,1500);
        streak=.50*rtNoise(float2(turn*31,away/260))+.31*rtNoise(float2(turn*83+7,away/150))+.19*rtNoise(float2(turn*190+3,away/70));
        float field=chart.b*upper;
        capped=step(.01,field)*smoothstep(.45,.55,field+(streak-.5)*lerp(.62,.30,smoothstep(.55,1,field)));
        cinder=smoothstep(395,490,P.y+70*(patchiness-.5))*step(away,1500);
        chart.b*=1-upper;
    }
#endif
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
#ifdef RT_GUEST
    if(rtAutumn>0) snow=capped*(1-smoothstep(.52,.74,1-N.y+(fine-.5)*.16));
#endif
    float4 coverage=float4(cliff,1-cliff,0,0)*(1-shore)*(1-snow);
    coverage.xy*=1-scree;
    coverage.z=max(shore,scree)*(1-snow);
    coverage.w=snow;
    float farMix=smoothstep(35,460,dist);
    // World-space features stay fixed as fine texture detail fades into mipmaps.
    float macroMix=smoothstep(28,240,dist);
    float dry=.5, mineral=.5;
    [branch] if(cliff<1 && (macroMix>0 || N.y>.93)) {
        float basin=rtNoise(P.xz/230+warp*.22);
        float drainage=rtNoise(P.xz/56+float2(basin,-basin)*1.6);
        dry=saturate(.48*basin+.52*drainage+dot(N.xz,float2(.29,-.32))+.00025*P.y);
    }
    [branch] if(macroMix>0) mineral=RT_SIDE(38,38);
    // Derivatives must be taken before branching on material coverage.
    float3 dqdx=ddx(q),dqdy=ddy(q);
    LayerSample stone=(LayerSample)0, grass=(LayerSample)0, gravel=(LayerSample)0, ice=(LayerSample)0;
    // Close maps repeat every three metres and average out far away. Read that average directly there.
    // The side-projected faces take over from there.
    float closeUp=1-smoothstep(150*reach,260*reach,dist);
    [branch] if(closeUp>0 && (cliff>0 || dist<155*reach)) stone=projectLayerGrad(material.userdata.x,q/2.7,N,dqdx/2.7,dqdy/2.7);
    [branch] if(cliff<1) grass=projectLayerGrad(material.userdata.y,q/15,N,dqdx/15,dqdy/15);
    [branch] if(closeUp>0 && (shore>0 || scree>0 || dist<155*reach)) gravel=projectLayerGrad(material.userdata.z,q/2.5,N,dqdx/2.5,dqdy/2.5);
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
    // Retain medium-sized fractures and drifts after the close maps mip out. Nearer than that both are multiplied by nothing.
    float mountain=smoothstep(115,670,dist);
    float2 driftUV=float2(P.x+.47*P.z-.18*P.y,P.z-.47*P.x+.55*P.y)/61+warp*.12;
    float4 fracture=float4(.45,.45,.45,.5);
    float3 broken=0;
    float hollow=0, shade=0, blocky=smoothstep(0,.45,cliff)*smoothstep(4,30,dist);
    float nearby=1-smoothstep(130*reach,260*reach,dist);
    [branch] if(blocky>0 && material.textures[SHEENROUGHNESSMAP].IsValid()) {
        [branch] if(!plain) fracture=0;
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
            [branch] if(!plain && mountain>0) fracture+=side[face]*bindless_textures[NonUniformResourceIndex(descriptor_index(material.userdata.x & 65535u))].SampleGrad(sampler_linear_wrap,at/87+warp*.075,ax/87,ay/87);
        }
    }
    float2 driftX=ddx(driftUV), driftY=ddy(driftUV);
    float4 drift=.5;
    [branch] if(mountain>0) drift=bindless_textures[NonUniformResourceIndex(descriptor_index(material.userdata.w & 65535u))].SampleGrad(sampler_aniso_wrap,driftUV,driftX,driftY);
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
    float thick=.5, layerTone=0, layerEdge=0;
    // Turf close by borrows some of the relief of the stone, see below. Farther out only rock shows its layers.
    [branch] if(cliff>0 || dist<150) {
        float thinFade=1-smoothstep(.9,3.2,pixel), thin=.5;
        thick=rtNoise(float2(bed/17,.37));
        // Most faces are massive. Bedding shows on a few and fades with distance, or the range looks stacked.
        float bedded=smoothstep(.52,.86,rtNoise(P.xz/210+float2(P.y/160,0)+warp*.3))*lerp(1,.45,mountain);
        [branch] if(thinFade>0) {
            thin=rtNoise(float2(bed/3.7,P.x/310));
            layerEdge=(rtNoise(float2((bed+.55)/3.7,P.x/310))-rtNoise(float2((bed-.55)/3.7,P.x/310)))*thinFade;
        }
        layerTone=((thick-.5)*.30+(thin-.5)*.30*thinFade)*lerp(.12,1,bedded);
        layerEdge+=(rtNoise(float2((bed+2.6)/17,.37))-rtNoise(float2((bed-2.6)/17,.37)))*1.25;
        layerEdge*=lerp(.10,.8,bedded);
    }
    float4 w=rtHeightWeights(coverage,float4(stone.height,grass.height,gravel.height,ice.height),lerp(.33,.75,farMix));
    float wetness=1-smoothstep(.1,2.1,P.y+(fine-.5)*.7);
    // The source photo is dry upland. Shift it toward lush alpine pasture.
    float turfTone=dot(grass.albedo,float3(.34,.46,.20));
    grass.albedo=lerp(grass.albedo,turfTone*float3(.78,1.16,.33),.72);
    float3 meadow=grass.albedo*lerp(float3(.66,.93,.80),float3(1.10,1.03,.80),variation);
    meadow*=lerp(1,lerp(float3(.61,.80,.72),float3(1.44,1.13,.81),dry),macroMix);
    meadow*=lerp(float3(1,1,1),lerp(float3(1.15,.96,.66),float3(1.75,1.12,.60),smoothstep(.35,.7,variation)),rtAutumn);
    // Turn the brown scan into pale limestone. Keep only its light and dark pattern.
    float stoneTone=dot(stone.albedo,float3(.30,.52,.18));
    stone.albedo=lerp(stone.albedo*1.25,stoneTone*float3(1.24,1.32,1.40),.95);
    // Slow regional shift between blue-grey and warm grey faces.
    stone.albedo*=lerp(float3(.82,.88,.95),float3(1.10,1.08,1.03),lerp(.5,mineral,macroMix)*.55+.45*regional);
    stone.albedo*=1+layerTone;
    // Old lava, darker and browner than limestone, with moss where it is not too steep.
    stone.albedo*=lerp(float3(1,1,1),float3(.60,.565,.50)*lerp(float3(1,1,1),float3(.70,.92,.44),smoothstep(.42,.66,patchiness+.5*(N.y-.4))*(1-smoothstep(60,240,dist))),rtAutumn);
    // Ochre stains below overhangs and dark water streaks that follow the fall line.
    [branch] if(cliff>0) {
        float ochre=smoothstep(.60,.86,RT_SIDE(23,23)*.66+.34*thick)*cliff;
        stone.albedo*=lerp(float3(1,1,1),float3(1.17,.98,.70),ochre*.72);
        float streak=smoothstep(.55,.82,RT_SIDE(4.6,30));
        stone.albedo*=1-(.05+.42*chart.r)*streak*smoothstep(.42,.72,1-N.y);
    }
    // Break up polished-looking cliffs with a second world-space fracture scale.
    LayerSample ledge=(LayerSample)0;
    float ledgeUp=1-smoothstep(150*reach,260*reach,dist);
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
    float under=(1-(plain?smoothstep(54,150,dist):smoothstep(150,350,dist)))*smoothstep(.60,.77,N.y)*smoothstep(2,5,P.y);
    worn*=1-under;
    meadow*=1+turf*(.62*(grit-.5)+.42*(stone.height-.5));
    meadow=lerp(meadow,gravel.albedo*float3(.79,.69,.52),turf*worn*.54);
    // LOW has a quarter of the blades, so more light gets in.
    meadow*=1-under*(plain?.4:1)*lerp(.46,.24,smoothstep(8,60,dist));
    grass.bump+=turf*(.48*gravel.bump+.32*stone.bump);
    grass.ao*=1-.32*turf*(1-grit);
    // Blades cover a grassy bank. With the sun low over it, the relief of the soil would show between them as fine slanting lines.
    grass.bump*=lerp(1,.3,under*smoothstep(.03,.14,1-N.y));
    float gust=.5;
    [branch] if(w.y>0) gust=rtNoise(P.xz/float2(18,6)+GetTime()*float2(.24,.095)+warp);
    float mow=sin(dot(P.xz,float2(.32,.51))+3*warp.x);
    meadow*=1+.095*(gust-.5)+.041*mow*smoothstep(.45,.8,dry)*smoothstep(.93,.98,N.y);
    // Needle litter and shade under closed forest, so distant stands read as one mass.
    meadow=lerp(meadow,dot(meadow,float3(.33,.34,.33))*lerp(float3(.46,.50,.33),lerp(float3(1.30,.62,.27),float3(1.95,.66,.20),smoothstep(.38,.62,.6*patchiness+.4*fine)),rtAutumn),smoothstep(.12,.75,chart.b)*.86);
    // Lake pebbles and scree are washed limestone, not orange sand.
    float pebble=dot(gravel.albedo,float3(.30,.52,.18));
    gravel.albedo=lerp(gravel.albedo,pebble*lerp(float3(1.32,1.27,1.16),float3(1.62,1.65,1.68),scree),.85);
#ifdef RT_GUEST
    // Below the volcano the stream carries dark lava and mud, with moss where it stays damp.
    if(rtAutumn>0) gravel.albedo=pebble*lerp(float3(.60,.57,.51),float3(.40,.47,.27),smoothstep(.50,.72,.6*patchiness+.4*fine)*.75);
#endif
    // Cracks stay dark and runnels stained even when the sun is straight behind the viewer.
    float carving=(.34+1.10*crag.b)*(.46+1.08*crag.a);
    stone.albedo*=lerp(1,carving,carved);
    gravel.albedo*=lerp(1,lerp(1,carving,.45),carved);
    float3 ground=stone.albedo*w.x+meadow*w.y+gravel.albedo*w.z*(.96-.45*wetness)+(ice.albedo*.78+.20)*w.w;
#ifdef RT_GUEST
    // Cinders, rust-red in places and grey in others, darker where water has run.
    ground=lerp(ground,lerp(float3(.118,.072,.056),float3(.082,.073,.071),smoothstep(.35,.65,regional))*(.55+.9*streak)*lerp(1,carving,.6*carved),cinder*(1-w.w));
#endif
    // Distant forest is a surface of its own: one carpet of crowns that hides the ground beneath it.
    float canopy=smoothstep(.14,.44,chart.b+(patchiness-.5)*.20+(fine-.5)*.14)*farMix;
    float crownScale=lerp(1,2.1,smoothstep(900,2600,dist));
    float crowns=.5;
    float2 tops=0;
    [branch] if(canopy>0) {
        crowns=.62*rtNoise(P.xz/(6.1*crownScale)+warp)+.38*rtNoise(P.xz/(2.7*crownScale)-warp);
        tops=rtWarp(P.xz/(5.3*crownScale)+warp);
    }
    float3 leafage=float3(.036,.054,.028);
#ifdef RT_GUEST
    [branch] if(rtAutumn>0 && canopy>0) {
        // Every crown has a colour of its own, and kinds of trees stand in groups.
        float kinds=.5*rtNoise(P.xz/88+warp*.6+31)+.5*rtNoise(P.xz/(9*crownScale)+warp*1.7);
        leafage=lerp(RT_FOLIAGE(saturate(kinds)),float3(.075,.046,.022),smoothstep(430,690,P.y));
    }
#endif
    ground=lerp(ground,leafage*(.45+1.10*crowns)*lerp(float3(.86,.92,1.10),float3(1.16,1.06,.84),regional),canopy);
    float3 bump=stone.bump*w.x+grass.bump*w.y+gravel.bump*w.z+ice.bump*w.w;
    bump *= 1 + .10*w.x + .10*w.z;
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
#endif
// Mountain shadows beyond the last shadow map, plus drifting cloud shadows on everything outdoors.
[branch] if(material.textures[CLEARCOATMAP].IsValid()) {
    float sunlit=1;
    [branch] if(charted) sunlit=lerp(1,material.textures[CLEARCOATMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0).r,smoothstep(560,700,dist));
    float2 cloudP=(surface.P.xz+surface.P.y*float2(.63,-.41)-GetTime()*float2(6,1.4))/430;
    float overcast=rtNoise(cloudP)*.74;
    [branch] if(overcast>.21) overcast=smoothstep(.47,.77,overcast+.26*rtNoise(cloudP*3.1)); else overcast=0;
    sunlit*=1-.52*rtMood.y*overcast;
    // Lamps beyond the reach of Game/Lighting.h, baked by Tools/daylight.py: first those of the circuit, then those at the houses.
    [branch] if(charted && rtMood.z>0 && dist>260) {
        float2 lamps=material.textures[CLEARCOATMAP].SampleLevel(sampler_linear_clamp,reliefUV.xyxy,0).gb;
        lamps*=lamps*16/PI*smoothstep(260,340,dist);
        surface.emissiveColor+=surface.baseColor.rgb*(lamps.x*rtMood.z*float3(1,.95,.88)+lamps.y*float3(1,.66,.36));
    }
    // Shade is lit by the blue sky, so it loses more red than blue.
    surface.baseColor.rgb*=lerp(float3(.13,.17,.25),float3(1,1,1),sunlit);
}
#endif
