R"uniform(
else if(panel==32){
    // Cap sleeves, detached bracers and long gloves.
    bool bare=id==1||id==4||id==11||id==18||id==21||id==24;
    float cap=bare?-120.:(id==7||id==12||id==13||id==19||id==25?164.:87.);
    float glove=(shock||id==9||id==20||id==22||id==24||id==27)?227.:382.;
    if(id==23)glove=167.;
    clothColor=tone*(.96+.075*clamp(z/51.,-1.,1.)-.06*exp(-pow(abs(x-216.)/42.,2.)));
    fabricWeight=0.;
    if(x<cap){
        clothColor=dye*(.94+.105*cos(.074*(x+.34*y)));
        if(id==20||id==22)clothColor=pants*(.94+.21*cos(.155*y));
        if(id==0)clothColor=pants;
        if(id==23)clothColor=trim;
        if(x>cap-13.)clothColor=(id==15||id==25||id==8)?gold:trim;
        if((shock||id==9||id==27)&&abs(x-44.)+abs(z)<22.)clothColor=silver;
        fabricWeight=1.;
    }
    if(x>glove){
        clothColor=ink*1.6;
        if(x<430.)clothColor=(id==27||id==23?trim:dye)*(.89+.17*cos(y*.14));
        if(x<glove+12.)clothColor=(id==15||id==25)?gold:silver*.8;
        if(id==11||id==7)clothColor=vec3(.76,.83,.83);
        fabricWeight=1.;
    }
}else{
    skirt=skirt||id==6||id==7||id==8||id==12||id==13||id==15||id==17;
    bool tactical=shock||id==4||id==9||id==20||id==22||id==24||id==27;
    bool dress=id==6||id==7||id==12||id==13||id==15||id==19||id==25;
    vec3 lower=dress?dye:pants;
    if(id==1)lower=vec3(.217,.139,.106);
    if(id==6)lower=trim;
    if(id==19)lower=pants;
    if(id==24)lower=vec3(.26,.165,.285);
    if(id==20||id==22||id==27)lower=dye;
    if(id==21)lower=trim;
    if(id==14)lower=vec3(.49,.43,.285);
    vec3 edging=(id==14||id==15||id==17||id==25)?gold:silver;
    if(joint==0){
        float belt=y-18.-.12*w;
        if(id==15||id==25)belt=y-11.+.16*w;
        if(id==5||id==17||id==6)belt=y-9.-.23*w;
        clothColor=lower*(.93+.09*cos(.057*x+.018*y));
        if(belt>19.){
            clothColor=tone*(.97+.035*cos(.05*x));
            fabricWeight=0.;
        }else if(belt>-19.){
            clothColor=ink*(1.3+.29*cos(.16*x));
            if(abs(belt)>15.)clothColor=edging*.65;
            if(id==21)clothColor=lower*(1.22+.17*cos(.08*x));
            if(id==1)clothColor=abs(belt)>13.?silver*.72:ink;
            if(id==6||id==17)clothColor=vec3(.105,.156,.227);
            if(abs(w-78.)<10.)clothColor=lower*1.35;
            if(z>46. && w<26. && abs(belt)<15.)clothColor=edging*(.72+.2*cos(.18*x));
        }else{
            if(id==20||id==22)clothColor*=.87+.27*cos((y-.68*w)*.103);
            if(id==4)clothColor+=silver*.48*pow(abs(cos(atan(x,460.-y)*14.)),13.);
            if(z>20. && w<5. && y>-99.)clothColor*=.53;
        }
    }else{
        float hem=skirt?143.:(id==14||id==21||id==1?68.:86.);
        float boot=tactical?349.:(id==23||id==7?492.:746.);
        if(id==11)boot=686.;
        if(w<hem){
            clothColor=lower*(.97+.095*cos(z*.07+.015*w));
            if(skirt && (id==6||id==15||id==17||id==25))clothColor*=.88+.15*cos(.147*z);
            if(!skirt&&abs(z)<13.&&y>10.)clothColor=trim;
            if(id==15 && abs(z)<11. && y>14.)clothColor=trim;
            if(id==25 && abs(w-113.)<4.)clothColor=gold;
            if(id==7 && abs(z-67.)<23. && abs(w-64.)<4.)clothColor=trim;
            if(abs(w-hem+12.)<5.)clothColor=mix(lower,edging,.65);
            if(w>hem-6.)clothColor*=.56;
        }else if(w<boot){
            // Sheer stockings on formal suits, thigh bands on tactical sets.
            float tint=(id==5||id==8||id==12||id==18||id==19||id==25)?.72:1.;
            clothColor=tone*tint*(.953+.087*clamp(z/67.,-1.,1.)
                -.069*exp(-pow(abs(w-438.)/49.,2.)));
            fabricWeight=0.;
            if((tactical||id==14||id==8||id==18||id==15)&&abs(w-227.)<18.){
                clothColor=ink*1.6;
                if(abs(w-227.)>14.)clothColor=lower;
                if(y>32.&&abs(z)<26.)clothColor=edging*.73;
                fabricWeight=1.;
            }
        }else{
            clothColor=ink*(1.46+.32*cos(.085*y));
            if(tactical&&w<760.)clothColor=mix(ink,lower,.61)*(.95+.26*cos(.09*y)+.13*cos(.091*w));
            if(id==7||id==11||id==23)clothColor=vec3(.56,.62,.65)*(.97+.09*cos(.066*y));
            if(w<boot+20.)clothColor=edging*.76;
            if(tactical && abs(w-437.)<49. && z>3.)clothColor=dye*(1.22+.26*cos(.115*y));
            if(w>907.)clothColor*=.54;
        }
    }
}
if(panel>=32 && fabricWeight>0.){
    float along=panel==32?fract(w/224.):clamp(w/824.,0.,1.);
    vec2 uv=clamp(vec2(atan(y,max(abs(z),.01))*19.95+32.,along*96.),vec2(.5),vec2(63.5,95.5));
    vec3 folds=SAMPLE_TEX(uUniforms,(origin+vec2(128.,0.)+uv)/atlasSize).rgb*2.;
    if(panel==32)clothColor*=folds.r;
    else if(joint>=9)clothColor*=w>745.?folds.b:folds.g;
}
texVal0.a=1.;
)uniform"
