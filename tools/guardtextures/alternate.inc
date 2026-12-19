// Alternate fitted tops. Paint with black and white skin to derive a
// continuous skin weight, including the antialiased neckline and ties.
vec3 alternateTop(int id,vec3 p,vec3 tone){
    if(id==3||id==16||id==26)return vec3(0);
    const double x=p.x,y=p.y,w=abs(x);
    const bool front=p.z>0;
    const vec3 steel(.64,.70,.75),gold(.89,.66,.24),ink(.069,.064,.09);
    double skin=.98+.035*cos(.045*x);
    if(front){
        skin-=.26*wash(x,7)*wash(y-291,42);
        skin-=.40*wash(x,7)*wash(y-116,8);
        skin+=.09*wash(x,9)*wash(y-107,5);
    }else skin-=.08*wash(x,9)*wash(y-260,130);
    vec3 bare=tone*skin;
    static const vec3 cloth[]={
        {.41,.236,.12},{.31,.207,.16},{.115,.21,.39},{},
        {.065,.062,.091},{.83,.86,.86},{.37,.262,.20},{.84,.84,.78},
        {.24,.25,.34},{.14,.14,.20},{.097,.34,.16},{.23,.43,.42},
        {.36,.245,.18},{.53,.39,.26},{.71,.64,.46},{.144,.22,.39},
        {},{.53,.65,.725},{.20,.28,.30},{.30,.29,.29},
        {.18,.37,.43},{.72,.136,.13},{.27,.29,.32},{.43,.54,.6},
        {.40,.205,.42},{.14,.23,.355},{},{.175,.245,.385}
    };
    vec3 base=cloth[id];

    const vec3 white(.84,.86,.86), navy(.12,.19,.32), blue(.39,.56,.77);
    const double sweet=278+36*wash(w-55,42)-.25*max(0,w-82);
    const double v=front?w-.47*(y-217):400-y;
    const double scoop=front?260+.009*w*w-y:317+.004*w*w-y;
    const double fold=.97+.069*cos(.052*x+.019*y)+crease(w-93+.12*(y-240),8)
        +crease(y-117-.19*w,9)+.6*crease(y-168+.11*w,7);
    const double rib=.09*cos(.19*x);
    vec3 c=base*fold;
    // Distances are positive inside the fabric. Trim follows each cut.
    auto edge=[&](double d,vec3 trim,double width=6.){
        if(d<0)c=bare;
        else if(d<width)c=trim*fold;
        else c*=1+crease(d-width-2,4);
    };
    auto badge=[&](double u,vec3 metal){
        if(front&&abs(x-u)<21&&abs(y-281)<25)
            c=y>295?metal:abs(x-u+6)<8?navy:white*.83;
    };
    double d;
    switch(id){
    case 0: // Asymmetric biker dress
        d=x-.39*(y-215);
        if(front){
            if(abs(d)<5)c=gold;
            if(y>235 && abs(d)<.84*(y-235))c=vec3(.66,.4,.19)*fold;
            if(y>240 && w<.54*(y-240))c=bare;
            if(hypot(w-76,y-331)<7)c=gold;
        }
        edge(min(132-w-.28*(y-300),408-y),ink);
        break;
    case 1: // Single suspender over a ribbed bandeau
        if(y>176)c=steel*(fold+rib);
        edge(306-y,white);
        if(y<213&&w<73)c=base*(fold+crease(y-198,6)+crease(w-63,5));
        break;
    case 2: // Racing suit with articulated side panels
        d=w-84-.0015*(y-166)*(y-166);
        if(d>0)c=navy*(fold+.19*cos(.17*y));
        if(abs(d)<6)c=vec3(.22,.46,.91);
        edge(front?w-.23*(y-201):415-y,steel,5);
        break;
    case 4: // Radiating stripes and a single shoulder
        c=cos(12*atan2(y-201,x+123))>0?white*fold:ink*fold;
        edge(306+.56*x-y,ink,12);
        break;
    case 5: case 14: { // Knotted shirts, rolled sleeves
        double h=id==5?177:208;
        c*=1+crease(w-39-.17*(y-245),6);
        if(id==14&&abs(w-89)<30&&abs(y-281)<28)c*=1+crease(y-291,5)+crease(w-65,5);
        edge(min(v,y-h-.16*w),base*.75);
        if(front&&v>0&&v<28&&y>264)c=base*1.14;
        if(front&&((abs(y-h+.85*w)<12&&w<55)||hypot(x,y-h)<16))
            c=base*(1+.23*cos(.17*x));
        break;
    }
    case 6: // Off-shoulder blouse and laced waist
        if(y>213-.19*w)c=vec3(.14,.39,.41)*(fold+rib);
        else if(front&&w<27)c=abs(w-abs(mod(y,32)-16)*1.5)<4?gold:ink;
        edge(307-y,navy,11);
        break;
    case 7: // Open lab coat and cropped tank
        if(front){
            d=w-67-.16*abs(y-239);
            if(d<0){
                c=blue*(fold+rib*.5);
                edge(min(y-169,scoop),blue*.78);
            }else if(d<6)c=navy;
            else if(d<30&&y>265)c=white*1.1;
            badge(103,navy);
        }
        break;
    case 8: case 9:
        if(front){
            if(id==9)c*=1+crease(w-74,6)+.08*cos(.13*y);
            edge(id==8?w-.36*(y-213):max(w-67.,274.-y),steel,5);
            if(y<(id==8?213:274)&&w<5)c=steel;
            if(abs(x-81)+abs(y-292)*.8<23)c=id==8?gold:steel;
            if(id==9&&abs(x+91)<18&&abs(y-337)<31)c=ink*(1.3+.48*cos(.29*y));
        }
        break;
    case 10:
        c=vec3(.28,.31,.17)*(fold+crease(mod(y,39)-8,6));
        if(front&&abs(x+39)<15)c=abs(x+39)>10||mod(y,39)<7?steel:ink;
        edge(309-y,ink);
        break;
    case 11:
        edge(min(112-w-.57*(y-286),sweet-y),white);
        if(y>290&&y<407&&abs(w-.85*(393-y))<18)c=white;
        if(front&&w<18&&abs(y-378)<18&&(w<6||abs(y-378)<6))c=vec3(.8,.05,.05);
        break;
    case 12:
        if(front){
            edge(v,white,29);
            if(y<218&&abs(x-.41*(y-218))<4)c=ink;
            if(hypot(x,y-201)<11)c=gold;
            badge(96,white);
        }
        break;
    case 13:
        c=blue*(fold+crease(scoop-21,10)+crease(scoop-46,8));
        edge(min(scoop,105-w),blue*.78);
        if(y>290&&y<410&&abs(w-83)<6)c=blue;
        if(abs(x-96)<15&&y<386)c=base*(fold+crease(y-311,7));
        if(front&&abs(x-94)<29&&abs(y-218)<48)c=ink*(1.6+crease(y-241,5));
        break;
    case 15: case 21:
        c=white*(fold+rib*.65);
        edge(min(min(scoop+(id==15?18:0),119-w-.21*(y-310)),y-(id==15?178:201)),white*.83);
        if(id==15&&front&&abs(w-.44*(393-y))<3&&y>274&&y<390)c=steel*.6;
        if(id==15&&y<103-.22*w)c=navy*(fold+.21*sin(.09*x+.12*y));
        if(id==15&&front&&abs(x-48)<10&&abs(y-266)<18)c=steel*.66;
        break;

    case 17: case 25:
        edge(sweet-y,id==17?navy:gold,10);
        if(front&&hypot(w-45,mod(y-120,45)-22)<7&&y<260)c=gold;
        if(id==17&&(abs(y-394)<16||(front&&abs(x-83+.83*(y-356))<18&&y>323&&y<390)))c=navy;
        if(id==25&&abs(w-79+.48*(y-308))<4&&y>290&&y<415)c=gold;
        break;
    case 18:
        edge(min(min(y-199,scoop+21),110-w),ink);
        if(abs(w-.91*abs(y-289))<15&&y>199&&y<413)c=vec3(.17,.103,.078)*fold;
        if(front&&abs(x-89)<26&&abs(y-219)<46)c=ink*(1.5+crease(y-245,7));
        break;
    case 19:
        if(front&&w<69+.19*(y-175)){
            c=ink*(1.16+rib);
            edge(sweet-y+7,ink*.52,15);
        }else if(front&&w<91+.19*(y-175))c=base*1.39;
        break;
    case 20:
        c*=1+rib*2;
        edge(117-w-.68*(y-289),navy);
        break;
    case 22:
        c=steel*(.65*fold+crease(mod(y,55)-11,6)+crease(w-79,7));
        if(w<11)c=ink;
        if(w<4)c=gold;
        edge(min(y-181,113-w),ink,9);
        break;
    case 23:
        if((w>72&&y>259)||(y>sweet&&y<sweet+42))c=white*(fold+.11*sin(x*.26)*cos(y*.31));
        if(y>sweet+42&&w<=72)c=bare;
        if(y<244)c*=1+rib;
        break;
    case 24:
        d=min(104-w+.43*abs(y-164)-46.,sweet-y);
        edge(d,base*.59);
        if(y>273&&y<417&&abs(w-.92*abs(y-350))<16)c=base*fold;
        break;
    case 27:
        if(x>86+.17*(y-189))c=steel*fold;
        if(front&&w<5)c=steel;
        edge(126-w-.48*(y-290),navy);
        break;
    }
    if((id==1||id==21)&&y<407){
        double u=x-66-.135*(y-246);
        if(abs(u)<17){
            c=base*(fold+crease(abs(u)-12,4));
            if(abs(y-303)<12&&(abs(u)>10||abs(y-303)>7))c=gold;
        }
    }
    return c;
}
