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
    float windMask=.5+.5*sin(dot(shoreXZ,float2(.023,.046))-GetTime()*.4 + 1.5*sin(shoreXZ.y*.061));
    gradient.rg *= lerp(.48,1.23,windMask);
    surface.roughness=lerp(.072,.19,windMask);
]=] ocean "${ocean}")
string(REPLACE "surface.refraction.rgb *= transmittance;" [=[
    surface.refraction.rgb *= transmittance;
    float shelf=smoothstep(.04,.9,water_depth)*(1-smoothstep(.9,4.2,water_depth));
    surface.refraction.rgb+=shelf*float3(.012,.066,.052);
]=] ocean "${ocean}")
file(WRITE "${path}" "${ocean}")
