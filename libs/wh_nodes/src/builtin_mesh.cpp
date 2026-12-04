// builtin_mesh.cpp: der Field-Node "Mesh" (3D-Modell aus OBJ oder STL, Füllung aus Farbe oder Generator).
//
// Warum es diese Datei gibt: Stufe 3 aus docs/entwurf-3d-und-vektor.md. Das Modell kommt als OBJ-Text in den Parameter
// `model` (das Studio wandelt STL beim Laden um), der Feldcompiler rechnet daraus ein Distanzfeld und legt es in den
// Speicherpuffer wh_assets (@mesh, libs/wh_compiler/src/mesh_bindings.cpp). Der Shader liest das Feld trilinear.
//
// Auf einer räumlichen Anlage (LED-Würfel, @volume) leuchtet jede LED, die in der Hülle (*Surface*, Dicke `thickness`) bzw.
// im Körper (*Volume*) liegt. Auf einer flachen Matrix gibt es keinen Raum zum Füllen; dort zeigt der Node das Modell von
// vorn: Ein Strahl je Pixel läuft durch das Feld (Sphere Tracing), getroffene Pixel werden nach der Flächenrichtung
// schattiert (`shading`), am Rand weich. Die Füllung wird in beiden Fällen an der 3D-Stelle des Punktes abgefragt.
// Größe ist die längste Seite des Modells als Anteil der Leinwandhöhe; `aspect` = 0 nimmt das echte Seitenverhältnis.
#include "builtin_internal.hpp"

namespace whitehole::nodes::detail {

namespace {

// Würfel mit benannten Seiten (für die spätere Füllung je Gruppe): der Node zeigt sofort etwas, auch ohne Datei.
constexpr const char* kDefaultModel = R"obj(v -1 -1 -1
v 1 -1 -1
v 1 1 -1
v -1 1 -1
v -1 -1 1
v 1 -1 1
v 1 1 1
v -1 1 1
g bottom
f 1 3 2
f 1 4 3
g top
f 5 6 7
f 5 7 8
g front
f 5 2 6
f 5 1 2
g back
f 4 8 7
f 4 7 3
g left
f 1 5 8
f 1 8 4
g right
f 2 3 7
f 2 7 6
)obj";

// Lesen des Distanzfelds aus wh_assets (Aufbau siehe mesh_bindings.hpp) und Drehen in den Modellraum.
constexpr const char* kMeshPrelude = R"wgsl(fn wh_mesh_value(base: u32, i: i32, j: i32, k: i32) -> f32 {
    let nx = i32(wh_assets[base]);
    let ny = i32(wh_assets[base + 1u]);
    let nz = i32(wh_assets[base + 2u]);
    let ci = clamp(i, 0, nx - 1);
    let cj = clamp(j, 0, ny - 1);
    let ck = clamp(k, 0, nz - 1);
    return bitcast<f32>(wh_assets[base + 8u + u32((ck * ny + cj) * nx + ci)]);
}

fn wh_mesh_sdf(base: u32, m: vec3<f32>) -> f32 {
    let n = vec3<f32>(f32(wh_assets[base]), f32(wh_assets[base + 1u]), f32(wh_assets[base + 2u]));
    let origin = vec3<f32>(bitcast<f32>(wh_assets[base + 4u]), bitcast<f32>(wh_assets[base + 5u]),
                           bitcast<f32>(wh_assets[base + 6u]));
    let cell = bitcast<f32>(wh_assets[base + 7u]);
    let c = clamp(m, origin + vec3<f32>(0.5 * cell), origin + (n - vec3<f32>(0.5)) * cell);
    let g = (c - origin) / cell - vec3<f32>(0.5);
    let gi = floor(g);
    let f = g - gi;
    let i = i32(gi.x);
    let j = i32(gi.y);
    let k = i32(gi.z);
    let a = mix(mix(wh_mesh_value(base, i, j, k), wh_mesh_value(base, i + 1, j, k), f.x),
                mix(wh_mesh_value(base, i, j + 1, k), wh_mesh_value(base, i + 1, j + 1, k), f.x), f.y);
    let b = mix(mix(wh_mesh_value(base, i, j, k + 1), wh_mesh_value(base, i + 1, j, k + 1), f.x),
                mix(wh_mesh_value(base, i, j + 1, k + 1), wh_mesh_value(base, i + 1, j + 1, k + 1), f.x), f.y);
    return mix(a, b, f.z) + length(m - c);
}

fn wh_mesh_turn(v: vec3<f32>, a: vec3<f32>) -> vec3<f32> {
    var q = v;
    q = vec3<f32>(q.x * cos(a.z) + q.y * sin(a.z), -q.x * sin(a.z) + q.y * cos(a.z), q.z);
    q = vec3<f32>(q.x * cos(a.y) - q.z * sin(a.y), q.y, q.x * sin(a.y) + q.z * cos(a.y));
    q = vec3<f32>(q.x, q.y * cos(a.x) + q.z * sin(a.x), -q.y * sin(a.x) + q.z * cos(a.x));
    return q;
}

fn wh_mesh_at(base: u32, q: vec3<f32>, a: vec3<f32>, size: f32) -> f32 {
    return wh_mesh_sdf(base, wh_mesh_turn(q, a) / size) * size;
}
)wgsl";

constexpr const char* kMeshBody = R"wgsl(let base = @mesh(model);
if (base == 4294967295u) {
    return vec4<f32>(0.0, 0.0, 0.0, 0.0);
}
let aspect = select(@aspect, max(@param(aspect), 0.01), @param(aspect) > 0.0);
let size = max(@param(size), 0.001);
let ang = vec3<f32>(@param(rotX), @param(rotY) + @phase(spin), @param(rotZ)) * 0.0174532925;
let soft = max(@param(softness), 0.00001);
var cover = 0.0;
var shade = 1.0;
var fp = p;
if (@volume) {
    let depth = aspect / max(@aspectZ, 0.0001);
    let q = vec3<f32>((p.x - @param(x)) * aspect, p.y - @param(y), (p.z - @param(z)) * depth);
    var dist = wh_mesh_at(base, q, ang, size);
    if (@param(mode) < 0.5) {
        dist = abs(dist) - max(@param(thickness), 0.0) * 0.5;
    }
    cover = 1.0 - smoothstep(-soft * 0.5, soft * 0.5, dist);
} else {
    let qx = (p.x - @param(x)) * aspect;
    let qy = p.y - @param(y);
    var z = size;
    var nearest = 1.0e9;
    var hit = false;
    for (var i = 0; i < 64; i = i + 1) {
        let d = wh_mesh_at(base, vec3<f32>(qx, qy, z), ang, size);
        nearest = min(nearest, d);
        if (d < 0.0005) {
            hit = true;
            break;
        }
        z = z - max(d, 0.002);
        if (z < -size) {
            break;
        }
    }
    if (hit) {
        let pos = vec3<f32>(qx, qy, z);
        let e = 0.002;
        let grad = vec3<f32>(
            wh_mesh_at(base, pos + vec3<f32>(e, 0.0, 0.0), ang, size) - wh_mesh_at(base, pos - vec3<f32>(e, 0.0, 0.0), ang, size),
            wh_mesh_at(base, pos + vec3<f32>(0.0, e, 0.0), ang, size) - wh_mesh_at(base, pos - vec3<f32>(0.0, e, 0.0), ang, size),
            wh_mesh_at(base, pos + vec3<f32>(0.0, 0.0, e), ang, size) - wh_mesh_at(base, pos - vec3<f32>(0.0, 0.0, e), ang, size));
        let nrm = normalize(grad + vec3<f32>(0.0, 0.0, 0.000001));
        let light = max(dot(nrm, normalize(vec3<f32>(-0.4, 0.6, 0.7))), 0.0);
        let s = clamp(@param(shading), 0.0, 1.0);
        shade = 1.0 - s + s * light;
        cover = 1.0;
        fp = vec3<f32>(p.x, p.y, clamp(0.5 + z, 0.0, 1.0));
    } else {
        cover = 1.0 - smoothstep(0.0, soft, nearest);
    }
}
let c = select(@param(color), @in(fill, fp), @param(source) > 0.5);
return vec4<f32>(c.rgb * shade, c.a * cover);)wgsl";

}  // namespace

std::vector<compiler::NodeDefinition> meshNodes() {
    graph::ParameterDescriptor model{"model", "3D model", std::string{kDefaultModel}, std::nullopt, std::nullopt};
    model.fileFilter = "3D-Modelle (*.obj *.stl)";
    std::vector<compiler::NodeDefinition> nodes;
    nodes.push_back(fieldNode(
        "wh.generator.mesh", "Mesh", "Generators",
        {graph::PortDescriptor{"fill", "Fill", graph::PortType::Field, graph::PortDirection::Input, false}, fieldOutput()},
        {model, integer("resolution", "Detail (cells)", 32, 8, 64), choice("mode", "Mode (cube)", {"Surface", "Volume"}),
         choice("source", "Fill from", {"Color", "Fill input"}), color("color", "Color", ColorRgba{1.0F, 1.0F, 1.0F, 1.0F}),
         number("size", "Size", 0.7, 0.01, 4.0), number("x", "Center X", 0.5, -1.0, 2.0), number("y", "Center Y", 0.5, -1.0, 2.0),
         number("z", "Center Z (cube)", 0.5, -1.0, 2.0), number("rotX", "Rotation X (deg)", 20.0, -360.0, 360.0),
         number("rotY", "Rotation Y (deg)", 30.0, -360.0, 360.0), number("rotZ", "Rotation Z (deg)", 0.0, -360.0, 360.0),
         number("spin", "Spin Y (deg/s)", 0.0, -720.0, 720.0), number("thickness", "Shell thickness (cube)", 0.05, 0.0, 0.5),
         number("shading", "Shading (flat)", 0.7, 0.0, 1.0), number("softness", "Edge softness", 0.02, 0.0, 0.5),
         number("aspect", "Canvas aspect (w/h, 0 = automatic)", 0.0, 0.0, 20.0)},
        kMeshBody, kMeshPrelude));
    return nodes;
}

}  // namespace whitehole::nodes::detail
