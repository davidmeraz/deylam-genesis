// Folds of the garments, drawn on the rest body like the anatomical lines. All
// distances are thousandths of 1.8 m, so the cloth keeps them in any pose.
const int PLAIN=1, DOUBLET=2, SKIRT=3, MANTLE=4, BOOTS=5, LAYERS=6, TUNIC=7, HOOD=8, SHOES=9, SASH=10, PANELS=11, HOOD_DOWN=12, CAPE=13;
bool garment() { return body.w< -9.; }
// The fraction of W is the height within the train or the depth of the hood.
int garmentKind() { return int(-body.w-9.999); }
float patternDown(int kind) { return clamp((-body.w-10.-float(kind))/.9,0.,1.); }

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
// The hooded mantle. A stitched seam is a fold of constant width.
float stitch(vec2 p, vec2 a, vec2 b) { return fold(p,a,b,.9,.9); }
// Flat shade between three corners, in any order.
float facet(vec2 p, vec2 a, vec2 b, vec2 c) {
    vec2 u=b-a, v=c-b, w=a-c;
    float s=sign(u.x*w.y-u.y*w.x);
    float d=s*(u.x*(p.y-a.y)-u.y*(p.x-a.x))/length(u);
    d=max(d,s*(v.x*(p.y-b.y)-v.y*(p.x-b.x))/length(v));
    return max(d,s*(w.x*(p.y-c.y)-w.y*(p.x-c.x))/length(w));
}
float tunicFolds(vec3 p) {
    vec2 q=vec2(abs(p.x),p.y);
    // The armhole is a seam. The cloth under the arm stays in shade.
    float d=stitch(q,vec2(152.,1478.),vec2(140.,1420.));
    d=min(d,stitch(q,vec2(140.,1420.),vec2(134.,1352.)));
    d=min(d,facet(q,vec2(136.,1352.),vec2(146.,1230.),vec2(104.,1272.)));
    d=min(d,fold(q,vec2(118.,1196.),vec2(70.,1214.),6.,0.));
    if (p.z>0.) {
        d=min(d,fold(p.xy,vec2(66.,1410.),vec2(-72.,1192.),1.,8.));
        d=min(d,fold(p.xy,vec2(96.,1190.),vec2(8.,1232.),8.,0.));
        d=min(d,fold(p.xy,vec2(128.,1404.),vec2(92.,1330.),9.,0.));
        return min(d,fold(p.xy,vec2(-126.,1372.),vec2(-66.,1352.),6.,0.));
    }
    d=min(d,abs(p.x)-.9);
    return min(d,fold(q,vec2(112.,1210.),vec2(58.,1290.),9.,0.));
}
float layerFolds(vec3 p) {
    float u=min(strand,1.-strand), v=patternDown(LAYERS);
    float across=max(length(vec2(dFdx(strand),dFdy(strand))),1e-7);
    float pixel=max(1e-3,.75*length(vec2(length(dFdx(p)),length(dFdy(p)))));
    // Pattern columns as thousandths, whatever the width of the cloth is there.
    float scale=pixel/across;
    vec2 q=vec2(p.x,p.z+8.);
    float angle=abs(atan(q.x,q.y)), radius=length(q);
    float d=abs(strand-.5)*scale-.9;
    d=min(d,pleat(angle,p.y,radius,1.72,.05,1010.,30.));
    d=min(d,pleat(angle,p.y,radius,2.46,-.06,1060.,17.));
    // The cloth that turns under each step is in shade.
    d=min(d,max((.1406-u)*scale,(u-.1660)*scale)+(1.-v)*90.);
    d=min(d,max((.2266-u)*scale,(u-.2520)*scale)+(1.-v)*90.);
    d=min(d,max((.3516-u)*scale,(u-.3790)*scale)+(1.-v)*90.);
    vec2 r=vec2(atan(q.x,q.y)*radius,p.y);
    d=min(d,fold(r,vec2(66.,1096.),vec2(-96.,1022.),7.,0.));
    d=min(d,fold(r,vec2(70.,1080.),vec2(-60.,944.),9.,0.));
    return min(d,fold(r,vec2(96.,1086.),vec2(150.,960.),8.,0.));
}
// Panel of the train and the place across it. The right side mirrors the left one.
vec2 panelAt() {
    float sheet=floor(.5*strand+.001), u=strand-2.*sheet;
    return sheet>2.5 ? vec2(4.-sheet,1.-u) : vec2(sheet,u);
}
// A pleat of one panel, from a point near the waistband to its width at the hem.
float panelPleat(vec2 q, float scale, float from, float to, float top, float width) {
    float t=clamp((q.y-top)/(1.-top),0.,1.);
    return max(abs(q.x-mix(from,to,t))*scale-width*t,(top-q.y)*600.);
}
float panelFolds(vec3 p) {
    vec2 at=panelAt(), q=vec2(at.y,patternDown(PANELS));
    float across=max(length(vec2(dFdx(strand),dFdy(strand))),1e-7);
    float pixel=max(1e-3,.75*length(vec2(length(dFdx(p)),length(dFdy(p)))));
    float scale=pixel/across, d=1e3;
    if (at.x<.5) {
        d=panelPleat(q,scale,.74,.70,.16,13.);
        d=min(d,panelPleat(q,scale,.30,.24,.30,8.));
        // The sash gathers the cloth beside the opening.
        vec2 r=vec2(atan(p.x,p.z+8.)*length(vec2(p.x,p.z+8.)),p.y);
        d=min(d,fold(r,vec2(66.,1096.),vec2(-96.,1022.),7.,0.));
        d=min(d,fold(r,vec2(70.,1080.),vec2(-60.,944.),9.,0.));
        return min(d,fold(r,vec2(96.,1086.),vec2(150.,960.),8.,0.));
    }
    if (at.x<1.5) {
        // Both neighbours leave their shadow on the side panel.
        d=max((q.x-mix(.17,.24,q.y))*scale-13.*q.y,(q.y-.53-.62*q.x)*700.);
        d=min(d,(mix(.85,.86,q.y)-q.x)*scale-13.*q.y);
        return min(d,panelPleat(q,scale,.40,.36,.10,21.));
    }
    d=abs(q.x-.5)*scale-.9;
    float side=abs(q.x-.5);
    d=min(d,panelPleat(vec2(side,q.y),scale,.37,.39,.08,17.));
    return min(d,panelPleat(vec2(side,q.y),scale,.13,.15,.34,9.));
}
float hoodFolds(vec3 p) {
    // The sides are drawn from the side, the brow and the back from the front.
    vec2 q=vec2(p.z,p.y), f=vec2(abs(p.x),p.y);
    float seam_=abs(strand-.5)*560.-.9;
    // One broad plane behind the temple, between three folds, and the shadow of the fall.
    float d=facet(q,vec2(46.,1794.),vec2(-170.,1776.),vec2(-58.,1766.));
    d=min(d,facet(q,vec2(-2.,1748.),vec2(-56.,1768.),vec2(-124.,1650.)));
    d=min(d,facet(q,vec2(-54.,1770.),vec2(-170.,1778.),vec2(-124.,1648.)));
    d=min(d,facet(q,vec2(-84.,1604.),vec2(-180.,1616.),vec2(-150.,1500.)));
    d=min(d,facet(q,vec2(-84.,1604.),vec2(-150.,1500.),vec2(-34.,1530.)));
    if (p.z<-96.) {
        // At the back only the sides keep it. Two folds meet there over the nape.
        float side=dot(f-vec2(52.,1776.),normalize(vec2(-136.,-50.)));
        d=max(d,side);
        d=min(d,facet(f,vec2(58.,1748.),vec2(0.,1606.),vec2(0.,1656.)));
        d=min(d,facet(f,vec2(140.,1612.),vec2(0.,1570.),vec2(0.,1490.)));
        d=min(d,facet(f,vec2(140.,1612.),vec2(0.,1490.),vec2(140.,1490.)));
    }
    d=min(d,seam_);
    if (p.z>-6.) {
        d=min(d,facet(f,vec2(43.,1812.),vec2(82.,1776.),vec2(98.,1716.)));
        d=min(d,fold(f,vec2(0.,1866.),vec2(30.,1806.),7.,0.));
    }
    return d;
}
// Worn down, the cloth hangs from both shoulders to a point over the back.
float restedFolds(vec3 p) {
    vec2 q=vec2(abs(p.x),p.y);
    float v=patternDown(HOOD_DOWN), d=abs(strand-.5)*420.-.9;
    d=min(d,fold(q,vec2(122.,1504.),vec2(16.,1392.),9.,0.));
    d=min(d,fold(q,vec2(108.,1450.),vec2(8.,1340.),12.,1.));
    d=min(d,fold(q,vec2(96.,1512.),vec2(30.,1446.),6.,0.));
    d=min(d,fold(vec2(p.z,p.y),vec2(-20.,1552.),vec2(-104.,1510.),5.,0.));
    // The underside is in shade.
    return min(d,(.54+.05*cos(9.*strand)-v)*300.);
}
// The cape falls in broad pleats from the point of the hood and from both shoulders.
float capeFolds(vec3 p) {
    float u=abs(strand-.5)*2., v=patternDown(CAPE);
    float across=max(length(vec2(dFdx(strand),dFdy(strand))),1e-7);
    float pixel=max(1e-3,.75*length(vec2(length(dFdx(p)),length(dFdy(p)))));
    float scale=.5*pixel/across;
    vec2 q=vec2(u,v);
    float d=panelPleat(q,scale,.10,.20,.16,24.);
    d=min(d,panelPleat(q,scale,.42,.58,.10,30.));
    d=min(d,panelPleat(q,scale,.72,.86,.22,15.));
    d=min(d,panelPleat(q,scale,.30,.38,.46,9.));
    // The hood leaves its shadow on the cloth below.
    vec2 f=vec2(abs(p.x),p.y);
    return min(d,facet(f,vec2(0.,1290.),vec2(150.,1500.),vec2(0.,1500.)));
}
// The sash is wound three times, a little lower on one side.
float sashFolds(vec3 p) {
    float y=p.y+(p.z>0. ? .10 : -.10)*p.x, d=1e3;
    for (int k=0;k<3;++k) {
        float at=1172.-27.*float(k), wide=1.1+2.6*smoothstep(-150.,150.,p.x*(k==1 ? -1. : 1.));
        d=min(d,abs(y-at-.05*p.x*float(k-1))-wide);
    }
    return d;
}
float shoeFolds(vec3 p) {
    float x=abs(p.x)-120.;
    // The seam of the toe cap curves back towards the sole.
    float cap=stitch(vec2(p.z,p.y),vec2(112.-.010*x*x,92.),vec2(52.-.010*x*x,18.));
    float d=min(cap,max(abs(x)-.9,104.-p.z>0. ? 40.-p.z : p.z-104.));
    return min(d,fold(p.zy,vec2(-58.,86.),vec2(-30.,30.),4.,12.));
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
    else if (kind==TUNIC) d=abs(p.x)>156. ? sleeveFolds(p) : tunicFolds(p);
    else if (kind==LAYERS) d=layerFolds(p);
    else if (kind==PANELS) d=panelFolds(p);
    else if (kind==HOOD_DOWN) d=restedFolds(p);
    else if (kind==CAPE) d=capeFolds(p);
    else if (kind==HOOD) d=hoodFolds(p);
    else if (kind==SHOES) d=shoeFolds(p);
    else if (kind==SASH) d=sashFolds(p);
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
bool cutEdge(int kind) {
    return (((kind==SKIRT || kind==LAYERS) && strand<=1.) || kind==PANELS) && patternDown(kind)>.985;
}
vec2 braid(int kind) {
    vec3 p=body.xyz;
    float pixel=max(1e-3,.7*length(vec2(length(dFdx(p)),length(dFdy(p)))));
    if (kind==PANELS) {
        // The same seams as in engine/wardrobe/train.cpp.
        vec2 at=panelAt(), q=vec2(at.y,patternDown(kind));
        if (at.x<.5) {
            vec2 line=seam(q,vec2(.56,.05),vec2(.50,.48),pixel);
            line=max(line,seam(q,vec2(.50,.48),vec2(.44,.60),pixel));
            line=max(line,seam(q,vec2(.44,.60),vec2(.40,.92),pixel));
            line=max(line,seam(q,vec2(.50,.48),vec2(.60,.60),pixel));
            line=max(line,seam(q,vec2(.60,.60),vec2(.70,.74),pixel));
            return max(line,seam(q,vec2(.70,.74),vec2(.80,.90),pixel));
        }
        if (at.x<1.5) {
            vec2 line=seam(q,vec2(.52,.04),vec2(.50,.46),pixel);
            line=max(line,seam(q,vec2(.50,.46),vec2(.57,.58),pixel));
            return max(line,seam(q,vec2(.57,.58),vec2(.50,.94),pixel));
        }
        q.x=.5-abs(q.x-.5);
        vec2 line=seam(q,vec2(.28,.04),vec2(.22,.46),pixel);
        line=max(line,seam(q,vec2(.22,.46),vec2(.27,.57),pixel));
        return max(line,seam(q,vec2(.27,.57),vec2(.23,.92),pixel));
    }
    if (kind>=HOOD) return vec2(0.);
    if (kind==LAYERS) {
        // One seam and its branch on each panel, as in the drawing.
        vec2 q=vec2(min(strand,1.-strand),patternDown(kind));
        vec2 line=seam(q,vec2(.050,.12),vec2(.066,.52),pixel);
        line=max(line,seam(q,vec2(.066,.52),vec2(.062,.94),pixel));
        line=max(line,seam(q,vec2(.066,.52),vec2(.122,.90),pixel));
        line=max(line,seam(q,vec2(.292,.06),vec2(.300,.50),pixel));
        line=max(line,seam(q,vec2(.300,.50),vec2(.290,.94),pixel));
        line=max(line,seam(q,vec2(.436,.05),vec2(.410,.52),pixel));
        line=max(line,seam(q,vec2(.410,.52),vec2(.424,.62),pixel));
        return max(line,seam(q,vec2(.424,.62),vec2(.408,.94),pixel));
    }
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
