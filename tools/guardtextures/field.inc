vec3 securityTop(int id,double x,double y,double z,vec3 tone){
    const bool front=z>0;
    double w=abs(x);
    vec3 steel(.65,.67,.69),leather(.085,.068,.063);
    double folds=1+.07*sin(.08*x+.008*y)+.65*crease(w-86+.12*(y-175),8)
        +.7*crease(y-112-.28*w,12)*wash(w-84,45);
    if(id==18){
        // Ribbed petrol tank with a bound scoop neck.
        double neck=y-(front?314.:385.)-.014*x*x;
        double arm=w-114+.22*(y-344);
        // Match the stock NSA tunic under Duel lighting.
        vec3 c=vec3(.2137,.2772,.3046)*(folds+.056*cos(.45*x));
        if(neck>-10 || arm>-9)c*=.59;
        if(neck>0 || arm>0)c=tone;
        // Straps cross over the back and run to the underarm holster.
        double strap=front?w-97+.12*(y-315):w-.75*abs(y-288);
        if(y>126 && abs(strap)<15){
            c=leather*(1.2+.47*wash(strap-6,4));
            if(abs(strap)>10)c+=vec3(.11);
            if(front && abs(y-337)<12 && (abs(strap)>9 || abs(y-337)>7))c=steel*.72;
        }
        if(!front && w+abs(y-288)<35)c=leather*1.5;
        if(front){
            double u=x-91+.21*(y-214);
            double edge=max(abs(u)-40+.11*(222-y),abs(y-210)-68);
            if(abs(u+10)<24 && y>262 && y<308)c=vec3(.18,.19,.21)*(.85+.15*cos(.34*y));
            if(edge<0){
                c=leather*(1.88+.4*cos(.07*u)+crease(edge+9,4));
                if(edge>-6)c+=vec3(.16,.13,.10);
                if(abs(y-252)<11)c=leather;
                if(u*u+(y-252)*(y-252)<36)c=steel;
            }
        }
        if(y<97)c=leather*(1.1+.4*wash(y-91,4));
        return c;
    }
    // The same charcoal as the skirt and sleeves.
    vec3 grey=vec3(75.,73.,73.)/255., blouse(.09,.097,.148);
    if(!front)return grey*(folds+crease(y-339-.15*w,7)+.55*crease(x,5));
    double opening=w-42-.093*(y-100)-.0013*pow(max(0.,173-y),2.);
    double neck=y-304-.017*w*w;
    if(opening<0){
        if(neck>0)return tone;
        return blouse*(folds+.27*wash(neck+7,5)+.2*cos(x*.096));
    }
    double lapel=opening-25-.19*(y-315);
    vec3 c=grey*(folds+crease(opening-11,5));
    if(y>303+.34*w && lapel<0)c=grey*(1.17+crease(lapel+5,4));
    if(x>0 && abs(opening-13)<5 && mod(y-113,58.)<10 && y<346)c=steel*1.19;
    if(x<0 && abs(x+101)<22 && abs(y-277)<31){
        c=steel;
        if(abs(x+101)<16 && abs(y-281)<19)c=blouse;
    }
    return c;
}

// Full suit panels. Positive z is the front of the uniform.
vec3 fieldTop(int id,double x,double y,double z,vec3 tone){
    double w=abs(x);
    bool front=z>0;
    vec3 black(.053,.052,.078), steel(.47,.49,.55);
    if(id==4){
        // Fine spokes at the neck widen and dissolve down the ribs.
        double ray=atan2(x,494-y);
        double beam=pow(abs(cos(ray*14)),10.);
        double glow=wash(w,79)*wash(y-310,89);
        double fade=.12+.84*smoothstep(94,338,y);
        vec3 c=vec3(.034,.032,.046)+vec3(.31,.29,.31)*glow;
        c+=vec3(.80,.80,.83)*(beam*fade);
        return mix(c,black,smoothstep(402,412,y));
    }
    if(id==14){
        // Tuck the khaki field shirt into the belt on the hip panel.
        vec3 c(.60,.575,.466);
        double light=.98+.06*sin(x*.04)+crease(y-76-.07*w,6)
            +.48*crease(y-99-.29*w,10)*wash(w-85,41);
        if(!front)return c*(light+crease(y-342+.2*w,8));
        double opening=w-.44*(y-273);
        if(opening<0)return tone;
        double flap=max(opening-34,318-y+.35*w);
        if(flap<0)return c*(1.12+crease(flap+6,4));
        light+=crease(x-4,4)+crease(w-129,8);
        if(w<5 && mod(y-151,48.)<9)light*=.49;
        double pocket=max(abs(w-82)-34,abs(y-254)-36+.2*abs(w-82));
        light+=.45*crease(pocket,5)+.6*crease(y-269+.23*abs(w-82),4)*wash(w-82,34);
        if(abs(w-82)<29 && abs(y-309)<9)
            return x<0?black+steel*(.45*step(.2,cos(x*.64))):vec3(.82,.66,.32);
        return c*light;
    }
    if(id==9){
        vec3 c(.127,.128,.185);
        double light=1+crease(w-114-.08*(y-239),6)+.09*sin(.083*(x+.22*y));
        if(!front){
            double diamond=w/87+abs(y-264)/147;
            if(diamond<1.27)c=vec3(.27,.042,.068);
            if(diamond<1.)c=steel*1.36;
            if(diamond<.87)c=black;
            if(diamond<.68 && (x>5||y<258))c=steel*1.19;
            if(diamond<.4 && (x>15||y<243))c=black;
        }else{
            double opening=w-max(0.,.255*(y-155));
            if(opening<0){
                if(y>317+.017*x*x)return tone;
                return vec3(.53,.55,.59)*(.91+.055*cos(.35*x));
            }
            if(opening<6)return steel*(.68+.18*cos(.53*y));
            light+=crease(opening-11,4);
            if(x>0 && abs(x-83)<31 && y>157 && y<344){
                double v=mod(y-157,46);
                c=vec3(.29,.28,.36)*(.98+.22*cos(x*.21)+crease(v-32,6));
                if(v>36)c*=.46;
            }
            if(x<0 && abs(w-84)<36 && abs(y-298)<16)
                c=abs(y-298)<9?vec3(.20,.28,.34):steel;
        }
        return c*light;
    }
    if(id==24){
        vec3 plum(.47,.296,.49), graphite(.244,.216,.28);
        double edge=y-278+.09*w;
        double side=w-104-.18*(y-255);
        vec3 c=plum*(1.05+.21*cos(x*.064));
        if(side>0)c=vec3(.225,.104,.252);
        if(y>372+.24*w)c=vec3(.23,.076,.26)*(.92+.3*cos(.38*x));
        if(edge<0)c=mix(graphite,vec3(.163,.116,.19),smoothstep(68,118,w));
        return c*(1+crease(edge,7)+crease(side,6)+.15*cos(.122*y)*wash(y-207,76));
    }
    if(id==20){
        if(front && y>337+.015*w*w)return tone;
        // Four padded courses under a vertically fluted shoulder shell.
        double seam=y-292+.0011*x*x;
        double flute=x*(1-.00064*(y-292));
        double rib=mod(seam+54,54)-27;
        double pad=.66+.56*wash(rib,17)+.2*wash(rib-8,8)-.19*wash(abs(rib)-25,5);
        double cap=.91+.23*cos(flute*.178)+.12*wash(w-66,43);
        return vec3(.189,.35,.405)*(mix(pad,cap,smoothstep(-3,4,seam))
            +crease(seam,6)-.13*wash(seam,6));
    }
    // SWAT vest over the grey abdominal shell.
    double mid=y-207-.19*w;
    if(mid<0)return vec3(.35,.37,.39)*(1+.14*cos(x*.15)+crease(mid,7));
    vec3 c(.24,.25,.28);
    if(y>348+.26*w)c=vec3(.17,.32,.39);
    if(front && w<13)c=vec3(.12,.22,.27);
    if(front && abs(x+75)<39 && abs(y-312)<18)
        c=abs(x+75)+abs(y-312)*1.8<23?steel:black;
    return c*(1+.15*cos((y-.17*w)*.13)+crease(w-120,8)+crease(mid-8,6));
}

vec3 waist(int id,double x,double y,bool front){
    double w=abs(x);
    vec3 dark(.058,.058,.084),silver(.47,.48,.52);
    if(id==4){
        double ray=atan2(x,494-y);
        return dark+vec3(.47,.46,.48)*(pow(abs(cos(ray*14)),14.)*(.20+.65*wash(x,21))*wash(y+44,85));
    }
    vec3 c;
    if(id==0||id==1||id==2||id==10||id==27||id==15){
        bool flight=id==15, brown=id<2;
        c=brown?vec3(.284,.191,.134):flight?vec3(.125,.188,.322):
            id==10?vec3(.103,.104,.13):vec3(.103,.113,.183);
        double seam=y+133-.77*w;
        c*=1+crease(seam,9)+crease(y+25-.23*w,7)+.16*wash(w-76,19);
        if(id==0 && seam>0)c=vec3(.35,.19,.075)*(1+crease(seam,8)+.24*wash(w,44));
        if(id==27)c*=.76+.28*wash(w,67);
        double belt=y-37-.023*w;
        if(abs(belt)>25)return c;
        c=flight?vec3(.095,.116,.173):vec3(.104,.105,.135);
        c*=1+.14*cos(.19*w)+crease(abs(belt)-21,5);
        if(abs(w-74)<9)c*=1.8;
        if(front && w<(flight?21:36) && abs(belt)<20)
            c=(flight?vec3(.85,.62,.23):silver)*(.92+.21*cos(.32*x)+crease(w-30,4));
        if(!front && brown && w<86 && abs(mod(w,54.)-27)<19)c*=1.57;
        return c;
    }
    if(id==9)c=vec3(.11,.11,.156)*(1+crease(y+50-.22*w,6));
    if(id==14){
        if(y>63+.02*w)return fieldTop(id,x,y,front?90:-90,0)*1.12;
        // The hip panel receives more vertex light than the trouser legs.
        c=vec3(.428,.405,.332)*(1+crease(w-8,5)*wash(y,43)+crease(y+58-.59*w,6)*smoothstep(48,85,w));
    }
    if(id==24)c=vec3(.26,.21,.291)*(1+crease(y+44-.19*w,8));
    if(id==20||id==22){
        // G5's front and rear join in a broad gusset under the pelvis.
        double d=id==20?y+174-1.48*(hypot(w,10.)-16.):y+134-.87*w;
        vec3 plate=id==20?vec3(.165,.31,.385):vec3(.354,.363,.392);
        c=plate*(1+crease(d,9)+crease(d-53,11)+.19*cos(d*.102)+.13*wash(w,56));
        if(front)c*=1+crease(d-27,7)+.18*wash(w-54,11);
        c=mix(vec3(.29,.245,.20),c,smoothstep(-5,6,d));
        if(id==20){
            c*=1+.22*wash(d-14,6)-.52*wash(d-4,8);
            c*=.87+crease(y+63-.68*w,9)+.23*wash(w-29,14);
        }
    }
    double band=y-37-.02*w;
    if(abs(band)<26){
        c=id==14?vec3(.245,.161,.104):vec3(.115,.131,.176);
        c*=.94+.19*cos(w*.22)+crease(abs(band)-20,5);
        if(front && w<35 && abs(band)<20)
            c=silver*((id==9?1.22:.77)+.19*cos(.25*x)+crease(w-26,5));
    }
    return c;
}
