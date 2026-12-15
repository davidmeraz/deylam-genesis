#version 450
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in float fiber;
layout(location=0) out vec3 tint;
layout(push_constant) uniform State { mat4 vp; int width; int mode; } pc;

void main() {
    gl_PointSize=1;
    if (pc.mode==3) {
        gl_Position=vec4(gl_VertexIndex==1?3:-1,gl_VertexIndex==2?3:-1,0,1);
        tint=vec3(1);
        return;
    }
    gl_Position=pc.vp*vec4(pos,1);
    if (pc.mode==4) {
        // Recover the camera basis from the corrected projection (Vulkan flips Y).
        mat3 rows=transpose(mat3(pc.vp));
        vec3 right=normalize(rows[0]), up=-normalize(rows[1]);
        tint=normal*mat3(right,up,cross(right,up));
    } else if (pc.mode==0) {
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
