// Perfect Rogue: the guard uniforms' fabric shading (SHADER_OPT_FIT_CLOTH) and the Psychosis
// knife's yellow blade (SHADER_OPT_YELLOW_BLADE), GLSL shared by the OpenGL renderer
// (gfx_opengl.cpp) and the Vulkan renderer (gfx_vulkan.cpp), so the two draw them the same.
// What each renderer provides: vCloth (vec3) and vFabric (vec2) from aCloth (gfx_pc.cpp), texVal0
// (the combiner's first texture), SAMPLE_UNIFORMS(uv): the uniforms' atlas (768 x 864), and texel
// after the combiner (for the last two blocks).
#ifndef GFX_CLOTH_GLSL_H
#define GFX_CLOTH_GLSL_H

// the vertex shader's part: aCloth's packed material and tone
#define GFX_CLOTH_GLSL_VS "vCloth = aCloth.xyz; vFabric = vec2(floor(aCloth.w/32768.0),mod(aCloth.w,32768.0));"

// the fragment shader: after texVal0, before the combiner
static const char *const GFX_CLOTH_GLSL_1 = R"uniform(
// Decode the material separately from the RGB555 tone so a joint
// never displaces the low colour bits on the arms, hands or legs.
int materialId=int(floor(vFabric.x+.5));
int id=materialId/16;
int joint=materialId-16*id;
int panel=joint==1?0:(joint>=3 && joint<=8)?32:64;
// Use the interpolated distance along the limb, independent of which
// corner happened to lead the triangle in the original display list.
if(panel==32) joint=vCloth.x<216.?3:vCloth.x<440.?5:7;
if(joint>=9) joint=vCloth.x<((id==12||id==13)?460.:440.)?9:vCloth.x<816.?11:13;
float rgb555=floor(vFabric.y+.5);
float skinCode=float(joint);
vec3 tone=floor(mod(rgb555/vec3(1024.,32.,1.),32.))/31.;
// Primary fabric and trim in fitBodies order. Slots 3, 16 and 26 are retired.
vec3 dye=vec3(.2), trim=vec3(.4), pants=vec3(.15);
if(id==0){dye=vec3(85.,52.,33.)/255.; trim=vec3(212.,217.,217.)/255.; pants=vec3(72.,51.,41.)/255.;}
if(id==1){dye=vec3(73.,51.,43.)/255.; trim=vec3(163.,173.,173.)/255.; pants=vec3(72.,50.,42.)/255.;}
if(id==2){dye=vec3(33.,57.,99.)/255.; trim=vec3(128.,145.,169.)/255.; pants=vec3(34.,34.,51.)/255.;}

if(id==4){dye=vec3(25.,25.,29.)/255.; trim=vec3(183.,180.,177.)/255.; pants=vec3(41.,37.,52.)/255.;}
if(id==5){dye=vec3(196.,203.,202.)/255.; trim=vec3(37.,64.,103.)/255.; pants=vec3(56.,49.,60.)/255.;}
if(id==6){dye=vec3(57.,104.,109.)/255.; trim=vec3(87.,66.,55.)/255.; pants=vec3(56.,49.,60.)/255.;}
if(id==7){dye=vec3(210.,207.,198.)/255.; trim=vec3(35.,40.,82.)/255.; pants=vec3(52.,54.,50.)/255.;}
if(id==8){dye=vec3(51.,54.,71.)/255.; trim=vec3(193.,196.,202.)/255.; pants=vec3(34.,34.,42.)/255.;}
if(id==9){dye=vec3(36.,35.,50.)/255.; trim=vec3(152.,170.,185.)/255.; pants=vec3(43.,39.,55.)/255.;}
if(id==10){dye=vec3(21.,81.,37.)/255.; trim=vec3(113.,117.,119.)/255.; pants=vec3(35.,36.,41.)/255.;}
if(id==11){dye=vec3(57.,99.,95.)/255.; trim=vec3(171.,196.,188.)/255.; pants=vec3(119.,148.,146.)/255.;}
if(id==12){dye=vec3(86.,63.,48.)/255.; trim=vec3(36.,37.,44.)/255.; pants=vec3(48.,45.,60.)/255.;}
if(id==13){dye=vec3(130.,102.,73.)/255.; trim=vec3(53.,66.,80.)/255.; pants=vec3(71.,57.,54.)/255.;}
if(id==14){dye=vec3(178.,164.,123.)/255.; trim=vec3(100.,97.,90.)/255.; pants=vec3(113.,100.,72.)/255.;}
if(id==15){dye=vec3(36.,55.,98.)/255.; trim=vec3(129.,24.,34.)/255.; pants=vec3(32.,48.,82.)/255.;}

if(id==17){dye=vec3(136.,159.,176.)/255.; trim=vec3(33.,37.,58.)/255.; pants=vec3(51.,53.,65.)/255.;}
if(id==18){dye=vec3(35.,52.,56.)/255.; trim=vec3(145.,157.,146.)/255.; pants=vec3(34.,43.,43.)/255.;}
if(id==19){dye=vec3(75.,73.,73.)/255.; trim=vec3(25.,24.,32.)/255.; pants=dye;}
if(id==20){dye=vec3(48.,84.,97.)/255.; trim=vec3(73.,62.,48.)/255.; pants=vec3(80.,67.,53.)/255.;}
if(id==21){dye=vec3(223.,223.,204.)/255.; trim=vec3(182.,34.,29.)/255.; pants=vec3(170.,41.,31.)/255.;}
if(id==22){dye=vec3(70.,71.,71.)/255.; trim=vec3(49.,85.,97.)/255.; pants=vec3(80.,69.,57.)/255.;}
if(id==23){dye=vec3(111.,136.,153.)/255.; trim=vec3(192.,211.,222.)/255.; pants=vec3(150.,170.,182.)/255.;}
if(id==24){dye=vec3(110.,71.,112.)/255.; trim=vec3(56.,30.,57.)/255.; pants=vec3(76.,54.,78.)/255.;}
if(id==25){dye=vec3(32.,56.,89.)/255.; trim=vec3(179.,149.,75.)/255.; pants=vec3(48.,51.,53.)/255.;}

if(id==27){dye=vec3(43.,59.,90.)/255.; trim=vec3(161.,181.,193.)/255.; pants=vec3(56.,66.,80.)/255.;}
bool coat=id==12||id==13;
bool securitySkirt=id==18||id==19;
bool skirt=id==5||id==25||securitySkirt;
float skirtHem=securitySkirt?192.:279.;
const float trooperHem=315.;
bool shock=id==2||id==10;
float x=vCloth.x,y=vCloth.y,z=vCloth.z,w=abs(x);
vec3 ink=vec3(.065,.067,.09), silver=vec3(.66,.69,.72), gold=vec3(.75,.58,.23);
vec3 clothColor=dye;
float fabricWeight=1.;
// Bind-space projection stays fixed while the skeleton moves. Clamp to the
// outer texel centres so linear filtering cannot sample the next outfit.
vec2 atlasSize=vec2(768.,864.);
vec2 origin=vec2(mod(float(id),4.)*192.,floor(float(id)/4.)*96.);
if(panel<32){
    // Unroll the flanks while leaving central closures and necklines fixed.
    // The wrap increases texel density on surfaces facing sideways.
    float flank=smoothstep(65.,128.,w)*(1.-smoothstep(0.,93.,abs(z)));
    float across=x+sign(x)*flank*min(36.,max(0.,188.-w));
    vec2 uv=clamp(vec2(across+192.,512.-y)/6.,vec2(.5),vec2(63.5,95.5));
    vec4 backArt=SAMPLE_UNIFORMS((origin+uv+vec2(64.,0.))/atlasSize);
    vec4 frontArt=SAMPLE_UNIFORMS((origin+uv)/atlasSize);
    vec4 art=mix(backArt,frontArt,smoothstep(-32.,32.,z));
    // RGB holds the fabric contribution, inverse alpha the exposed skin weight.
    float exposed=(1.-art.a)*1.6;
    fabricWeight=clamp(1.-exposed,0.,1.);
    clothColor=art.rgb+tone*exposed;
}
)uniform";

// (the female guards' alternate wardrobe: Mod.Use alternate female guards)
static const char *const GFX_CLOTH_GLSL_2_ALT =
#include "alternate_guard.inc"
;

static const char *const GFX_CLOTH_GLSL_2 = R"uniform(
else if(panel<64){
    float sleeveDist=max(x,0.);
    float cuff=joint==7?sleeveDist-440.:joint==5?sleeveDist-216.:sleeveDist;
    if(id==0) clothColor=pants;
    if(id==20||id==22){
        clothColor=pants*(.95+.13*cos(.17*y+.015*x));
        if(x>204. && x<261.)clothColor=vec3(.48,.47,.445)*(.92+.13*cos(x*.18));
        if(x>265.)clothColor*=vec3(.86,.98,.65);
    }
    if(id==27){
        clothColor=skinCode<5.?vec3(.19,.21,.25):vec3(.53,.57,.64);
        if(skinCode<5. && cuff<94.) clothColor=trim;
        if(skinCode<5. && cuff<45.) clothColor=dye;
        if(skinCode>=5.) clothColor*=.85+.17*cos(.12*y);
    }
    if(id==22 && skinCode<5. && cuff<141.) clothColor=dye*(1.14+.24*cos(.12*cuff));
    if(id==22 && ((skinCode<5.&&cuff>176.)||(skinCode>=5.&&cuff<60.))) clothColor=vec3(.41,.41,.42);
    if(id==14) clothColor=vec3(.647,.62,.505)*(cuff>84.?.78:1.06);
    if(id==4) clothColor=vec3(.056,.053,.079)+vec3(.026,.026,.052)*exp(-pow(abs(y)/21.,2.));
    if(id==9){
        clothColor=vec3(.135,.135,.195)*(1.+.19*cos(.158*(cuff+.33*y)));
        if(joint<5 && cuff<101.){
            clothColor=vec3(.105,.18,.31);
            if(abs(z)+.72*abs(cuff-53.)<24.)clothColor=ink;
            if(abs(z)+.72*abs(cuff-53.)<14.)clothColor=silver;
        }
    }
    if(id==24){
        clothColor=joint<5 && cuff<138.?vec3(.26,.112,.278):vec3(.336,.30,.37);
        if((joint<5 && cuff>174.)||(joint>=5 && cuff<30.))clothColor=trim;
    }
    if(id==21) clothColor=tone;
    if(shock && x<121.){
        float band=x-.37*abs(z);
        clothColor=vec3(.19,.20,.23)*(1.08+.24*cos(.047*y));
        if(abs(band-78.)<9. || abs(band-55.)<5.)clothColor=trim*1.22;
    }
    if(id==9 || id==24) clothColor*=.83+.16*cos(.103*cuff);
    if(id==23 && sleeveDist<83.) clothColor=trim;
    if((id==25||id==15) && skinCode>=5. && cuff>152. && cuff<220. && mod(cuff,20.)<8.) clothColor=gold;
    if(id==4 && skinCode<5. && abs(cuff-97.)<14.) clothColor=silver*.64;
    if(id==8 && skinCode<5. && abs(cuff-118.)<25.) clothColor=gold;
    clothColor*=.92+.08*cos(.052*cuff);
    if(skinCode>=7.) clothColor=ink*1.48;
    if(id==18 || id==21 || (id==14 && sleeveDist>=96.)){
        fabricWeight=0.;
        float elbow=(sleeveDist-217.)/38.;
        float wrist=(sleeveDist-432.)/24.;
        float contour=clamp(z/55.,-1.,1.);
        clothColor=tone*(.94+.075*contour-.065*exp(-elbow*elbow)-.045*exp(-wrist*wrist));
    }
}else{
    clothColor=pants*(.98+.04*cos(.047*x));
    if(id==15 && skinCode>=9. && y>9. && abs(z)<23. && w<800.) clothColor=trim*1.27;
    if(id==27){
        clothColor=mix(dye,ink,.26);
        if(skinCode>8.){
            clothColor=vec3(.32,.34,.38)*(.93+.11*cos(.05*y));
            if(w<159.-.93*y) clothColor=dye*.88;
            if(w>146. && w<392. && z>4.) clothColor=trim*(.82+.14*cos(.05*y));
            if(abs(w-431.)<58. && z>5.) clothColor=ink*1.49;
            if(abs(w-505.+.43*abs(y))<12. && z>0.) clothColor=silver*.75;
            if(w>735.) clothColor=ink*1.4;
        }
    }
    if(id==22){
        if(skinCode==0.) clothColor=dye*(.94+.18*cos(.16*x));
        if(skinCode>8.){
            clothColor=pants*(.94+.06*cos(.21*y)+.06*cos(.057*w));
            float knee=abs(w-424.-.25*abs(y));
            if(knee<51.) clothColor=z>0.?dye*(1.43+.29*cos(.10*w)):ink*1.8;
            if(w>730.) clothColor=ink*1.48;
        }
    }
    if(joint>=9 && (shock || id==9 || id==24)){
        float line=abs(y-15.);
        if(line<4.)clothColor*=1.6;
        if(shock){
            float guard=id==10?263.:432.;
            float d=max(abs(w-guard)-57.,abs(z)-58.);
            vec3 shell=id==10?vec3(.39,.39,.42):vec3(.16,.17,.29);
            shell*=.91+.16*cos(.16*z)+.17*cos(.12*y);
            if(abs(w-guard)<44. && abs(z)<38. && y>0.)shell*=.69;
            if(id==10 && y>0. && abs(w-guard+11.)<6.)shell*=1.6;
            float face=id==10?y:z;
            clothColor=mix(clothColor,shell,(1.-smoothstep(-5.,3.,d))*smoothstep(-21.,25.,face));
            if(w>568.)clothColor=ink*(1.25+.25*cos(.155*w)+.34*cos(.15*y));
        }
    }
    if((id==0||id==1)&&joint>=9){
        float edge=abs(w-434.-.36*abs(y))-57.;
        clothColor=mix(vec3(.45,.251,.105)*(.99+.18*cos(y*.05)),clothColor,smoothstep(-5.,5.,edge));
        if(w>550.)clothColor*=.87+.17*cos(w*.071+.025*y);
    }
    if(skinCode>12. && id!=22 && id!=27) clothColor=id==11?vec3(.53,.59,.61):ink*1.3;
    if(skinCode==0.) {
        clothColor=(coat||id==7||id==25)?dye:pants;
        clothColor*=.96+.06*cos(.054*x);
    }
}
if(panel==64){
    if(id==7){
        // The AF1 skirt forms the lower panels of the shorter lab coat.
        clothColor=dye*(.94+.06*cos(.043*z));
        if(skinCode>8. && w>280.){
            float knee=(w-448.)/51.;
            clothColor=w>806.?ink:tone*(.97+.095*clamp(z/59.,-1.,1.)-.07*exp(-knee*knee));
        }else if(skinCode>8. && w>254.) clothColor*=.87;
    }
    if(coat && skinCode<=12.){
        clothColor=dye*(.94+.085*cos(.046*z));
        if(w>629.) clothColor=pants;
        if(w>594. && w<=629.) clothColor*=.86;
        if(skinCode>8. && z>55.) clothColor*=.96+.04*cos(.084*y);
    }
    if(skirt && skinCode<=12.){
        clothColor=(id==25?dye:pants)*(.91+.08*cos(.045*z));
    }
    if(skirt && skinCode>8. && w>skirtHem){
        if(w>804.) clothColor=ink;
        else if(id==18) clothColor=tone*(.67+.045*clamp(z/65.,-1.,1.));
        else clothColor=(id==25||id==19)?ink*1.32:mix(ink,tone,.46);
    }
    if(id==14 && skinCode>=9.){
        clothColor=vec3(.47,.445,.365);
        if(w>trooperHem-14.)clothColor*=.78;
        if(w>trooperHem)clothColor=tone*(.96+.06*clamp(z/60.,-1.,1.));
        if(w>755.)clothColor=ink*1.56;
    }
    if(joint>=9 && (id==4||id==9)){
        clothColor=(id==4?vec3(.066,.064,.088):vec3(.092,.096,.147))*(.9+.58*exp(-pow(abs(y-9.)/22.,2.)));
        if(id==4 && w>513.)clothColor=vec3(.078,.069,.16)*(.85+.27*cos(w*.153));
        if(id==9 && abs(y-21.)<4. && w<740.)clothColor=silver*.52;
        if(w>764.)clothColor=id==4?vec3(.063,.067,.15):ink;
    }
    if(id==24 && joint>=9){
        clothColor=vec3(.258,.22,.287);
        if(w<192.-.27*y)clothColor=vec3(.345,.215,.37);
        if(abs(w-433.)<62.)clothColor=vec3(.233,.086,.257)*(.91+.19*cos(y*.22));
        if(w>735.)clothColor=ink;
    }
    if(id==21 && skinCode>=9.) clothColor=w>748.?ink*1.5:pants*(.98+.04*cos(.043*z));
}
// Map leather across the instep and down to the sole instead of
// clamping the toe to the outermost column of the trouser texture.
if(panel==64 && joint>=13 && id!=11){
    float foot=x-824.;
    float toe=smoothstep(43.,148.,z);
    float rim=smoothstep(79.,92.,foot);
    vec3 boot=mix(ink,vec3(.21,.214,.238),.29+.32*toe);
    boot*=.87+.26*cos(y*.056)+.13*cos(.097*z);
    boot+=vec3(.095)*exp(-pow(abs((foot-72.+.15*z)/6.),2.));
    boot=mix(boot,vec3(.075,.074,.092)*(.94+.28*cos(.31*z)),rim);
    if(id==23){
        vec3 snow=vec3(.395,.45,.48)*(.91+.12*cos(.054*y)+.14*toe);
        snow+=vec3(.24)*exp(-pow(abs((foot-72.+.15*z)/6.),2.));
        boot=mix(snow,boot*2.2,rim);
    }
    if(id==27 && foot>64. && foot<85.)boot=vec3(.34,.30,.23);
    if(id==4||id==24)boot=mix(boot,dye,.24);
    clothColor=boot;
}
// Use the third panel for fabric relief on sleeves, legs and coat hems.
bool sleeve=panel==32 && joint<7 && id!=18 && id!=21 && (id!=14 || w<96.);
bool leg=panel==64 && joint>=9 && joint<=12 && w<735.
    && !(skirt && w>skirtHem) && !(id==7 && w>280.) && !(id==14 && w>trooperHem);
bool leather=(panel==32 && joint>=7 && id!=18 && id!=21 && id!=14) || (panel==64 && joint>12);
if(sleeve || leg || leather){
    // Fold a cylindrical unwrap at the inner and outer seams. Both
    // halves meet the same edge texel, without a discontinuity at atan.
    float lateral=id==12 && leg ? abs(y)-81. : y;
    float across=atan(lateral,max(abs(z),.01))*19.95+32.;
    float along=leg?max(x,0.)/800.:leather?(joint>=13?x-816.:x-440.)/155.:
        (x<216.?max(x,0.)/216.:(440.-x)/224.);
    vec2 uv=vec2(across,along*96.);
    uv=clamp(uv,vec2(.5),vec2(63.5,95.5));
    vec3 relief=SAMPLE_UNIFORMS((origin+vec2(128.,0.)+uv)/atlasSize).rgb*2.;
    if(id==14 && leg)relief.g=mix(1.,relief.g,.55*smoothstep(0.,155.,w));
    clothColor*=leg?relief.g:leather?relief.b:relief.r;
}
// The hip joint and the torso-to-hip triangles share a bind-space origin.
int tile=id==4?0:id==9?1:id==14?2:id==20?3:id==22?4:id==24?5:
         id==0?6:id==1?7:id==2?8:id==10?9:id==27?10:id==15?11:-1;
if(joint==0 && tile>=0){
    vec2 p=vec2(mod(float(tile),6.)*128.,tile<6?672.:768.)+
        clamp(vec2((x+192.)/6.,(144.-y)/4.),vec2(.5),vec2(63.5,95.5));
    clothColor=mix(SAMPLE_UNIFORMS((p+vec2(64.,0.))/atlasSize).rgb,
                   SAMPLE_UNIFORMS(p/atlasSize).rgb,smoothstep(-28.,28.,z));
}
// Pressed front overlap and the two softer folds on the trench skirt.
if(id==12 && (joint==0 || (joint>=9 && w<629.))){
    float center=joint==0?x-5.:y;
    float seam=center-4.;
    float depth=smoothstep(38.,87.,z);
    float fold=.29*exp(-pow(abs(seam+12.)/10.,2.))
        -.64*exp(-pow(abs(seam)/7.,2.))
        -.21*exp(-pow(abs(abs(center)-75.)/17.,2.));
    clothColor*=1.+depth*fold;
}
// Extend the open plackets over the waistband on the hip and transition faces.
if(id==19 && joint==0){
    float opening=w-47.+.28*(y-72.);
    float edge=y+8.-.09*w;
    float placket=mix(100.,opening,smoothstep(0.,48.,z));
    float cover=smoothstep(-4.,3.,min(edge,placket));
    vec3 skirtBase=pants*(.94+.06*cos(.054*x));
    if(y>48. && z>30.) skirtBase=trim;
    skirtBase*=1.-.38*exp(-pow(abs(edge+4.)/7.,2.))*smoothstep(-7.,1.,placket);
    vec3 jacket=dye*(1.+.07*sin(.08*x+.008*y)+.17*exp(-pow(abs(edge-6.)/4.,2.)));
    clothColor=mix(skirtBase,jacket,cover);
}
// Lift the uniform's diffuse midtones before the normal stage lighting
// and fog. Leave bare legs, hosiery, and the skin tint untouched.
if(joint>=9 && ((skirt && w>skirtHem && w<=804.) ||
    (id==7 && w>280. && w<=806.) || (id==14 && w>trooperHem && w<=755.))) fabricWeight=0.;
)uniform";

static const char *const GFX_CLOTH_GLSL_3 = R"uniform(
float lift=.21;
// Keep the darker workwear and tactical fabrics close to their original
// midtones while retaining the detail recovered from vertex shading.
if(id==0 || id==10) lift=joint>=9 && joint<=12?-.28:-.20;
if(id==1) lift=-.28;
if(id==2 || id==6 || id==15) lift=-.20;
if(id==20) lift=.06;
if(id==8) lift=panel==0?.68:panel==32?.33:.04;
if(id==19) lift=.58;
if(id==24) lift=-.10;
if(id==25) lift=.57;
if(id==12 || id==13) lift=panel==0?.22:.04;
if(id==14 && panel==0) lift=.36;
if(id==18) lift=0.;
if(id==27) lift=panel==0?.50:joint>=9?.12:.39;
if(id==9 || id==4 || id==21) lift=.32;
float peak=max(clothColor.r,max(clothColor.g,clothColor.b));
clothColor*=1.+lift*fabricWeight*(1.-smoothstep(.57,1.,peak));
texVal0.rgb=clamp(clothColor,0.,1.);
if(coat||skirt||id==7) texVal0.a=1.;

)uniform";

// after the combiner: the AF1 uniform's baked coloured markings off the white lab-coat fabric
#define GFX_CLOTH_GLSL_AF1 "if(id==7 && clothColor.r>.52 && abs(clothColor.r-clothColor.b)<.11) texel.rgb=vec3(dot(texel.rgb,vec3(.299,.587,.114)))*vec3(1.02,1.01,.96);"

// after the combiner, before fog and vision effects: the steel recoloured
#define GFX_YELLOW_BLADE_GLSL \
    "    float steel = dot(texel.rgb, vec3(0.299, 0.587, 0.114));\n" \
    "    texel.rgb = vec3(1.0, 0.87, 0.025) * min(1.0, 0.62 + 1.15 * steel) + vec3(0.0, 0.06, 0.52) * smoothstep(0.35, 1.0, steel);"

#endif
