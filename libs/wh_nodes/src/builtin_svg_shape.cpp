// builtin_svg_shape.cpp: der Field-Node "SVG Shape" (Form aus einer SVG-Datei, Füllung aus Farbe oder Generator).
//
// Warum es diese Datei gibt: Stufe 1 aus docs/entwurf-3d-und-vektor.md. Einfache Vektorformen (Zahnrad, Logo, Symbol) sollen
// als Effekt dienen; die Füllung kommt aus dem Eingang "Fill" (jeder Generator) oder aus einer festen Farbe. Die Datei wird
// beim Laden ins Projekt übernommen (Textparameter "svg" mit dem Dateiinhalt) und beim Kompilieren als Liste von Strecken
// in den Shader geschrieben (@shape, @shapelen; siehe libs/wh_compiler/src/shape_bindings.cpp).
//
// Der Shader rechnet für jeden Punkt den Abstand zum nächsten Umriss und zählt die Kreuzungen eines Strahls (gerade-ungerade-
// Regel: Löcher bleiben Löcher). Daraus folgen Fläche (Abstand < 0) und Kontur (|Abstand| < halbe Breite) und ein weicher
// Rand, der bei niedriger LED-Auflösung Treppen und Flimmern beim Drehen vermeidet. Größe, Position und Breiten sind in
// Leinwandhöhen gemessen; `aspect` = 0 nimmt das echte Seitenverhältnis (@aspect), damit die Form nicht verzerrt.
#include "builtin_internal.hpp"

namespace whitehole::nodes::detail {

namespace {

// Ein Zahnrad mit zehn Zähnen und rundem Loch: Der Node zeigt sofort etwas, auch ohne geladene Datei.
constexpr const char* kDefaultSvg =
    R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M20.0 12.0 L19.98 12.6 L21.9 13.38 L21.55 14.97 L19.47 14.85 L18.47 16.7 L18.1 17.18 L19.2 18.94 L17.98 20.02 L16.37 18.7 L14.47 19.61 L13.89 19.77 L13.75 21.85 L12.13 22.0 L11.6 19.99 L9.53 19.61 L8.96 19.4 L7.63 20.99 L6.22 20.16 L6.98 18.23 L5.53 16.7 L5.19 16.2 L3.18 16.71 L2.53 15.21 L4.28 14.09 L4.0 12.0 L4.02 11.4 L2.1 10.62 L2.45 9.03 L4.53 9.15 L5.53 7.3 L5.9 6.82 L4.8 5.06 L6.02 3.98 L7.63 5.3 L9.53 4.39 L10.11 4.23 L10.25 2.15 L11.87 2.0 L12.4 4.01 L14.47 4.39 L15.04 4.6 L16.37 3.01 L17.78 3.84 L17.02 5.77 L18.47 7.3 L18.81 7.8 L20.82 7.29 L21.47 8.79 L19.72 9.91 Z M15 12 A3 3 0 1 0 9 12 A3 3 0 1 0 15 12 Z"/></svg>)svg";

constexpr const char* kSvgShapeBody = R"wgsl(let n = i32(@shapelen(svg));
if (n == 0) {
    return vec4<f32>(0.0, 0.0, 0.0, 0.0);
}
var seg = @shape(svg);
let aspect = select(@aspect, max(@param(aspect), 0.01), @param(aspect) > 0.0);
let size = max(@param(size), 0.001);
let ang = -(@param(rotation) + @phase(spin)) * 0.0174532925;
let q = vec2<f32>((p.x - @param(x)) * aspect, p.y - @param(y));
let l = vec2<f32>(q.x * cos(ang) - q.y * sin(ang), q.x * sin(ang) + q.y * cos(ang)) / size;
var d = 1.0e9;
var inside = false;
for (var i = 0; i < n; i = i + 1) {
    let s = seg[i];
    let a = s.xy;
    let e = s.zw - s.xy;
    let h = clamp(dot(l - a, e) / max(dot(e, e), 1.0e-12), 0.0, 1.0);
    d = min(d, length(l - a - e * h));
    if ((a.y > l.y) != (s.w > l.y)) {
        if (l.x < a.x + (l.y - a.y) / (s.w - a.y) * e.x) {
            inside = !inside;
        }
    }
}
var dist = select(d, -d, inside) * size;
if (@param(mode) > 0.5) {
    dist = abs(dist) - max(@param(width), 0.0) * 0.5;
}
let soft = max(@param(softness), 0.00001);
let cover = 1.0 - smoothstep(-soft * 0.5, soft * 0.5, dist);
let c = select(@param(color), @in(fill, p), @param(source) > 0.5);
return vec4<f32>(c.rgb, c.a * cover);)wgsl";

}  // namespace

std::vector<compiler::NodeDefinition> svgShapeNodes() {
    graph::ParameterDescriptor svg{"svg", "SVG file", std::string{kDefaultSvg}, std::nullopt, std::nullopt};
    svg.fileFilter = "SVG (*.svg)";
    std::vector<compiler::NodeDefinition> nodes;
    nodes.push_back(fieldNode(
        "wh.generator.svgshape", "SVG Shape", "Generators",
        {graph::PortDescriptor{"fill", "Fill", graph::PortType::Field, graph::PortDirection::Input, false}, fieldOutput()},
        {svg, choice("mode", "Mode", {"Fill", "Outline"}), choice("source", "Fill from", {"Color", "Fill input"}),
         color("color", "Color", ColorRgba{1.0F, 1.0F, 1.0F, 1.0F}), number("size", "Size", 0.8, 0.01, 4.0),
         number("x", "Horizontal center", 0.5, -1.0, 2.0), number("y", "Vertical center", 0.5, -1.0, 2.0),
         number("rotation", "Rotation (deg)", 0.0, -360.0, 360.0), number("spin", "Spin (deg/s)", 0.0, -720.0, 720.0),
         number("width", "Outline width", 0.04, 0.0, 0.5), number("softness", "Edge softness", 0.02, 0.0, 0.5),
         number("aspect", "Canvas aspect (w/h, 0 = automatic)", 0.0, 0.0, 20.0)},
        kSvgShapeBody));
    return nodes;
}

}  // namespace whitehole::nodes::detail
