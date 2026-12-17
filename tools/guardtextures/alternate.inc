// Alternate fitted tops. Paint with black and white skin to derive a
// continuous skin weight, including the antialiased neckline and ties.
vec3 alternateTop(int id,vec3 p,vec3 tone){
    if(id==3||id==16||id==26)return vec3(0);
    const double x=p.x,y=p.y,w=abs(x);
    const bool front=p.z>0;
    const vec3 steel(.64,.70,.75),gold(.89,.66,.24),ink(.069,.064,.09);
    // Hem, neckline depth, opening angle and edge width in rest coordinates.
    struct Cut { double hem,neck,slope,edge; };
    static const Cut cuts[]={
        {185,244,.55,12},{204,228,.46,10},{178,239,.42,9},{},
        {197,244,.55,6},{201,221,.48,16},{186,227,.40,15},{178,232,.43,16},
        {190,219,.46,13},{183,222,.48,9},{202,235,.52,8},{190,245,.51,11},
        {172,217,.43,20},{186,225,.49,18},{207,237,.46,15},{183,226,.42,12},
        {},{197,221,.43,16},{198,236,.51,8},{176,221,.45,18},
        {185,242,.50,8},{204,243,.52,12},{181,233,.47,11},{174,232,.54,17},
        {201,242,.43,9},{186,225,.45,14},{},{179,231,.46,11}
    };
    Cut cut=cuts[id];
    bool tie=id==5||id==6||id==14||id==17;
    bool blazer=id==7||id==8||id==12||id==13||id==19||id==25;
    bool strap=id==1||id==4||id==11||id==18||id==21||id==24;
    bool military=id==2||id==9||id==10||id==20||id==22||id==27;
    double hem=y-cut.hem-(tie?13*sin(w*.025):.085*w);
    double opening=w-(y-cut.neck)*cut.slope;
    if(strap||id==23) opening=cut.neck+.014*w*w-y;
    if(id==4||id==24) opening=max(251.-y,abs(w-45.)*.87+302.-y);
    if(id==20) opening=238+.009*w*w-y;
    if(!front)opening=(strap?301.:397.)-y+.003*w*w;
    double arm=strap?112.-w-.31*(y-300):500.;
    if(strap && !front)arm=max(arm,12.-abs(w-.76*abs(y-332.)));
    double skin=.98+.035*cos(.045*x);
    if(front){
        skin-=.26*wash(x,7)*wash(y-291,42);
        skin-=.40*wash(x,7)*wash(y-116,8);
        skin+=.09*wash(x,9)*wash(y-107,5);
    }else skin-=.08*wash(x,9)*wash(y-260,130);
    vec3 bare=tone*skin;
    vec3 accent=(id==6||id==8||id==14||id==15||id==17||id==25)?gold:steel;
    vec3 c=paint(id,p,0);
    // Replace the high collar, shirt insert and old opening with new fabric.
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
    double weave=.95+.08*cos(.055*x+.012*y)+crease(hem-17-.22*w,8)
        +.7*crease(w-95+.14*(y-240),9);
    if(front && (w<86 || blazer || strap || tie || y>345))c=base*weave;
    if(!front && (strap||blazer||tie))c=base*(weave+crease(x,6));
    if(id==0 && front && w<114-.44*abs(y-284))c=steel*(1+crease(y-259-.14*w,6));
    if(id==1){
        c=base*(weave+crease(w-78,7)+crease(y-264,6))*1.48;
        if(hem>29 && opening<38)c=vec3(.57,.62,.62)*weave;
        if(front && w<39 && y<245)c=base*(1.2+crease(y-237,4));
    }
    if(id==4)c=paint(id,p,0);
    if(id==20)c=fieldTop(id,x,y,p.z,0);
    if(id==21){
        if(w>73+.09*(y-280))c=vec3(.86,.86,.80);
        if(abs(w-67-.125*(y-280))<15)c=base*(1+crease(w-63,4));
        if(front&&abs(w-70)<12&&abs(y-295)<9)c=gold;
    }
    if(id==22&&front)c=base*(weave+.19*cos(.117*(y-.16*w)));
    if(id==23 && y>339-.27*w)c=vec3(.78,.84,.88)*weave;
    if(id==24 && hem<46)c=vec3(.204,.168,.233)*(weave+.1*cos(.25*x));
    if(id==18 && abs(w-(front?91:.72*abs(y-278)))<13)c=ink;
    if(id==6&&abs(w-82)<13)c=vec3(.16,.36,.37);
    if(front && blazer && opening<cut.edge+22){
        c=base*(1.3+crease(opening-24,6));
        if(id==19||id==12||id==13)c=mix(c,ink,.35);
    }
    if(front && military && w<87 && id!=20)c*=1+.15*cos(.15*(y-.23*w));
    if(front && (military||blazer||id==15||id==17||id==14)){
        if(abs(x+91)<23 && abs(y-297)<10)c=accent;
        if((id==2||id==10||id==9)&&abs(x-88)+abs(y-278)<22)c=steel;
        if((id==12||id==13||id==7||id==19||id==8)&&abs(x+92)<20&&abs(y-264)<26)
            c=abs(x+92)<12&&abs(y-267)<14?ink:steel;
    }
    double border=min(opening,min(arm,hem));
    if(border<cut.edge)c=mix(c,ink,.48);
    if(abs(border-4)<2.3)c=mix(c,accent,.76);
    if(front && !strap && w<4 && y<cut.neck)c=military?steel:ink;
    if(front && abs(x-10)<4 && y<cut.neck && mod(y-10,29.)<7)c=accent;
    if(border<0)c=bare;
    // Suspender hardware and the shoulder harness run outside the bodice.
    if((id==1||id==18||id==21||id==11) && y>249 && y<380){
        double strapLine=front?w-72-.26*(y-284):w-.88*abs(y-330);
        if(abs(strapLine)<(id==1?17:12)){
            c=(id==18?ink:base)*(1.15+crease(abs(strapLine)-8,3));
            if(id==1 && abs(strapLine)>12)c=steel*.82;
            if(abs(y-304)<9 && (abs(strapLine)>7 || abs(y-304)>5))c=steel;
        }
    }
    if(id==18 && front){
        double u=x-90+.19*(y-206);
        if(abs(u+12)<20 && y>249 && y<297)c=ink*(1.4+.25*cos(.35*y));
        double pouch=max(abs(u)-36+.13*(217-y),abs(y-207)-62);
        if(pouch<0){
            c=vec3(.14,.104,.102)*(1.1+crease(pouch+7,5)+.23*cos(u*.09));
            if(abs(y-247)<9)c=ink;
            if(hypot(u,y-247)<6)c=steel;
        }
    }
    if(front && (id==4||id==24) && y>292 && y<406){
        double line=w-68+.44*(y-310);
        if(abs(line)<8)c=id==4?steel:base;
    }
    if(front && (id==15||id==25) && hem>10 && opening>15){
        if(hypot(w-42,mod(y-202,38.)-19)<5)c=gold;
        if(id==25 && y>303 && abs(x-82)+abs(y-316)*2<38)c=gold;
    }
    if(front && id==9 && hem>15 && abs(w-88)<32 && abs(y-248)<34)
        c=base*(1.45+.18*cos(.32*w)+crease(y-264,5));
    if(front && id==27 && opening>0 && opening<17)c=steel;
    if(front && id==7 && abs(x-90)<24 && abs(y-267)<4)c=ink;
    if(tie && front){
        double bow=abs(y-cut.hem+.42*w)-(.23*w+6);
        if((bow<0&&w<45)||hypot(x,y-cut.hem)<12)c=base*(1.06+.32*sin(x*.19));
    }
    // A narrow band and charm echo the original collar or neck scarf.
    if((id==4||id==6||id==11||id==15||id==17||id==24||id==25)&&abs(y-405)<10)
        c=id==11?steel:id==6||id==17?vec3(.12,.19,.28):base;
    if(front && (id==6||id==15||id==17||id==25)&&w+abs(y-394)<12)c=gold;
    return c;
}
