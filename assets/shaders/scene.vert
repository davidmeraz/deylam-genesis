#version 450
#extension GL_GOOGLE_include_directive : require
#include "state.glsl"
layout(location=0) in vec3 pos;
layout(location=1) in vec3 restNormal;
layout(location=2) in vec3 color;
layout(location=3) in float fiber;
layout(location=0) out vec3 tint;
layout(location=1) out vec3 viewNormal;
layout(location=2) out flat vec4 material;
layout(location=3) out float strand;

layout(location=4) in vec4 finish;
layout(location=7) in vec4 anatomy;
layout(location=4) out vec4 body;
layout(location=5) out vec3 localNormal;
layout(location=6) out vec3 viewUp;

layout(location=5) in uvec4 joints;
layout(location=6) in vec4 weights;
layout(location=8) in vec4 shape;
layout(location=9) in vec3 normalDelta;
struct Bone { mat4 transform; vec4 realPart; vec4 dualPart; };
layout(binding=1,std430) readonly buffer Palette { vec4 options; vec4 drivers[3]; Bone bones[]; };

vec3 rotateBy(vec4 q,vec3 v) {
    return v+2.*cross(q.xyz,cross(q.xyz,v)+q.w*v);
}

// Same hemisphere selection and translation as the CPU contact/strain solver.
void dualBlend(vec3 bindPoint, vec3 bindNormal, inout vec4 point, inout vec3 normal, inout vec3 up) {
    int largest=0;
    for(int k=1;k<4;++k)
        if(weights[k]>weights[largest]) largest=k;
    if(weights[largest]==1.) return;
    vec4 anchor=bones[joints[largest]].realPart;
    vec4 q=vec4(0), d=vec4(0);
    for(int k=0;k<4;++k) {
        vec4 r=bones[joints[k]].realPart;
        float w=dot(anchor,r)<0. ? -weights[k] : weights[k];
        q+=w*r;
        d+=w*bones[joints[k]].dualPart;
    }
    float len=length(q);
    if(len<1e-7) return;
    q/=len;
    vec3 t=(2./len)*(q.w*d.xyz-d.w*q.xyz+cross(q.xyz,d.xyz));
    point.xyz=mix(point.xyz,rotateBy(q,bindPoint)+t,options.x);
    normal=mix(normal,rotateBy(q,bindNormal),options.x);
    up=mix(up,rotateBy(q,vec3(0,1,0)),options.x);
}

void main() {
    gl_PointSize=1;
    body=anatomy;
    localNormal=restNormal;
    if (pc.mode==3 || pc.mode==7) {
        gl_Position=vec4(gl_VertexIndex==1?3:-1,gl_VertexIndex==2?3:-1,0,1);
        gl_Position.z=1.;
        tint=vec3(gl_Position.xy,1);
        return;
    }
    vec4 point=vec4(pos,1);
    vec3 normal=restNormal;
    vec3 headUp=vec3(0.,1.,0.);
    if(any(greaterThan(weights,vec4(0)))) {
        int id=int(shape.w);
        float weight=drivers[id/4][id%4];
        vec3 bindPoint=pos+weight*shape.xyz;
        vec3 bindNormal=restNormal+weight*normalDelta;
        mat4 skin=weights.x*bones[joints.x].transform+weights.y*bones[joints.y].transform
                 +weights.z*bones[joints.z].transform+weights.w*bones[joints.w].transform;
        point=skin*vec4(bindPoint,1.);
        headUp=mat3(skin)*headUp;
        vec3 rotated=mat3(skin)*bindNormal;
        if(options.x>0.) dualBlend(bindPoint,bindNormal,point,rotated,headUp);
        if(dot(rotated,rotated)>1e-10) normal=normalize(rotated);
    }
    if (pc.mode==5 && (finish.x==14. || finish.x==15.))
        point.y+=.004*sin(pc.pixel.x*2.1);
    gl_Position=pc.vp*point;
    if (pc.mode==11 || pc.mode==12) {
        // The overlay width slot carries the active joint in inspection passes.
        float influence=dot(weights, vec4(equal(joints,uvec4(pc.width))));
        float light=.52+.55*max(0.,dot(normal,normalize(vec3(-.55,.8,.65))));
        tint=pc.mode==12 ? mix(color,vec3(1.,.57,.12),influence)*light :
            mix(mix(vec3(.10,.14,.30),vec3(.06,.91,.88),smoothstep(0.,.5,influence)),
                vec3(1.,.39,.09),smoothstep(.5,1.,influence))*(.72+.28*light);
        return;
    }
    if (pc.mode==10) {
        // Reuse interpolants for two positions on the very same triangle.
        tint=pos;
        viewNormal=point.xyz;
        return;
    }
    if (pc.mode==9 || pc.mode==8 || pc.mode==4 || pc.mode==5 || pc.mode==6) {
        // Recover the camera basis from the corrected projection (Vulkan flips Y).
        mat3 rows=transpose(mat3(pc.vp));
        vec3 right=normalize(rows[0]), up=-normalize(rows[1]);
        vec3 towardCamera=cross(right,up);
        viewNormal=normal*mat3(right,up,towardCamera);
        if (finish.x==4. && anatomy.w< -1.5)
            localNormal=point.xyz*mat3(right,up,towardCamera);
        viewUp=headUp*mat3(right,up,towardCamera)/max(length(headUp),1e-5);
        tint=(pc.mode==4 || pc.mode==8) ? viewNormal : color;
        material=finish;
        strand=fiber;
        if (pc.mode==6) {
            float width=float(pc.ink>>24)*.1*(finish.x==2. ? .74 : 1.);
            if (finish.x==2. && fiber>0.) {
                float taper=1.-smoothstep(.82,1.,anatomy.z);
                width*=mix(1.,.36+.98*taper,hairInkStrength());
            }
            gl_Position.xy+=viewNormal.xy*vec2(1,-1)*pc.pixel*width*gl_Position.w;
            gl_Position.z+=(pc.vp[3][3]==1. ? .000002 : .000025)*gl_Position.w;
        }
    } else if (pc.mode==0) {
        if ((pc.background >> 24) == 3u) {
            strand = fiber;
            if (fiber < 0.) {
                viewNormal = gl_Position.xyw;
                tint = color;
                return;
            }
            mat3 rows = transpose(mat3(pc.vp));
            vec3 right = normalize(rows[0]), up = -normalize(rows[1]);
            vec3 n = normal * mat3(right, up, cross(right, up));
            float key = max(0., dot(n, normalize(vec3(-.62,.82,.72))));
            float fill = max(0., dot(n, normalize(vec3(.9,.25,.66))));
            float rim = max(0., dot(n, normalize(vec3(.64,.52,-.56))));
            tint = color * (vec3(.51,.53,.59) + key*vec3(.61,.56,.49) + fill*vec3(.21,.23,.27))
                 + rim*rim*vec3(.19,.23,.32);
            return;
        }
        float light=0.64+0.38*max(0,dot(normal,normalize(vec3(-.55,.8,.65))))
                        +0.17*max(0,dot(normal,normalize(vec3(1,.2,-.75))));
        tint=color*light;
        if (fiber>0.) {
            mat3 rows=transpose(mat3(pc.vp));
            vec3 viewDir=cross(normalize(rows[0]),-normalize(rows[1]));
            float facing=clamp(dot(viewDir,normal),0.,1.);
            float band=exp(-pow(abs((fiber-952.)/11.),2.));
            float edge=pow(1.-facing,3.);
            float sheen=pow(max(0.,dot(normal,normalize(viewDir+vec3(-.32,.53,.08)))),12.);
            tint=color*light*(.72+.34*facing)+(.21*band*facing+.11*sheen+.085*edge)*mix(color,vec3(1),.66);
        }
    } else {
        bool ortho=pc.vp[0][3]==0.0 && pc.vp[1][3]==0.0 && pc.vp[2][3]==0.0;
        gl_Position.z-=(ortho ? 0.000003 : 0.00008)*gl_Position.w;
        tint=color;
    }
}
