#version 450
#extension GL_GOOGLE_include_directive : require
#include "state.glsl"
layout(location=0) in vec3 tint;
layout(location=0) out vec4 outColor;
layout(location=1) in vec3 viewNormal;
layout(location=2) in flat vec4 material;
layout(location=3) in float strand;
layout(binding=0,std430) readonly buffer Overlay { uint pixels[]; };

vec3 clay(vec3 n) {
    vec3 key=normalize(vec3(-.65,.83,.54));
    float diffuse=clamp((dot(n,key)+.22)/1.22,0.,1.);
    float sheen=pow(max(0.,dot(n,normalize(key+vec3(0,0,1)))),28.);
    float rim=pow(1.-abs(clamp(n.z,-1.,1.)),3.)*smoothstep(-.6,.5,n.x);
    return mix(vec3(.26,.23,.32),vec3(.93,.85,.79),diffuse)
        + vec3(.13,.12,.1)*sheen + vec3(.34,.36,.46)*rim;
}
float band(float x, float threshold, float feather) {
    float w=max(feather, .55*fwidth(x)+.0001);
    return smoothstep(threshold-w,threshold+w,x);
}
#include "lineart.glsl"
vec3 celestial() {
    int role=int(material.x);
    vec3 n=length(viewNormal)>.0001 ? normalize(viewNormal) : vec3(0,0,1);
    float underJaw=jawPlane(n);
    vec3 key=pc.sun.xyz;
    vec3 light=unpackUnorm4x8(pc.light).rgb;
    vec3 shade=unpackUnorm4x8(pc.shade).rgb;
    float facing=clamp(n.z,0.,1.);
    float diffuse=dot(n,key);
    float softness=pc.style.x;
    float split=pc.sun.w;
    // Broad lit cheeks and a warmer terminator on the face.
    if (role==1) {
        split-=.19;
        softness+=.07;
        shade=mix(shade,vec3(1.,.62,.59)*light,.46);
    }
    float lit=band(diffuse,split,softness);
    float halfTone=band(diffuse,split+.37,softness+.06);
    // Broaden the light on the central face while keeping a narrow
    // terminator at the nose and the original shadow along the jaw.
    if (role==1 && strand<0.) {
        float fill=clamp(-strand,0.,1.);
        lit=mix(lit,.38+.62*band(diffuse,split-.18,softness+.08),fill);
        halfTone=mix(halfTone,.64+.36*halfTone,fill);
    }
    float gloss=material.y*pc.style.w;
    float spec=dot(n,normalize(key+vec3(0,0,1.001)));
    float rim=band(1.-facing,.68,.09)*smoothstep(-.65,.65,dot(n.xy,-key.xy));
    vec3 base=tint*mix(mix(vec3(1),shade,pc.style.y),light,lit);
    base*=.96+.09*halfTone;
    float shine=.42*band(spec,.958,.023);
    float lockLine=0.;
    if (role==2) {
        // Broken highlight across the locks with a soft secondary fringe.
        float level=strand>0. ? (strand-952.)*.09 : (spec-.94)*18.;
        float streak=1.-band(abs(level-.38*n.x),.58,.14);
        shine=(.47*streak+.18*exp(-level*level))*facing+.22*band(spec,.937,.018);
        base*=.88+.17*facing;
        // Painted ribbon highlights stay in lock coordinates under head motion.
        float ribbon=clamp(-body.w,0.,1.);
        float x=body.x, u=body.z;
        float field=level+.18*sin(15.*x+6.*u)+.10*sin(31.*x)-.37*n.x;
        float flash=1.-band(abs(field),.61,.09);
        float edge=band(abs(x),.95,.018);
        float root=smoothstep(.01,.26,u);
        vec3 paper=tint*mix(mix(vec3(1.),shade,pc.style.y*.72),light,.30+.70*lit);
        paper*=mix(.80,1.03,root)*(1.-.15*edge);
        base=mix(base,paper,ribbon);

        // Trace the visible lips of the ribbon. Convert transverse distance
        // to pixels so fine locks retain their color as the camera pulls back.
        float dx=max(length(vec2(dFdx(x),dFdy(x))),.0001);
        float pixels=(1.-abs(x))/dx;
        float weight=smoothstep(.04,.38,u)*(1.-.82*smoothstep(.78,1.,u));
        float width=float(pc.ink>>24)*.1;
        float edgeInk=1.-smoothstep(-.4,.6,pixels-width*weight);
        float thin=1.-smoothstep(.22,.65,dx);
        lockLine=hairInkStrength()*material.w*mix(.45,1.,ribbon)*thin*edgeInk*weight*min(width,1.);
        shine=mix(shine,(.67*flash+.09*streak)*root*facing*(1.-edge),ribbon);
    } else if (role==3 || role==4) {
        float reflection=reflect(vec3(0,0,-1),n).y+.24*n.x;
        float stripe=1.-band(abs(reflection-.32),.14,.035);
        base*=.79+.32*band(reflection,.04,.04);
        shine=.36*stripe+.55*band(spec,.935,.015)+.16*band(-reflection,.74,.04);
        if(role==4) base+=tint*.38*band(-n.y,.15,.08);
    } else if (role==6 || role==7) {
        // The drawn lashes and iris layers must remain legible even in shadow.
        base=mix(tint,base,.16);
        shine=role==6 ? .26*band(spec,.986,.006) : 0.;
        rim=0.;
    }
    vec3 glint=mix(tint,light,role==2 ? .63 : .9)*shine*gloss;
    vec3 result=base+glint+rim*pc.style.z*mix(tint,light,.65)*.62+tint*material.z;
    if(role==3 || role==4) {
        // Round off bright reflections without losing the hue of gold or gemstones.
        vec3 excess=max(result-.78,vec3(0));
        result=min(result,vec3(.78))+.22*excess/(.22+excess);
    }
    result=mix(result,unpackUnorm4x8(pc.ink).rgb,lockLine);
    return result*mix(vec3(1.),vec3(.56,.44,.42),underJaw);
}

void main() {
    if (pc.mode==3)
        outColor=unpackUnorm4x8(pixels[int(gl_FragCoord.y)*pc.width+int(gl_FragCoord.x)]);
    else if(pc.mode==10) {
        // Perspective and foreshortening cancel in the ratio. The two
        // derivatives use the same screen-space barycentric coordinates.
        float rest=length(cross(dFdx(tint),dFdy(tint)));
        vec3 area=cross(dFdx(viewNormal),dFdy(viewNormal));
        float ratio=rest>1.e-14 ? length(area)/rest : 1.;
        vec3 signal=ratio<1. ? vec3(.07,.61,1.) : vec3(1.,.32,.12);
        vec3 base=mix(vec3(.62,.62,.68),signal,smoothstep(.1,.5,abs(1.-ratio)));
        vec3 n=length(area)>1.e-14 ? normalize(area) : vec3(0,0,1);
        float light=.53+.47*abs(dot(n,normalize(vec3(.4,.8,.65))));
        outColor=vec4(base*light,1);
    }
    else if(pc.mode==8) {
        vec3 n=length(tint)>0.0001 ? normalize(tint) : vec3(0,0,1);
        float gray=dot(clay(n),vec3(.21,.72,.07));
        vec3 relief = strand > 0. ? vec3(1.,.38,.17) : vec3(.15,.68,1.);
        if (body.w>0.)
            outColor=vec4(mix(vec3(gray),body.xyz*(.5+.65*gray),body.w),1);
        else
            outColor=vec4(mix(vec3(gray),relief*(.42+.65*gray),smoothstep(.12,1.05,abs(strand))),1);
    }
    else if(pc.mode==4)
        outColor=vec4(clay(length(tint)>0.0001 ? normalize(tint) : vec3(0,0,1)),1);
    else if(pc.mode==9) {
        vec3 n=length(viewNormal)>.0001?normalize(viewNormal):vec3(0,0,1);
        float underJaw=jawPlane(n);
        float gray=dot(clay(n),vec3(.21,.72,.07))*(1.-.42*underJaw);
        outColor=vec4(lineArt(vec3(gray)),1);
    } else if(pc.mode==5)
        outColor=vec4(lineArt(celestial()),1);
    else if(pc.mode==6) {
        if (material.w<.5) discard;
        float tintMix=.10;
        if(material.x==2. && strand>0.)
            tintMix+=hairInkStrength()*(.26+.18*smoothstep(.80,1.,body.z));
        outColor=vec4(mix(unpackUnorm4x8(pc.ink).rgb,tint,tintMix),1);
    } else if(pc.mode==7) {
        vec3 bg=unpackUnorm4x8(pc.background).rgb;
        float halo=1.-smoothstep(.0,1.36,length(tint.xy+vec2(0,.16)));
        outColor=vec4(mix(bg*(.77-.11*tint.y),vec3(1),.37*halo),1);
    } else
        outColor=vec4(tint,1);
}
