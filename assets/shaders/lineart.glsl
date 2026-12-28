// Positions travel with the skin. All distances below use a 1,800-unit rest body.
layout(location=4) in vec4 body;
layout(location=5) in vec3 localNormal;
layout(location=6) in vec3 viewUp;
layout(binding=2,std430) readonly buffer LineSettings {
    vec4 color;
    vec4 pen;            // full width (physical pixels), sensitivity, distance fade, angle fade
    vec4 upper;          // mandible, neck, torso, arms
    vec4 lower;          // hands, legs, feet, freehand
    vec4 proportions;    // head scale, hip height, number of brush samples, softness
    vec4 jawStyle;       // x = shadow strength
    vec4 cloth;          // shade of the garments and strength of their folds
    vec4 braid;          // colour of the drawn braids, w=0 without them
    vec4 points[];       // w=0 starts a new path
} lines;

float windowed(float x, float a, float b, float feather) {
    return smoothstep(a,a+feather,x)*(1.-smoothstep(b-feather,b,x));
}
// Integrate the coverage of a narrow band in pixel units, including subpixel tips.
float nib(float field, float weight) {
    float gradient=length(vec2(dFdx(field),dFdy(field)));
    float d=abs(field)/max(gradient,1e-5);
    float r=.5*lines.pen.x*weight;
    float blur=.45+lines.proportions.w*.59;
    return (1.-smoothstep(r-blur,r+blur,d))*min(2.*r,1.);
}

// Modify only the lighting normal. The skinned up axis keeps the terminator
// attached to the mandible as the head turns or inclines.
float jawEdge(float depth, float ny) {
    float u=clamp((96.-depth)/72.,0.,1.);
    return -4.+u*(29.+u*(5.+10.*u))+2.2*ny;
}
float jawPlane(inout vec3 normal) {
    if (lines.jawStyle.x<=0. || body.y==0. || body.w< -9.) return 0.;
    float scale=lines.proportions.x;
    float h=(body.y-1800.)*scale+225.;
    float depth=body.z*scale, side=abs(body.x)*scale;
    float mask=windowed(h,-30.,61.,23.)*windowed(depth,19.,100.,23.)
              *(1.-smoothstep(53.,68.,side));
    if (mask<=0.) return 0.;
    float ny=normalize(localNormal).y;
    float d=h-jawEdge(depth,ny);
    float underside=(1.-smoothstep(-2.,.25,d))*smoothstep(-27.,-12.,d);
    float plane=mask*.8*lines.jawStyle.x*(1.-smoothstep(-.45,.1,ny));
    normal=normalize(normal-viewUp*(.42*plane*underside));
    return plane*underside;
}

vec3 lineArt(vec3 base) {
    if (lines.color.a==0. || lines.pen.x<=0. || body.y==0. || body.w< -9.) return base;
    vec3 p=body.xyz;
    vec3 n=normalize(localNormal);
    vec3 eye=normalize(viewNormal);
    float x=abs(p.x), z=p.z;
    float facing=abs(eye.z);
    float scale=lines.proportions.x;
    float hip=lines.proportions.y;
    float head=1800.-225./scale;
    float h=(p.y-head)*scale, depth=z*scale, side=x*scale;
    float pixel=max(1e-4,min(length(dFdx(p)),length(dFdy(p))));
    float zoom=mix(1.,1.-smoothstep(.55,2.8,pixel),lines.pen.z);
    float visible=mix(1.,smoothstep(.015,.45,facing),lines.pen.w);
    float response=smoothstep(.0,.045,abs(body.w)*(.3+lines.pen.y*2.));
    float front=smoothstep(.08,.55,n.z);
    float sensitivity=lines.pen.y;

    // Ascending lower border. The turn below the ear and the chin are tapered
    // separately. Let the local plane of the jaw modulate the stroke.
    float edge=jawEdge(depth,n.y);
    float jawMask=windowed(depth,22.,101.,15.)*smoothstep(4.,18.,side)
                *smoothstep(.19,.60,abs(n.x))*smoothstep(-.44,-.06,n.z)*(1.-smoothstep(.16,.62,n.y));
    // Seen from below, let the underside read as a single plane. Fade the
    // inner tips first and keep a short accent near the mandibular angles.
    float below=smoothstep(.12,.86,-viewUp.z)*smoothstep(0.,.65,lines.pen.w);
    jawMask*=mix(1.,.55*(1.-smoothstep(41.,85.,depth)),below);
    float jaw=nib(h-edge,1.23*jawMask)*jawMask*(.71+.29*response)
              *smoothstep(.06,.37,facing);
    // Follow the paired cervical bands down toward the inner clavicles.
    float v=clamp((h+93.)/116.,0.,1.);
    float neckMask=windowed(h,-95.,19.,28.)*smoothstep(12.,39.,depth)
                  *(1.-smoothstep(70.,86.,depth))*smoothstep(-.1,.3,n.z);
    float tendon=nib(side-(14.+v*(42.-16.*v))+.16*(depth-51.),.87*neckMask)*neckMask;
    float ink=max(jaw*lines.upper.x,tendon*.89*lines.upper.y);

    // Parameterize the trunk between the pelvis and the base of the neck.
    float y=900.+(p.y-hip)*675./max(head-hip,1.);
    float chest=front*smoothstep(15.,65.,z);
    float collar=windowed(x,9.,148.,32.);
    float pec=windowed(x,4.,129.,29.);
    float absMask=windowed(x,4.,62.,21.)*windowed(y,1150.,1338.,39.);
    float trunk=nib(y-(1445.+.1*x+.00115*x*x+4.*n.y),collar)*collar;
    trunk=max(trunk,nib(y-(1342.+.005*(x-46.)*(x-46.)+8.*n.y),pec)*pec);
    trunk=max(trunk,.74*nib(p.x,.8)*windowed(y,1360.,1430.,25.));
    trunk=max(trunk,.62*nib(sin((y-1154.-x*.3+.0045*x*x-5.*n.y)*.05236),.81*absMask)*absMask);
    trunk=max(trunk,.51*nib(x-52.-.038*(y-1250.)+.00087*(y-1250.)*(y-1250.)-7.*n.x*sign(p.x),.8)
                            *windowed(y,1130.,1330.,62.));
    ink=max(ink,trunk*chest*lines.upper.z*(.72+.28*response));

    float back=smoothstep(.08,.65,-n.z);
    float scapula=nib(y-1320.-.8*x+9.*n.y,.76)*windowed(x,47.,137.,40.);
    float spine=nib(p.x,.74)*windowed(y,1170.,1470.,98.);
    ink=max(ink,back*max(scapula,spine)*.62*lines.upper.z);

    // Contours that turn away from the camera and creases in concave areas.
    // Only the limb masks admit these secondary marks.
    float arm=smoothstep(163.,240.,x)*windowed(y,680.,1540.,55.);
    float hand=smoothstep(620.,713.,x+.39*(1450.-y));
    float legs=windowed(p.y/hip,.01,1.01,.12)*(1.-smoothstep(170.,225.,x));
    float feet=1.-smoothstep(100.,165.,p.y*900./hip);
    // A short deltoid insertion, inner elbow fold and the inferior patella.
    float tip=windowed(x,184.,258.,32.);
    float shoulder=nib(y-1393.-.016*(x-202.)*(x-202.)-10.*n.y,.81*tip)*tip;
    float fold=windowed(x,350.,415.,31.);
    float elbow=nib(y-1283.-.23*(x-385.)-7.*n.y,.84*fold)*fold;
    ink=max(ink,max(shoulder,elbow)*arm*front*.84*lines.upper.w);
    float legY=p.y*900./hip;
    float knee=nib(legY-493.-.009*(x-112.)*(x-112.)+6.*n.y,.9)*windowed(x,74.,151.,28.);
    float shin=nib(x-124.+.086*(legY-350.)-9.*abs(n.x),.77)*windowed(legY,219.,464.,114.);
    ink=max(ink,max(knee,shin*.58)*front*legs*.84*lines.lower.y);
    float limbs=max(arm*mix(lines.upper.w,lines.lower.x,hand),legs*mix(lines.lower.y,lines.lower.z,feet));
    float crease=nib(body.w+.044-.029*sensitivity,.86);
    float turn=nib(facing-.19,.72)*response;
    ink=max(ink,limbs*max(crease*.86,turn*.68)*sensitivity*zoom);

    // Project each short brush segment onto the local tangent plane. Reject
    // distant layers so a stroke on the palm cannot show through the dorsum.
    float art=0.;
    float blur=.45+.59*lines.proportions.w;
    for(int i=1;i<int(lines.proportions.z);++i) {
        if(lines.points[i].w==0.) continue;
        vec3 a=lines.points[i-1].xyz, b=lines.points[i].xyz;
        vec3 d=b-a;
        vec3 delta=p-a-d*clamp(dot(p-a,d)/max(dot(d,d),1e-6),0.,1.);
        vec3 tangent=delta-n*dot(n,delta);
        float dist=length(tangent)/pixel;
        art=max(art,(1.-smoothstep(.5*lines.pen.x-blur,.5*lines.pen.x+blur,dist))*min(1.,lines.pen.x)
                     *(1.-smoothstep(2.,6.,length(delta))));
    }
    ink=max(ink,art*lines.lower.w);
    return mix(base,lines.color.rgb,clamp(ink*visible*zoom*lines.color.a,0.,1.));
}
