// Keep the block within Vulkan's guaranteed 128-byte push constant budget.
layout(push_constant) uniform State {
    mat4 vp;
    int width;
    int mode; // 0 solid, 1 lines, 2 points, 3 overlay, 4 clay, 5 cel, 6 ink, 7 sky, 8 gray clay, 9 anatomy, 10 surface strain
    vec2 pixel;
    vec4 sun; // camera-space key and diffuse threshold
    vec4 style; // softness, shadow, rim, global gloss
    uint shade;
    uint ink; // high byte is the stroke width in tenths of a pixel
    uint background;
    uint light; // RGB key light, high byte is hair ink strength (0-100)
} pc;

float hairInkStrength() {
    return float(pc.light >> 24)*.01;
}
