file(READ "${path}" code)
string(FIND "${code}" "const uint detail_count" start)
string(FIND "${code}" "const float bump_strength" end)
if(start LESS 0 OR end LESS start)
    message(FATAL_ERROR "Unexpected water shader layout")
endif()
string(SUBSTRING "${code}" 0 ${start} prefix)
string(SUBSTRING "${code}" ${end} -1 suffix)
file(WRITE "${path}" "${prefix}" [=[
    // Rotate gradients back into world axes after sampling independent scales.
    float2x2 rotA = float2x2(.8,-.6,.6,.8);
    float2x2 rotB = float2x2(.3846154,.9230769,-.9230769,.3846154);
    float2 a = texture_gradientmap.Sample(sampler_aniso_wrap,mul(rotA,input.uv)*1.73).rg;
    float2 b = texture_gradientmap.Sample(sampler_aniso_wrap,mul(rotB,input.uv)*3.89).rg;
    gradient.rg += (mul(a,rotA)*.46 + mul(b,rotB)*.23) * lerp(1.,.36,gradient_fade);
    ]=] "${suffix}")

# Poly Haven is equirectangular. Preserve the runtime shader in the upstream repository.
get_filename_component(dir "${path}" DIRECTORY)
file(READ "${dir}/skyHF.hlsli" sky)
string(REPLACE "atan2(V.z, V.x) / PI, -V.y" "atan2(V.z, V.x) / PI, -asin(clamp(V.y,-1.0,1.0))*2.0/PI" sky "${sky}")
file(WRITE "${dir}/skyHF.hlsli" "${sky}")

# Only specialize the copied projection helper in Build.
file(READ "${dir}/Projection.hlsli" proj)
string(REPLACE "projectLayer(uint ids,float3 p,float3 n)" "projectLayerGrad(uint ids,float3 p,float3 n,float3 dx,float3 dy)" proj "${proj}")
string(REPLACE "float3 dx=ddx(p), dy=ddy(p);" "" proj "${proj}")
file(WRITE "${dir}/Projection.hlsli" "${proj}")
file(READ "${path}" ocean)
string(REPLACE "surface.roughness = 0.1;" [=[
    float2 shoreXZ=input.GetPos3D().xz;
    // Cat's paws: patches of ruffled water of every size that drift with the wind, longer along it than across.
    // Regular bands or a repeating texture show at once from a distance.
    float2 breeze=normalize(GetWeather().wind.direction.xz+1e-4);
    float2 carried=float2(dot(shoreXZ,breeze),dot(shoreXZ,float2(-breeze.y,breeze.x)))-float2(GetTime()*2.2,0);
    float2 bent=carried+34*float2(noise_simplex_2D(carried/183),noise_simplex_2D(carried/183+41));
    float ruffle=.50*noise_simplex_2D(bent/float2(620,270))+.32*noise_simplex_2D(bent/float2(233,97)+7)+.18*noise_simplex_2D(bent/float2(71,37)+19);
    float windMask=smoothstep(-.45,.55,ruffle);
    gradient.rg *= lerp(.42,1.2,windMask);
    // Far out the simulated patch has faded. Swell that never repeats takes over, each size gone before it gets finer than a pixel.
    [branch] if(gradient_fade>0) {
        float footprint=max(length(ddx(shoreXZ)),length(ddy(shoreXZ)));
        static const float4 swell[4]={float4(9.7,.8,.6,1.),float4(23,.95,-.31,.9),float4(57,.6,.8,.7),float4(131,.98,.2,.5)};
        float2 far=0;
        [unroll] for(int k=0;k<4;++k) {
            float2 at=float2(dot(bent,swell[k].yz),dot(bent,float2(-swell[k].z,swell[k].y)))/(swell[k].x*float2(1,1.7));
            at.x-=GetTime()*.55/sqrt(swell[k].x);
            far+=swell[k].w*(1-smoothstep(.16,.5,footprint/swell[k].x))*float2(noise_simplex_2D(at),noise_simplex_2D(at+float2(17.3,5.1)));
        }
        gradient.rg=lerp(gradient.rg,gradient.rg*.35+far*.0062*lerp(.35,1.3,windMask),gradient_fade);
    }
    surface.roughness=lerp(.072,.19,windMask);
    // Wake of the excursion boat. Game/Boats.h sends its place, course and turn through the unused rain settings.
    float wake=0;
    float2 fromBoat=shoreXZ-float2(GetWeather().rain_length,GetWeather().rain_speed);
    [branch] if(dot(fromBoat,fromBoat)<4900) {
        float2 course;
        sincos(GetWeather().rain_scale,course.y,course.x);
        float2 beam=float2(-course.y,course.x);
        float ahead=dot(fromBoat,course);
        // The trail bends with the route.
        float across=dot(fromBoat,beam)-.5*GetWeather().rain_splash_scale*ahead*ahead;
        float behind=5.4-ahead, aside=abs(across);
        [branch] if(behind>0) {
            // Two arms leave the bow and spread. Behind the stern lies the wash of the propeller.
            float spread=lerp(.2,2.1,smoothstep(0,3.8,behind))+.24*max(behind-3.8,0);
            float phase=behind*1.5-aside*2.5;
            float arm=exp(-pow((aside-spread)/(.24+.030*behind),2))*exp(-behind/26);
            float wash=exp(-pow(aside/(1.05+.035*behind),2))*smoothstep(10.2,11.4,behind)*exp(-max(behind-11,0)/17);
            float cover=1.3*arm*lerp(1,.5+.5*sin(phase),smoothstep(5,13,behind))+1.2*wash;
            // The froth pattern belongs to the water, so the boat leaves it behind and it dissolves.
            float froth=.5+.3*noise_simplex_2D(shoreXZ*1.3+GetTime()*.12)+.2*noise_simplex_2D(shoreXZ*3.7-GetTime()*.2);
            wake=saturate((cover+froth-1)*2.4)*saturate(cover*2);
            // Short bow waves in the arms and long ones across the trail.
            float swell=exp(-pow((aside-spread)/(.8+.09*behind),2))*exp(-behind/38)*smoothstep(0,3,behind);
            gradient.rg+=.040*swell*cos(phase)*(-course*.51-beam*sign(across)*.86);
            gradient.rg-=.010*cos(behind*.507)*smoothstep(9,14,behind)*exp(-behind/34)*smoothstep(spread+1.5,spread-1.5,aside)*course;
            gradient.rg+=.035*wake*float2(noise_simplex_2D(shoreXZ*2.9),noise_simplex_2D(shoreXZ*2.9+17));
            surface.roughness=lerp(surface.roughness,.5,wake);
        }
    }
]=] ocean "${ocean}")
string(FIND "${ocean}" "foam = saturate(foam);" foam_line)
if(foam_line LESS 0)
    message(FATAL_ERROR "Unexpected water foam layout")
endif()
# The rim of froth is thinner than a pixel far away and breaks into white dashes there.
string(FIND "${ocean}" "float foam_wave = pow" rim)
if(rim LESS 0)
    message(FATAL_ERROR "Unexpected water foam layout")
endif()
string(REPLACE "float foam_wave = pow" "foam_shore *= lerp(1.,.42,smoothstep(180.,700.,dist));
		float foam_wave = pow" ocean "${ocean}")
string(REPLACE "foam = saturate(foam);" "foam = saturate(foam + wake * .9);" ocean "${ocean}")
string(REPLACE "surface.refraction.rgb *= transmittance;" [=[
    surface.refraction.rgb *= transmittance;
    float shelf=smoothstep(.04,.9,water_depth)*(1-smoothstep(.9,4.2,water_depth));
    surface.refraction.rgb+=shelf*float3(.012,.066,.052);
]=] ocean "${ocean}")
file(WRITE "${path}" "${ocean}")
