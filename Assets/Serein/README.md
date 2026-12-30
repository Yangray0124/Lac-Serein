## Poly Haven CC0 maps

1K texture sets and the following two static scan meshes

* [Boulder 01](https://polyhaven.com/a/boulder_01) and [Rock Face 01](https://polyhaven.com/a/rock_face_01) — glTF geometry and 1K color, OpenGL normal and ARM. Files are stored together here. Tools/outcrops.py reads the local binary buffers and Game/Crags.h loads the flattened texture paths.

* [Fir Tree 01](https://polyhaven.com/a/fir_tree_01) — twig opacity, color, OpenGL normal and ARM, bark color, normal and ARM. Tools/foliage.py extracts a spray. Game/Vegetation.h builds the trees locally.
* [Weathered Planks](https://polyhaven.com/a/weathered_planks), [Roof Slates 03](https://polyhaven.com/a/roof_slates_03), [White Plaster 02](https://polyhaven.com/a/white_plaster_02) — color, OpenGL normal and ARM used by Game/Scenery.h.
* [Concrete Wall 008](https://polyhaven.com/a/concrete_wall_008) — color, OpenGL normal and ARM, 2.71 m wide, for retaining walls, the gallery and platforms.
* [CC0 license](https://polyhaven.com/license). ARM packs ambient occlusion, roughness and metalness in RGB.
