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
#include "cloth.glsl"
vec3 celestial() {
    int role=int(material.x);
    vec3 n=length(viewNormal)>.0001 ? normalize(viewNormal) : vec3(0,0,1);
    bool faceted=role==4 && body.w< -1.5;
    if (faceted) {
        vec3 plane=cross(dFdy(localNormal),dFdx(localNormal));
        if (length(plane)>1.e-14)
            n=normalize(mix(n,normalize(plane)*sign(plane.z),.86));
    }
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
    if (faceted) {
        float facet=.5+.5*cos(11.*n.x+9.*n.y);
        result=tint*(.32+.6*lit+material.z+.37*facet)
             + vec3(.22,.48,.75)*facet*(.18+.5*rim+.32*max(-n.y,0.))
             + glint*.84;
    }
    if(role==3 || role==4) {
        // Round off bright reflections without losing the hue of gold or gemstones.
        vec3 excess=max(result-.78,vec3(0));
        result=min(result,vec3(.78))+.22*excess/(.22+excess);
    }
    if (garment()) {
        // Flat colour with one tone of shade. The folds belong to the same tone.
        int kind=garmentKind();
        float fill=band(diffuse+.10*n.y,split+.13,.012)*(1.-folded(kind));
        vec3 flat_=tint*mix(lines.cloth.rgb,light,fill)+tint*material.z;
        result=mix(result,flat_+rim*pc.style.z*.10,lines.cloth.a);
        if (kind!=MANTLE && lines.braid.a>0.) {
            vec2 line=cutEdge(kind) ? vec2(1.) : braid(kind);
            vec3 gold=lines.braid.rgb*mix(vec3(1.),lines.cloth.rgb,.55*(1.-fill));
            result=mix(result,unpackUnorm4x8(pc.ink).rgb,.55*line.y);
            result=mix(result,gold,line.x);
        }
    }
    result=mix(result,unpackUnorm4x8(pc.ink).rgb,lockLine);
    return result*mix(vec3(1.),vec3(.56,.44,.42),underJaw);
}

// Layered crystal in the object studio. The rest coordinates keep the glow
// attached to the liquid as the camera or the whole piece moves.
vec4 crystal(bool liquid) {
    vec3 n=normalize(viewNormal+vec3(0,0,.00001));
    float f=clamp(abs(n.z),0.,1.);
    float fresnel=pow(1.-f,2.);
    vec3 r=reflect(vec3(0,0,-1),n);
    float panel=band(r.y+.12*r.x,.22,.06)*(1.-band(r.y+.12*r.x,.69,.05));
    panel*=band(-r.x,.51,.052)*(1.-band(-r.x,.9,.045));
    float streak=1.-band(abs(r.x-.89+.08*r.y),.036,.018);
    streak*=band(r.y,-.3,.16)*(1.-band(r.y,.54,.05))*band(r.z,-.32,.12);
    float sun=max(0.,dot(r,normalize(pc.sun.xyz)));
    float light=material.y*pc.style.w*(.44*panel+.49*streak+.69*pow(sun,130.)+.12*pow(sun,12.));
    if (liquid) {
        float h=body.w;
        float wave=.026*sin(body.x*127.+body.z*37.)+.021*cos(body.z*148.-body.x*35.);
        float caustic=1.-band(abs(h-.21-wave),.013,.016);
        vec3 deep=vec3(.08,.039,.32);
        vec3 c=mix(deep,tint,smoothstep(.12,1.12,h+wave));
        float arc=pow(max(0.,1.-abs(h-.27-wave)*4.),2.);
        c+=tint*(.46*pow(1.-f,1.45)+.18*caustic+.15*arc+.7*(material.z-.3));
        c+=vec3(.32,.62,.78)*smoothstep(.9,1.,h);
        float rings=sin(length(body.xz-vec2(.018,-.009))*315.+15.*wave);
        vec3 top=tint*(.97+.037*rings)+vec3(.2,.16,.17);
        c=mix(c,top,smoothstep(.62,.94,n.y)*step(.96,h));
        return vec4(c+light*.24,.79+.17*fresnel);
    }
    vec3 c=mix(vec3(.08,.11,.34),tint,clamp(.31+.39*n.y+.55*fresnel,0.,1.));
    c+=vec3(.37,.8,.98)*fresnel+light;
    c+=vec3(.15,.11,.37)*pow(max(0.,-r.y),7.);
    float strip=1.-band(abs(n.x-.64+.12*n.y),.054,.019);
    strip+=.62*(1.-band(abs(n.x+.72-.11*n.y),.034,.017));
    light+=material.z*material.y*(3.2*strip+.25*pow(f,6.));
    c+=tint*material.z*(1.+3.7*strip);
    return vec4(c,clamp(.085+.79*fresnel+.87*light+.11*abs(r.y),0.,.97));
}

// Saturated dye at the far wall and a clear, reflective near surface.
// The meniscus and the light paths are independent, editable meshes inside.
vec4 essence(vec3 n) {
    float h=clamp(body.w,0.,1.);
    float f=clamp(abs(n.z),0.,1.);
    float rim=pow(1.-f,1.3);
    float pool=exp(-h*9.);
    float edge=band(h,.965,.028);
    vec3 dye=pow(tint,vec3(1.3))*(.4+.81*pool+.18*h+.09*rim+.46*material.z);
    dye+=tint.zxy*.21*pool;
    if (!gl_FrontFacing)
        return vec4(dye*(.34+.8*f)+tint*pool*.4,1.);
    float stria=band(n.x,.65,.05)*(1.-band(n.x,.82,.04));
    float surface=band(n.y,.62,.1)*edge;
    float ripple=sin(656.*length(body.xz-vec2(.002,-.004)));
    vec3 c=dye*(1.+rim+.39*edge)+(.12+.35*rim)*edge;
    c+=material.y*(.23*stria+.34*rim);
    c=mix(c,tint*(1.2+.08*ripple)+.22+.035*ripple,surface);
    return vec4(c,clamp(.06+.75*rim+.43*edge+.45*surface,.06,.94));
}

// A luminous spiral behind a clear shell, with separate glass highlights.
vec4 solarOrb(vec3 n) {
    float t=pc.pixel.x, charge=pc.pixel.y;
    float r=length(n.xy);
    float a=atan(n.y,n.x+.000001);
    float pulse=.93+.07*sin(t*3.2);
    float swirl=a+3.7*r+.25*sin(4.*a+7.*r)-t*.65;
    float stream=pow(.5+.5*cos(4.*swirl),6.)*smoothstep(.08,.35,r)*(1.-smoothstep(.65,.96,r));
    float vein=pow(.5+.5*cos(8.*swirl+sin(5.*a)),15.);
    float core=exp(-6.*r*r);
    vec3 base=mix(tint*tint*.38,tint,.52*core+.12+.19*n.y);
    float energy=material.z*pulse*(1.+charge);
    base+=energy*(tint*(.71*stream+.23*vein+.42*core)+vec3(1.,.91,.78)*pow(core,7.));
    base+=mix(tint,vec3(1.),.57)*pow(1.-abs(n.z-.18),10.);
    vec2 q=n.xy-vec2(-.42,.57);
    float shine=length(vec2(q.x+q.y,(q.y-q.x)*2.25));
    base+=vec3(1.,.96,.9)*material.y*(1.-smoothstep(.29,.34,shine));
    return vec4(base,1.);
}
vec4 aura(vec3 n) {
    // Tightly focused cores and wider sheaths share one additive pass.
    float softness=pow(clamp(n.z,0.,1.),mix(6.5,.24,material.y));
    return vec4(tint*(.76+.92*material.y),material.z*softness);
}

vec4 cabochon(vec3 n) {
    float f=clamp(n.z,0.,1.);
    float edge=pow(1.-f,1.6);
    float core=smoothstep(-.14,.67,n.y+.3*n.x);
    float edgeLight=pow(1.-abs(f-.36),6.);
    vec3 body=tint*(.28+.64*core+.14*smoothstep(.2,.95,-n.y)+material.z+.36*edge+.5*edgeLight);
    body+=pow(core,4.)*.13*max(0.,f);
    float glint=1.-band(length((n.xy-vec2(.32,.39))*vec2(1.,1.3)),.218,.018);
    float line=1.-band(abs(f-.42),.05,.025);
    vec3 shine=vec3(glint)+.67*line*mix(tint,vec3(1.),.65)+.22*pow(max(0.,n.y),3.);
    shine+=.54*band(-n.y,.76,.09)*pow(max(0.,1.-abs(n.x-.23)),5.);
    return vec4(body+shine*material.y,1.);
}

// Vertical softboxes reflected by a turned, mirror-polished fitting.
vec4 polished(vec3 n) {
    vec3 r=reflect(vec3(0,0,-1),n);
    float u=atan(r.x,r.z+.00001);
    float horizon=band(r.y,.06,.055);
    float left=1.-band(abs(u+1.32),.14,.045);
    float right=1.-band(abs(u-1.18),.19,.045);
    float shine=(1.-band(abs(u-.36),.38,.11))*band(r.y,.18,.14);
    float edge=1.-band(abs(abs(u)-2.45),.12,.08);
    float sun=pow(max(0.,dot(r,normalize(vec3(.45,.64,.65)))),14.);
    float depth=pow(1.-abs(n.z),1.7);
    float bright=.28+.56*horizon+.28*r.x+.51*exp(-6.*u*u)+.5*edge;
    bright+=.26*band(-r.y,.8,.1)-.15*depth;
    vec3 metal=mix(tint*tint,tint,smoothstep(.05,1.,bright))*max(.24,bright);
    metal+=(.72*right+.55*left+.28*shine+.8*sun)*vec3(1.,.82,.47);
    metal+=.4*tint*edge;
    metal*=1.-.32*band(depth,.7,.09);
    return vec4(mix(tint,metal,material.y)+tint*material.z,1.);
}

vec3 studioBackdrop(vec2 uv) {
    float halo = 1. - smoothstep(.0, 1.32, length(uv + vec2(.12,.32)));
    return vec3(.145,.17,.22) + vec3(.14,.16,.20)*halo;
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
    } else if(pc.mode==5) {
        vec3 n=normalize(viewNormal+vec3(0,0,.00001));
        if (material.x==15.) {
            float glow=pow(max(0.,n.z),5.)*(.85+.12*sin(pc.pixel.x*3.2)+pc.pixel.y);
            outColor=vec4(tint,material.z*glow*(1.-smoothstep(.75,.89,n.z)));
        } else if (material.x==14.) outColor=solarOrb(n);
        else if (material.x==13.) outColor=polished(n);
        else if (material.x==12.) outColor=cabochon(n);
        else if (material.x==11.) outColor=aura(n);
        else if (material.x==10.) outColor=essence(n);
        else if (material.x>=8.) outColor=crystal(material.x==9.);
        else outColor=vec4(lineArt(celestial()),1);
    } else if(pc.mode==6) {
        if (material.w<.5) discard;
        float tintMix=.10;
        if(material.x==2. && strand>0.)
            tintMix+=hairInkStrength()*(.26+.18*smoothstep(.80,1.,body.z));
        outColor=vec4(mix(unpackUnorm4x8(pc.ink).rgb,tint,tintMix),1);
    } else if(pc.mode==7) {
        // Soft, low-contrast light behind the working area, away from the edges.
        uint theme = pc.background >> 24;
        if (theme == 3u) {
            outColor = vec4(studioBackdrop(tint.xy), 1.);
            return;
        }
        if (theme != 0u) {
            vec2 uv = tint.xy;
            float glow = 1. - smoothstep(.0, 1.45, length(uv + vec2(.09,.22)));
            float sky = clamp(.5 + .27 * uv.x - .23 * uv.y, 0., 1.);
            vec3 base = theme == 2u
                ? mix(vec3(.806,.815,.829), vec3(.831,.848,.859), sky)
                : mix(vec3(.039,.043,.055), vec3(.047,.064,.075), sky);
            vec3 mist = theme == 2u ? vec3(.923,.926,.932) : vec3(.123,.131,.154);
            outColor = vec4(mix(base, mist, .84 * glow), 1.);
            return;
        }
        vec3 bg=unpackUnorm4x8(pc.background).rgb;
        float halo=1.-smoothstep(.0,1.36,length(tint.xy+vec2(0,.16)));
        outColor=vec4(mix(bg*(.77-.11*tint.y),vec3(1),.37*halo),1);
    } else if (pc.mode == 0 && (pc.background >> 24) == 3u && strand < 0.) {
        // Dissolve the edge of the floor into the same light as the cyclorama.
        vec3 bg = studioBackdrop(viewNormal.xy / viewNormal.z);
        vec3 ground = tint;
        if (body.w > .5) {
            // One line per metre, faded where they would become denser than the pixels.
            vec2 width = max(fwidth(body.xy), vec2(1e-5));
            vec2 line = 1. - smoothstep(vec2(.006), vec2(.006) + 1.5 * width, abs(fract(body.xy + .5) - .5));
            line *= 1. - smoothstep(.08, .35, width);
            ground += .085 * max(line.x, line.y);
        }
        outColor = vec4(mix(bg, ground, smoothstep(.0, .44, -strand - 1.)), 1.);
    } else
        outColor=vec4(tint,1);
}
