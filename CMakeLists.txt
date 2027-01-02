cmake_minimum_required(VERSION 3.26)
project(LakeViewer LANGUAGES C CXX)
set(ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Engine" CACHE PATH "Runtime source directory")
# Processors before 2013 have AVX but no fused multiply-add, and the engine refuses to start without what it was built for.
set(USE_FMADD OFF CACHE BOOL "Enable FMADD" FORCE)
add_subdirectory("${ENGINE_DIR}" runtime)
runtime_app(LakeViewer Game/Main.cpp)
# Ninja reads header dependencies from compiler messages, which fails when Visual Studio is not in English.
file(GLOB game_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Game/*.h")
set_property(SOURCE Game/Main.cpp APPEND PROPERTY OBJECT_DEPENDS ${game_headers})
if(MSVC)
    target_link_options(LakeViewer PRIVATE "/MAP:SereinViewer.map")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
# Simplifier for the Python tools, built from the copy of meshoptimizer that belongs to the engine.
set(meshopt "${ENGINE_DIR}/ThirdParty/WickedEngine/WickedEngine/Utility/meshoptimizer")
add_library(slim SHARED Tools/slim.cpp "${meshopt}/simplifier.cpp" "${meshopt}/vcacheoptimizer.cpp" "${meshopt}/allocator.cpp")
target_include_directories(slim PRIVATE "${ENGINE_DIR}/ThirdParty/WickedEngine/WickedEngine")
set_target_properties(slim PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

set(lake_files)
foreach(file Transit.bin Sites.bin AlpineLake.bin Ridges.bin Land.tri Circuit.bin Houses.bin Stones.bin Relief.bin Mist.png)
    list(APPEND lake_files "${CMAKE_BINARY_DIR}/Serein/${file}")
endforeach()
add_custom_command(OUTPUT ${lake_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/serein.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/refine.py Tools/bake.py Tools/massif.py Tools/transit.py Tools/serein.py VERBATIM)
add_custom_target(LakeData DEPENDS ${lake_files})
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Cliffs.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/cliffs.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/cliffs.py ${lake_files} VERBATIM)
add_custom_target(CliffSkin DEPENDS "${CMAKE_BINARY_DIR}/Serein/Cliffs.bin")
add_dependencies(CliffSkin LakeData)
add_dependencies(LakeViewer CliffSkin)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/Serein")
file(GLOB sky_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Sky/*.hdr")
foreach(sky IN LISTS sky_files)
    get_filename_component(filename "${sky}" NAME)
    add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Sky/${filename}"
        COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/skies.py" "${sky}" "${CMAKE_BINARY_DIR}/Sky/${filename}"
        DEPENDS Tools/skies.py "${sky}" VERBATIM)
    list(APPEND dimmed_skies "${CMAKE_BINARY_DIR}/Sky/${filename}")
endforeach()
add_custom_target(Skies DEPENDS ${dimmed_skies})
add_dependencies(LakeViewer Skies)
configure_file(Assets/Sky/moods.txt Sky/moods.txt COPYONLY)
foreach(file diff.jpg nor_gl.jpg arm.jpg)
    configure_file("Assets/Serein/${file}" "Serein/${file}" COPYONLY)
endforeach()
add_dependencies(LakeViewer LakeData)
runtime_surfaces(LakeViewer "${CMAKE_CURRENT_SOURCE_DIR}/Game/SurfacePolicy.hlsli")
file(GLOB surface_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Surfaces/*.jpg")
set(packed_files)
foreach(layer rock_face_03 aerial_grass_rock gravelly_sand snow_02)
    list(APPEND packed_files "${CMAKE_BINARY_DIR}/Surfaces/${layer}-ColorHeight.png"
                             "${CMAKE_BINARY_DIR}/Surfaces/${layer}-NormalRA.png")
endforeach()
add_custom_command(OUTPUT ${packed_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/pack.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Surfaces" "${CMAKE_BINARY_DIR}/Surfaces"
    DEPENDS Tools/pack.py ${surface_sources} VERBATIM)
add_custom_target(SurfaceAssets DEPENDS ${packed_files})
add_dependencies(LakeViewer SurfaceAssets)

set(biome_files)
foreach(layer Village Piers Forest Orchard)
    list(APPEND biome_files "${CMAKE_BINARY_DIR}/Serein/${layer}.bin")
endforeach()
add_custom_command(OUTPUT ${biome_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/landscape.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/landscape.py ${lake_files} VERBATIM)
add_custom_target(Biome DEPENDS ${biome_files})
add_dependencies(Biome LakeData)
set(crags)
foreach(stem boulder_01)
    list(APPEND crags "${CMAKE_BINARY_DIR}/Serein/${stem}.mesh")
    list(APPEND scans "Assets/Serein/${stem}_1k.gltf" "Assets/Serein/${stem}.bin")
endforeach()
list(APPEND crags "${CMAKE_BINARY_DIR}/Serein/Crags.bin")
add_custom_command(OUTPUT ${crags}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/outcrops.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/outcrops.py ${scans} ${biome_files} ${lake_files} VERBATIM)
add_custom_target(Outcrops DEPENDS ${crags})
add_dependencies(Outcrops Biome)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Paths.bin" "${CMAKE_BINARY_DIR}/Serein/Habitat.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/habitat.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/habitat.py ${biome_files} ${lake_files} VERBATIM)
add_custom_target(Habitat DEPENDS "${CMAKE_BINARY_DIR}/Serein/Paths.bin" "${CMAKE_BINARY_DIR}/Serein/Habitat.bin")
add_dependencies(Habitat Biome)
add_dependencies(LakeViewer Habitat)
add_dependencies(LakeViewer Outcrops)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Fir.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/scatter.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/scatter.py ${biome_files} "${CMAKE_BINARY_DIR}/Serein/Land.tri" VERBATIM)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Meadow.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/meadow.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/meadow.py ${biome_files} ${lake_files} "${CMAKE_BINARY_DIR}/Serein/Fir.bin" "${CMAKE_BINARY_DIR}/Serein/Paths.bin" VERBATIM)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Shrubs.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/shrubs.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/shrubs.py Tools/meadow.py "${CMAKE_BINARY_DIR}/Serein/Meadow.bin" VERBATIM)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Rails.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/rails.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/rails.py "${CMAKE_BINARY_DIR}/Serein/Meadow.bin" VERBATIM)
add_custom_target(Plants DEPENDS "${CMAKE_BINARY_DIR}/Serein/Fir.bin" "${CMAKE_BINARY_DIR}/Serein/Shrubs.bin" "${CMAKE_BINARY_DIR}/Serein/Rails.bin")
add_dependencies(Plants Biome Habitat)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Rock.png" "${CMAKE_BINARY_DIR}/Serein/Blocks.png" "${CMAKE_BINARY_DIR}/Serein/Detail.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/rockface.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/rockface.py ${lake_files} VERBATIM)
add_custom_target(RockFace DEPENDS "${CMAKE_BINARY_DIR}/Serein/Rock.png" "${CMAKE_BINARY_DIR}/Serein/Blocks.png" "${CMAKE_BINARY_DIR}/Serein/Detail.bin")
add_dependencies(RockFace LakeData)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Lamps.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/lamps.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/lamps.py Tools/transit.py "${CMAKE_BINARY_DIR}/Serein/Meadow.bin" "${CMAKE_BINARY_DIR}/Serein/Fir.bin" VERBATIM)
set(daylight "${CMAKE_BINARY_DIR}/Serein/Relief.png")
file(STRINGS Assets/Sky/moods.txt mood_lines REGEX "^mood ")
foreach(line IN LISTS mood_lines)
    string(REGEX REPLACE "^mood +" "" name "${line}")
    list(APPEND daylight "${CMAKE_BINARY_DIR}/Serein/Sun-${name}.png" "${CMAKE_BINARY_DIR}/Serein/Grade-${name}.png")
endforeach()
add_custom_command(OUTPUT ${daylight}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/daylight.py" "${CMAKE_BINARY_DIR}/Serein"
            "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Sky/moods.txt"
    DEPENDS Tools/daylight.py "${CMAKE_BINARY_DIR}/Serein/Lamps.bin" "${CMAKE_BINARY_DIR}/Serein/Detail.bin" Assets/Sky/moods.txt ${biome_files} ${lake_files} "${CMAKE_BINARY_DIR}/Serein/Fir.bin" VERBATIM)
add_custom_target(Daylight DEPENDS ${daylight})
add_dependencies(Daylight Plants RockFace)
add_dependencies(LakeViewer Daylight)
add_dependencies(LakeViewer Plants)
set_property(TARGET LakeViewer APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tools/water.cmake")
add_custom_command(TARGET LakeViewer POST_BUILD COMMAND ${CMAKE_COMMAND}
    "-Dpath=$<TARGET_FILE_DIR:LakeViewer>/shaders/oceanSurfacePS.hlsl"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/Tools/water.cmake" VERBATIM)
set_property(TARGET LakeViewer APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tools/wind.cmake" "${CMAKE_CURRENT_SOURCE_DIR}/Game/Wind.hlsli")
add_custom_command(TARGET LakeViewer POST_BUILD COMMAND ${CMAKE_COMMAND}
    "-Ddir=$<TARGET_FILE_DIR:LakeViewer>/shaders" "-Dwind=${CMAKE_CURRENT_SOURCE_DIR}/Game/Wind.hlsli"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/Tools/wind.cmake" VERBATIM)
set_property(TARGET LakeViewer APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tools/bodywork.cmake"
    "${CMAKE_CURRENT_SOURCE_DIR}/Game/Surround.hlsli" "${CMAKE_CURRENT_SOURCE_DIR}/Game/Bodywork.hlsli" "${CMAKE_CURRENT_SOURCE_DIR}/Game/Blur.hlsli" "${CMAKE_CURRENT_SOURCE_DIR}/Game/Focus.hlsli" "${CMAKE_CURRENT_SOURCE_DIR}/Game/Brook.hlsli" "${CMAKE_CURRENT_SOURCE_DIR}/Game/Sunward.hlsli")
add_custom_command(TARGET LakeViewer POST_BUILD COMMAND ${CMAKE_COMMAND}
    "-Ddir=$<TARGET_FILE_DIR:LakeViewer>/shaders" "-Dgame=${CMAKE_CURRENT_SOURCE_DIR}/Game"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/Tools/bodywork.cmake" VERBATIM)

# The car model stays as it is. Its parts, finishes and the racing line are generated.
set(race_files "${CMAKE_BINARY_DIR}/Serein/Race.bin" "${CMAKE_BINARY_DIR}/Serein/Minimap.png" "${CMAKE_BINARY_DIR}/Serein/Boards.png")
add_custom_command(OUTPUT ${race_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/race.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/race.py ${lake_files} VERBATIM)
set(car_files "${CMAKE_BINARY_DIR}/Serein/Car.bin")
foreach(finish paint carbon metal matt rubber)
    list(APPEND car_files "${CMAKE_BINARY_DIR}/Serein/Car_${finish}.png" "${CMAKE_BINARY_DIR}/Serein/Car_${finish}_n.png" "${CMAKE_BINARY_DIR}/Serein/Car_${finish}_s.png")
endforeach()
list(APPEND car_files "${CMAKE_BINARY_DIR}/Serein/Car_print.png" "${CMAKE_BINARY_DIR}/Serein/Car_shade.dds")
set(typeface "${CMAKE_BINARY_DIR}/Serein/Serein.ttf" "${CMAKE_BINARY_DIR}/Serein/SereinSlant.ttf")
add_custom_command(OUTPUT ${car_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/car.py" "${CMAKE_CURRENT_SOURCE_DIR}/V27-Twin.glb" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/car.py Tools/cutout.py V27-Twin.glb ${typeface} VERBATIM)
# Modelled people and props with four levels each.
file(GLOB kit_sources CONFIGURE_DEPENDS Assets/People/* Assets/Props/*/*.gltf Assets/Props/*/*.bin)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Kit.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/models.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/models.py Tools/figures.py Tools/cutout.py slim ${kit_sources} VERBATIM)
add_custom_target(Kit DEPENDS "${CMAKE_BINARY_DIR}/Serein/Kit.bin")
add_dependencies(LakeViewer Kit)
# The land around the circuit, for the reflections in the cars.
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Skyline.png"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/skyline.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/skyline.py ${lake_files} "${CMAKE_BINARY_DIR}/Serein/Relief.png" VERBATIM)
add_custom_target(Skyline DEPENDS "${CMAKE_BINARY_DIR}/Serein/Skyline.png")
add_dependencies(Skyline Daylight)
add_dependencies(LakeViewer Skyline)
set(effect_files "${CMAKE_BINARY_DIR}/Serein/Skid.dds" "${CMAKE_BINARY_DIR}/Serein/Flame.png" "${CMAKE_BINARY_DIR}/Serein/Smoke.png"
    "${CMAKE_BINARY_DIR}/Serein/Halo.png" "${CMAKE_BINARY_DIR}/Serein/Led.png" "${CMAKE_BINARY_DIR}/Serein/Beam.png")
add_custom_command(OUTPUT ${effect_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/effects.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/effects.py Tools/cutout.py VERBATIM)
add_custom_command(OUTPUT ${typeface}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/typeface.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/typeface.py VERBATIM)
set(display_files)
foreach(file Hud.png Hud.txt Keyboard.png Gamepad.png)
    list(APPEND display_files "${CMAKE_BINARY_DIR}/Serein/${file}")
endforeach()
add_custom_command(OUTPUT ${display_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/hud.py" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/hud.py ${typeface} VERBATIM)
file(GLOB recordings CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Audio/*.wav")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Serein/Sound.bin"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/sound.py" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Audio" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/sound.py ${recordings} VERBATIM)
add_custom_target(RaceData DEPENDS ${race_files} ${car_files} ${effect_files} ${typeface} ${display_files} "${CMAKE_BINARY_DIR}/Serein/Sound.bin")
add_dependencies(RaceData LakeData)
add_dependencies(LakeViewer RaceData)

# Keep the previous viewer executable usable during the transition.
set_target_properties(LakeViewer PROPERTIES OUTPUT_NAME SereinViewer)
file(GLOB foliage_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Vegetation/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Vegetation/*.png")
set(finishes)
foreach(map Sheet_Diffuse Sheet_nor_gl Sheet_arm Canvas_Diffuse Canvas_nor_gl Canvas_arm Paint_Diffuse)
    list(APPEND finishes "${CMAKE_BINARY_DIR}/Serein/${map}.jpg")
endforeach()
file(GLOB finish_scans CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Serein/Metal038_*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Serein/Fabric030_*.jpg")
add_custom_command(OUTPUT ${finishes}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/finishes.py" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Serein" "${CMAKE_BINARY_DIR}/Serein"
    DEPENDS Tools/finishes.py Assets/Serein/weathered_planks_Diffuse.jpg ${finish_scans} VERBATIM)
add_custom_target(Finishes DEPENDS ${finishes})
add_dependencies(LakeViewer Finishes)
file(GLOB scenic_maps CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Serein/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Serein/*.png")
foreach(asset IN LISTS scenic_maps)
    get_filename_component(filename "${asset}" NAME)
    configure_file("${asset}" "Serein/${filename}" COPYONLY)
endforeach()
list(APPEND foliage_sources ${scenic_maps})
set(foliage_maps "${CMAKE_BINARY_DIR}/Vegetation/Fir.png" "${CMAKE_BINARY_DIR}/Vegetation/FirNormal.png" "${CMAKE_BINARY_DIR}/Vegetation/FirARM.png")
foreach(stem Pine Grass Bark)
    list(APPEND foliage_maps "${CMAKE_BINARY_DIR}/Vegetation/${stem}.png" "${CMAKE_BINARY_DIR}/Vegetation/${stem}Normal.png")
endforeach()
add_custom_command(OUTPUT ${foliage_maps}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/foliage.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Vegetation" "${CMAKE_BINARY_DIR}/Vegetation"
    DEPENDS Tools/foliage.py ${foliage_sources} VERBATIM)
add_custom_target(FoliageMaps DEPENDS ${foliage_maps})
add_dependencies(LakeViewer FoliageMaps)


file(GLOB leaf_scans CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Leaves/*.jpg")
set(bough_files)
foreach(name Boughs BoughNormals Barks BarkNormals)
    list(APPEND bough_files "${CMAKE_BINARY_DIR}/Vegetation/${name}.dds")
endforeach()
list(APPEND bough_files "${CMAKE_BINARY_DIR}/Vegetation/Boughs.npz")
add_custom_command(OUTPUT ${bough_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/boughs.py" "${CMAKE_BINARY_DIR}/Vegetation"
    DEPENDS Tools/boughs.py Tools/cutout.py ${foliage_maps} ${leaf_scans} VERBATIM)
set(tree_files "${CMAKE_BINARY_DIR}/Vegetation/Trees.bin" "${CMAKE_BINARY_DIR}/Vegetation/TreeViews.dds" "${CMAKE_BINARY_DIR}/Vegetation/TreeNormals.dds")
add_custom_command(OUTPUT ${tree_files}
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/trees.py" "${CMAKE_BINARY_DIR}/Vegetation"
    DEPENDS Tools/trees.py ${bough_files} VERBATIM)
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Vegetation/Shrubs.png"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/shrub_atlas.py" "${CMAKE_BINARY_DIR}/Vegetation"
    DEPENDS Tools/shrub_atlas.py ${foliage_maps} VERBATIM)
add_custom_target(BiomeMaps DEPENDS ${tree_files} "${CMAKE_BINARY_DIR}/Vegetation/Shrubs.png")
add_dependencies(BiomeMaps FoliageMaps)
add_dependencies(LakeViewer BiomeMaps)
# The maple pass. Its tools borrow those of the first circuit, which need not build it again after a change of their own.
file(GLOB maple_tools CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tools/momiji*.py")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/Momiji/Ready.txt"
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/Tools/momiji.py" "${CMAKE_BINARY_DIR}/Momiji" all
    DEPENDS ${maple_tools} VERBATIM)
add_custom_target(Momiji DEPENDS "${CMAKE_BINARY_DIR}/Momiji/Ready.txt")
add_dependencies(Momiji BiomeMaps Skyline RaceData)
add_dependencies(LakeViewer Momiji)
# Pictures on the screens of the garage, and the cover that the game starts with.
foreach(land Serein Momiji)
    configure_file("Assets/Posters/${land}.jpg" "${land}/Poster.jpg" COPYONLY)
endforeach()
configure_file("Assets/Posters/Cover.jpg" "Serein/Cover.jpg" COPYONLY)
