// Folds of the garments, drawn on the rest body like the anatomical lines. All
// distances are thousandths of 1.8 m, so the cloth keeps them in any pose.
const int PLAIN=1, DOUBLET=2, SKIRT=3, MANTLE=4, BOOTS=5;
bool garment() { return body.w< -9.; }
// The fraction of W is the height within the train.
int garmentKind() { return int(-body.w-9.999); }

// Distance to a tapered fold from a to b. Negative inside.
float fold(vec2 p, vec2 a, vec2 b, float from, float to) {
    vec2 d=b-a;
    float len=length(d), t=dot(p-a,d)/(len*len);
    float side=abs(dot(p-a,vec2(-d.y,d.x)/len));
    return max(side-mix(from,to,clamp(t,0.,1.)),max(-t,t-1.)*len);
}
float sleeveFolds(vec3 p) {
    // Along the arm from the middle of the sleeve, and across it towards the shoulder.
    vec2 q=vec2(abs(p.x)-382.,p.y-1287.);
    q=vec2(dot(q,vec2(.705,-.708)),dot(q,vec2(.708,.705)));
    float d=fold(q,vec2(4.,-46.),vec2(-34.,7.),10.,0.);
    d=min(d,fold(q,vec2(17.,-46.),vec2(42.,3.),9.,0.));
    d=min(d,fold(q,vec2(2.,46.),vec2(26.,9.),7.,0.));
    d=min(d,fold(q,vec2(-152.,-30.),vec2(-42.,-31.),2.,11.));
    d=min(d,fold(q,vec2(62.,-37.),vec2(188.,-20.),13.,2.));
    return min(d,fold(q,vec2(-128.,40.),vec2(-70.,8.),8.,0.));
}
float chestFolds(vec3 p) {
    if (p.z>10.) {
        // The strap crosses from the brooch to the hip and leaves its shadow behind.
        float d=fold(p.xy,vec2(92.,1376.),vec2(-66.,1158.),2.,8.);
        d=min(d,fold(p.xy,vec2(150.,1352.),vec2(101.,1262.),10.,0.));
        d=min(d,fold(p.xy,vec2(116.,1262.),vec2(104.,1150.),2.,17.));
        d=min(d,fold(p.xy,vec2(108.,1172.),vec2(14.,1236.),9.,0.));
        d=min(d,fold(p.xy,vec2(104.,1156.),vec2(-12.,1176.),7.,0.));
        d=min(d,fold(p.xy,vec2(-148.,1366.),vec2(-48.,1338.),9.,0.));
        d=min(d,fold(p.xy,vec2(-138.,1326.),vec2(-30.,1270.),8.,0.));
        d=min(d,fold(p.xy,vec2(-112.,1186.),vec2(-54.,1262.),10.,0.));
        return d;
    }
    vec2 q=vec2(abs(p.x),p.y);
    float d=fold(q,vec2(146.,1352.),vec2(36.,1296.),10.,0.);
    d=min(d,fold(q,vec2(108.,1172.),vec2(26.,1246.),10.,0.));
    return min(d,fold(q,vec2(0.,1420.),vec2(0.,1170.),0.,6.));
}
// A pleat that opens from the waistband to the hem, at an angle around the body.
float pleat(float angle, float y, float radius, float at, float drift, float top, float width) {
    float t=clamp((top-y)/640.,0.,1.);
    return max(abs(angle-at-drift*t)*radius-width*t,y-top);
}
float skirtFolds(vec3 p) {
    vec2 q=vec2(p.x,p.z+8.);
    float angle=abs(atan(q.x,q.y)), radius=length(q), y=p.y;
    float d=pleat(angle,y,radius,.50,.10,1010.,17.);
    d=min(d,pleat(angle,y,radius,.86,.26,1092.,30.));
    d=min(d,pleat(angle,y,radius,1.42,.18,1040.,22.));
    d=min(d,pleat(angle,y,radius,1.92,.10,1096.,34.));
    d=min(d,pleat(angle,y,radius,2.42,-.04,1010.,21.));
    d=min(d,pleat(angle,y,radius,2.84,-.10,1096.,27.));
    // The sash gathers the cloth in short folds that run away from the opening.
    vec2 r=vec2(angle*radius,y);
    d=min(d,fold(r,vec2(24.,1106.),vec2(150.,1022.),9.,0.));
    return min(d,fold(r,vec2(60.,1112.),vec2(206.,1064.),8.,0.));
}
float bootFolds(vec3 p) {
    float d=fold(p.zy,vec2(-46.,214.),vec2(24.,186.),7.,0.);
    d=min(d,fold(p.zy,vec2(-44.,174.),vec2(30.,156.),7.,0.));
    d=min(d,fold(p.zy,vec2(52.,150.),vec2(-4.,170.),6.,0.));
    return min(d,fold(p.zy,vec2(-52.,430.),vec2(-34.,250.),3.,13.));
}
// How much of the pixel lies in a fold.
float folded(int kind) {
    vec3 p=body.xyz;
    if (kind==MANTLE) {
        // Each pleat is a lit plane under the shadow of the one above.
        float v=fract(strand);
        float edge=max(fwidth(strand),1e-4);
        if (strand<0. || edge>.5) return 0.;
        return clamp(.5+(.40-v)/edge,0.,1.);
    }
    float d=1e3;
    if (kind==DOUBLET) d=abs(p.x)>172. ? sleeveFolds(p) : chestFolds(p);
    else if (kind==SKIRT) d=skirtFolds(p);
    else if (kind==BOOTS) d=bootFolds(p);
    float pixel=max(1e-3,.75*length(vec2(length(dFdx(p)),length(dFdy(p)))));
    return clamp(.5-d/pixel,0.,1.);
}
// Coverage of a line whose distance is given in thousandths. It never gets thinner
// than a pixel, and fades instead of breaking up.
vec2 thread(float d, float pixel) {
    float half_=max(1.7,.55*pixel);
    float gold=clamp(.5-(abs(d)-half_)/pixel,0.,1.);
    float edge=clamp(.5-(abs(d)-half_-.9)/pixel,0.,1.);
    return vec2(gold,edge)*min(1.,2.6/pixel);
}
// A seam of the train from one point of its pattern to another.
vec2 seam(vec2 q, vec2 a, vec2 b, float pixel) {
    float t=(q.y-a.y)/(b.y-a.y), e=q.x-mix(a.x,b.x,t);
    float slope=max(length(vec2(dFdx(e),dFdy(e))),1e-7);
    return thread(e/slope*pixel,pixel)*step(0.,t)*step(t,1.);
}
// The cut edge of the train shows behind its trim, so it takes the colour of the braid.
bool cutEdge(int kind) { return kind==SKIRT && strand<=1. && -body.w-13.>.985*.9; }
vec2 braid(int kind) {
    vec3 p=body.xyz;
    float pixel=max(1e-3,.7*length(vec2(length(dFdx(p)),length(dFdy(p)))));
    if (kind==SKIRT) {
        vec2 q=vec2(min(strand,1.-strand),(-body.w-13.)/.9);
        vec2 line=seam(q,vec2(.107,.05),vec2(.107,.54),pixel);
        line=max(line,seam(q,vec2(.107,.54),vec2(.121,1.),pixel));
        line=max(line,seam(q,vec2(.107,.54),vec2(.163,.72),pixel));
        return max(line,seam(q,vec2(.163,.72),vec2(.171,1.),pixel));
    }
    // Where two braids meet the distance jumps, and that is not a line.
    float slope=length(vec2(dFdx(strand),dFdy(strand)));
    if (slope>2.6*pixel || abs(strand)>40.) return vec2(0.);
    return thread(strand,pixel);
}
