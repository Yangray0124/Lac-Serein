# Give plants the wind of Game/Wind.hlsli. Only the shader copies in Build are changed.
file(COPY "${wind}" DESTINATION "${dir}")
function(swap file count from to)
    file(READ "${dir}/${file}" code)
    string(REPLACE "${from}" "" rest "${code}")
    string(LENGTH "${code}" a)
    string(LENGTH "${rest}" b)
    string(LENGTH "${from}" size)
    math(EXPR found "(${a}-${b})/${size}")
    if(NOT found EQUAL count)
        message(FATAL_ERROR "Unexpected layout of ${file}, ${found} matches")
    endif()
    string(REPLACE "${from}" "${to}" code "${code}")
    file(WRITE "${dir}/${file}" "${code}")
endfunction()
swap(globals.hlsli 1 "float3 sample_wind(float3 position, float weight)" "#include \"Wind.hlsli\"\nfloat3 sample_wind(float3 position, float weight)")
foreach(file objectHF.hlsli SurfaceObject.hlsli)
    swap(${file} 1 "position.xyz += sample_wind(position.xyz, pos_wind.w);"
        "position.xyz += rtPlantWind(GetMesh(), material, input.GetVertexID(), (float4x4)inst.transform.GetMatrix(), position.xyz, pos_wind.w, GetTime());")
    # Trees on flat views fade one by one instead of by the whole grove.
    swap(${file} 1 "Out.poi = input.GetInstancePointer().data;"
        "bool gone;\n\tOut.poi = rtTreeFade(input.GetInstancePointer().data, GetMesh(), material, input.GetVertexID(), input.GetPositionWind(), input.GetVertexColor().a, gone);\n\tif (gone) Out.pos = float4(0, 0, -1, 1);")
endforeach()
foreach(i 0 1 2)
    swap(surfaceHF.hlsli 1 "sample_wind_prev(pre${i}, data${i}.w)"
        "rtPlantWind(geometry, material, i${i}, (float4x4)inst.transformPrev.GetMatrix(), pre${i}, data${i}.w, GetTimePrev())")
    swap(surfaceHF.hlsli 2 "sample_wind(P${i}, data${i}.w)"
        "rtPlantWind(geometry, material, i${i}, (float4x4)inst.transform.GetMatrix(), P${i}, data${i}.w, GetTime())")
endforeach()
# Things that stand still need no triangle to know where they were. This covers terrain, roads and all but the closest grass.
swap(visibility_velocityCS.hlsl 1 "[numthreads(VISIBILITY_BLOCKSIZE * VISIBILITY_BLOCKSIZE, 1, 1)]" "bool still_position(PrimitiveID prim, uint2 pixel, float2 uv, out float3 at)
{
	at = 0;
	if (prim.instanceIndex >= GetScene().instanceCount)
		return false;
	ShaderMeshInstance inst = load_instance(prim.instanceIndex);
	uint index = inst.geometryOffset + prim.subsetIndex;
	if (index >= GetScene().geometryCount)
		return false;
	ShaderGeometry geometry = load_geometry(index);
	if (geometry.materialIndex >= GetScene().materialCount || geometry.vb_pre >= 0 || any(inst.transform.GetMatrix() != inst.transformPrev.GetMatrix()))
		return false;
	ShaderMaterial material = load_material(geometry.materialIndex);
	at = reconstruct_position(uv, texture_depth[pixel]);
	// Sway beyond 7 m is less than a pixel per frame for blades, and beyond 40 m for boughs and people. Stones only use the wind code to sink.
	return !material.IsUsingWind() || material.userdata.y == 5 || distance(at, GetCamera().position) > (material.userdata.y == 4 ? 7 : 40);
}

[numthreads(VISIBILITY_BLOCKSIZE * VISIBILITY_BLOCKSIZE, 1, 1)]")
swap(visibility_velocityCS.hlsl 1 "		[branch]
		if (surface.load(prim, ray.Origin, ray.Direction))" "		float3 at;
		[branch]
		if (still_position(prim, pixel, uv, at))
		{
			pre = at;
		}
		else [branch] if (surface.load(prim, ray.Origin, ray.Direction))")
