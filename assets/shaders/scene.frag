#version 450
layout(location=0) in vec3 tint;
layout(location=0) out vec4 outColor;
layout(push_constant) uniform State { mat4 vp; int width; int mode; } pc;
layout(binding=0,std430) readonly buffer Overlay { uint pixels[]; };

vec3 clay(vec3 n) {
    vec3 key=normalize(vec3(-.65,.83,.54));
    float diffuse=clamp((dot(n,key)+.22)/1.22,0.,1.);
    float sheen=pow(max(0.,dot(n,normalize(key+vec3(0,0,1)))),28.);
    float rim=pow(1.-abs(clamp(n.z,-1.,1.)),3.)*smoothstep(-.6,.5,n.x);
    return mix(vec3(.26,.23,.32),vec3(.93,.85,.79),diffuse)
        + vec3(.13,.12,.1)*sheen + vec3(.34,.36,.46)*rim;
}
void main() {
    if (pc.mode==3)
        outColor=unpackUnorm4x8(pixels[int(gl_FragCoord.y)*pc.width+int(gl_FragCoord.x)]);
    else if(pc.mode==4)
        outColor=vec4(clay(length(tint)>0.0001 ? normalize(tint) : vec3(0,0,1)),1);
    else
        outColor=vec4(tint,1);
}
