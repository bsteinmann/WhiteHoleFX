# wh_geometry: 3D-Netze (OBJ, STL) einlesen und in ein Distanzfeld umrechnen.
# Grundlage für die geplanten Nodes SVG-Form und Mesh (docs/entwurf-3d-und-vektor.md): Alles rechnet nur auf Zahlen
# und Dreiecken, ohne Gerät, GPU oder Qt, und ist darum vollständig testbar.
wh_add_library(wh_geometry
    SOURCES
        src/mesh_obj.cpp
        src/mesh_stl.cpp
        src/mesh_tools.cpp
        src/distance_field.cpp
        src/triangle_bvh.cpp
        src/svg_path.cpp
        src/svg_parse.cpp
        src/shape_field.cpp
        src/svg_segments.cpp
    PUBLIC_DEPS
        wh_core)
