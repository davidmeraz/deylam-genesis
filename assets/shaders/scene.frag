#version 450
layout(location=0)in vec3 tint;
layout(location=0)out vec4 outColor;
layout(push_constant) uniform State{mat4 vp;int width;int mode;}pc;
layout(binding=0,std430)readonly buffer Overlay{uint pixels[];};
void main(){
 if(pc.mode==3)outColor=unpackUnorm4x8(pixels[int(gl_FragCoord.y)*pc.width+int(gl_FragCoord.x)]);
 else outColor=vec4(tint,1);
}
