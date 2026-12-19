R"uniform(
else if(panel==32){
    bool rightArm=mod(float(materialId),2.)>.5;
    bool longSleeve=id==2||id==6||id==12||id==19||id==23||(id==27&&rightArm);
    float cap=longSleeve?432.:(id==5?213.:id==7||id==8||id==9||id==14?102.:-100.);
    float glove=id==24||id==17?186.:id==0||id==4||id==20?252.:
        id==10||id==25||id==27?328.:id==7||id==11||id==18||id==21||id==22?379.:620.;
    clothColor=tone*(.96+.075*clamp(z/51.,-1.,1.)-.06*exp(-pow(abs(x-216.)/42.,2.)));
    fabricWeight=0.;
    if(x<cap){
        clothColor=dye*(.96+.105*cos(.074*(x+.34*y)));
        if(id==6&&x<66.){clothColor=tone;fabricWeight=0.;}
        else fabricWeight=1.;
        if(id==2&&abs(z)<7.)clothColor=vec3(.22,.46,.91);
        if(id==23||id==27)clothColor=trim*(1.+.15*cos(.13*x));
        if(x>cap-18.)clothColor=id==8?gold:id==7?trim:dye*1.22;
        if(id==23&&(x<84.||x>367.))clothColor=vec3(.9,.93,.98);
    }
    if(x>glove){
        clothColor=ink*1.6;
        if(id==17||id==25)clothColor=vec3(.1,.16,.29);
        if(id==0||id==24)clothColor=dye*.74;
        if(id==7)clothColor=vec3(.34,.53,.77);
        if(id==11||id==21)clothColor=vec3(.82,.85,.85);
        if(id==10||id==27)clothColor=silver*(.91+.22*cos(.13*x));
        if(x<glove+10.)clothColor=id==25||id==0?gold:silver*.8;
        fabricWeight=1.;
    }
}else{
    bool side=mod(float(materialId),2.)>.5;
    skirt=id==0||id==5||id==6||id==7||id==10||id==12||id==17||id==19||id==23||id==25;
    bool suit=id==4||id==20||id==27;
    bool trousers=id==2||id==13||id==15||id==21||id==22||id==24;
    bool midriff=id==5||id==14||id==15||id==18||id==21||id==22;
    vec3 lower=dye;
    if(id==5||id==6||id==21)lower=trim;
    if(id==9||id==14||id==22)lower=pants;
    if(id==10)lower=vec3(.28,.31,.17);
    if(id==18)lower=ink*1.6;
    if(id==24)lower=vec3(.35,.16,.34);
    if(id==4)lower=ink;
    if(joint==0){
        float belt=y-(midriff?16.:58.)-.11*w;
        clothColor=lower*(.96+.088*cos(.057*x+.018*y));
        if(id==4&&cos(12.*atan(y-201.,x+123.))>0.)clothColor=vec3(.84);
        if(suit&&y<(z>0.?.83*w-143.:.52*w-157.)){
            clothColor=tone;
            fabricWeight=0.;
        }
        if(id==20&&w>81.&&y> -55.){clothColor=silver;fabricWeight=1.;}
        if(id==7&&w>85.)clothColor=dye*1.14;
        if(id==0&&z>0.&&abs(x-.39*(y-215.))<5.)clothColor=gold;
        if(midriff&&belt>18.){
            clothColor=tone;fabricWeight=0.;
        }else if(abs(belt)<18.&&(midriff||id==0||id==8||id==9||id==10||id==13||id==19||id==23)){
            clothColor=ink*(1.3+.29*cos(.16*x));
            if(abs(belt)>15.)clothColor=silver*.6;
            if(abs(w-78.)<10.)clothColor=lower*1.35;
            if(z>46.&&w<26.&&abs(belt)<15.)clothColor=id==0||id==8||id==13?gold:silver;
        }
        if(id==15){
            float knot=length(vec2(x,y-32.));
            clothColor=dye*(.86+.14*cos(.11*y+.04*w));fabricWeight=1.;
            if(z>0.&&(knot<38.||abs(w+.45*y-18.)<24.))clothColor=dye*(1.57+.34*cos(.17*x+.08*y));
        }
        if(id==21&&abs(x-43.-.135*(y-76.))<17.&&y>0.){clothColor=trim;fabricWeight=1.;}
        if(id==6||id==23)clothColor*=.94+.16*cos(.134*x);
    }else{
        float hem=id==7||id==19?207.:id==5||id==23||id==0?177.:
            id==25?(side?119.:167.):skirt?143.:suit?0.:id==14?98.:id==8?122.:74.;
        float boot=id==4||id==20||id==27?271.:id==10?282.:id==0||id==6||id==9?480.:
            id==23?502.:id==11||id==14||id==1?682.:id==24?385.:id==2||id==15||id==21||id==22?660.:765.;
        if(w<hem||(trousers&&w<boot)){
            clothColor=lower*(.97+.095*cos(z*.07+.015*w));
            if(id==6||id==10||id==23)clothColor*=.91+.2*cos(.147*z);
            if(id==10&&y< -12.)clothColor=ink;
            if(id==2&&abs(z-26.)<6.&&y>0.)clothColor=vec3(.22,.46,.91);
            if(id==15&&abs(z)<21.&&y>0.)clothColor=trim*1.45;
            if(id==15&&z>25.&&abs(y-19.)<18.&&w<153.)clothColor=w>134.?trim:dye*(1.49+.24*cos(y*.17));
            if(id==7&&y>0.&&abs(z-40.)<4.)clothColor=trim;
            if(id==10&&abs(z-36.)<5.)clothColor=lower*.53;
            if(id==13&&abs(y)<4.)clothColor*=.77;
            if((id==21||id==22)&&abs(z)<41.&&y>0.&&abs(w-177.)<78.)
                clothColor=abs(w-142.)<7.?ink:lower*1.27;
            if(id==22&&abs(w-439.)<61.&&z>9.)clothColor=silver*(.84+.21*cos(.09*y));
            if(!trousers&&abs(w-hem+11.)<5.)clothColor=id==25?gold:id==7?trim:lower*.66;
            if((id==17||id==19)&&side&&z>20.&&abs(y-29.)<.19*(w-68.)){
                clothColor=tone*(id==19?.82:1.);fabricWeight=0.;
            }
        }else if(w<boot){
            float tint=id==5||id==8||id==18?.64:id==19?.82:1.;
            clothColor=tone*tint*(.953+.087*clamp(z/67.,-1.,1.)-.069*exp(-pow(abs(w-438.)/49.,2.)));
            fabricWeight=0.;
            if((id==8||id==18)&&abs(w-219.)<22.){clothColor=ink*1.42;fabricWeight=1.;}
            if((id==0||id==9)&&side&&(abs(w-238.)<16.||(y>11.&&abs(z)<34.&&abs(w-246.)<62.))){
                clothColor=abs(w-234.)<5.?silver*.61:ink*1.65;fabricWeight=1.;
            }
        }else{
            clothColor=ink*(1.5+.32*cos(.085*y));
            if(id==0||id==1||id==6||id==13||id==20)clothColor=vec3(.24,.15,.105)*(.98+.18*cos(.11*y));
            if(id==10&&w<691.)clothColor=lower*(.82+.09*cos(.33*y));
            if(id==20&&mod(w,86.)<23.)clothColor=silver*.63;
            if(id==24)clothColor=lower*.72;
            if(id==27)clothColor=silver*(.95+.21*cos(.09*y)+.14*cos(.076*w));
            if(id==7||id==11||id==21||id==23)clothColor=vec3(.78,.82,.85)*(.97+.09*cos(.066*y));
            if(id==23&&w<573.)clothColor=vec3(.91+.08*cos(.29*y+.16*w));
            if(id==0&&z>22.&&abs(y)<20.&&mod(w+.62*abs(y),29.)<6.)clothColor=gold;
            if(w<boot+12.)clothColor*=.65;
            if(w>907.)clothColor*=.54;
        }
    }
}
if(panel>=32 && fabricWeight>0.){
    float along=panel==32?fract(w/224.):clamp(w/824.,0.,1.);
    vec2 uv=clamp(vec2(atan(y,max(abs(z),.01))*19.95+32.,along*96.),vec2(.5),vec2(63.5,95.5));
    vec3 folds=SAMPLE_UNIFORMS((origin+vec2(128.,0.)+uv)/atlasSize).rgb*2.;
    if(panel==32)clothColor*=folds.r;
    else if(joint>=9)clothColor*=w>745.?folds.b:folds.g;
}
texVal0.a=1.;
)uniform"
