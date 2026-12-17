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
if(id==19){dye=vec3(115.,114.,119.)/255.; trim=vec3(25.,24.,32.)/255.; pants=vec3(75.,73.,73.)/255.;}
if(id==20){dye=vec3(48.,84.,97.)/255.; trim=vec3(73.,62.,48.)/255.; pants=vec3(80.,67.,53.)/255.;}
if(id==21){dye=vec3(223.,223.,204.)/255.; trim=vec3(182.,34.,29.)/255.; pants=vec3(170.,41.,31.)/255.;}
if(id==22){dye=vec3(70.,71.,71.)/255.; trim=vec3(49.,85.,97.)/255.; pants=vec3(80.,69.,57.)/255.;}
if(id==23){dye=vec3(111.,136.,153.)/255.; trim=vec3(192.,211.,222.)/255.; pants=vec3(150.,170.,182.)/255.;}
if(id==24){dye=vec3(110.,71.,112.)/255.; trim=vec3(56.,30.,57.)/255.; pants=vec3(76.,54.,78.)/255.;}
if(id==25){dye=vec3(32.,56.,89.)/255.; trim=vec3(179.,149.,75.)/255.; pants=vec3(48.,51.,53.)/255.;}

if(id==27){dye=vec3(43.,59.,90.)/255.; trim=vec3(161.,181.,193.)/255.; pants=vec3(56.,66.,80.)/255.;}
// Blouses, dress uniforms and open jackets use different collar treatments.
bool scarf=id==6||id==7||id==17||id==25;
bool jacket=id==8||id==9||id==20;
bool coat=id==12||id==13;
bool skirt=id==5||id==25;
bool shock=id==2||id==10;
bool suit=id==8||id==12||id==13||id==19||id==25;
float x=vCloth.x,y=vCloth.y,z=vCloth.z,w=abs(x);
float front=smoothstep(0.,55.,z);
vec3 ink=vec3(.065,.067,.09), silver=vec3(.66,.69,.72), gold=vec3(.75,.58,.23);
vec3 clothColor=dye;
{
    float curve=length(vec2((w-55.)/70.,(y-268.)/64.));
    float shade=1.-.29*exp(-pow(abs(curve-1.)/.36,2.))*smoothstep(-28.,60.,267.-y+.35*(w-55.))*front;
    float dart=w-82.-.16*(y-210.)+18.*exp(-pow(abs(y-147.)/86.,2.));
    float yoke=y-349.-.4*w;
    float v=w-max(0.,(y-199.)*.36);
    float fold=.93+.065*cos(.081*w+.006*y)+.04*sin(y*.053+.017*x);
    clothColor*=1.-.16*smoothstep(-4.,4.,dart);
    clothColor+=vec3(.06)*(1.-smoothstep(1.,5.,abs(dart)));
    if(scarf){
        vec3 silk=(id==6||id==8||id==25)?vec3(.11,.16,.22):trim;
        if(id==5 && abs(w-85.-.035*(y-200.))<10.) clothColor=trim;
        if(id==6 && (front<.4||v>0.)) clothColor=trim*(.86+.18*cos(.11*x));
        if(id==7 && front>.5 && v<0.) clothColor=trim;
        if(id==7){
            silk=vec3(.33,.41,.56);
            if(front>.55 && abs(x-12.)<5. && mod(y,49.)<9. && y<230.) clothColor*=.59;
            if(front>.5 && abs(x+81.)<30. && abs(y-262.)<5.) clothColor*=.62;
        }
        if(front>.5){
            if((suit||id==14)&&v<0.) clothColor=id==19?trim:id==13||id==25?vec3(.48,.59,.68):vec3(.77,.79,.77);
            if((suit||id==7||id==6)&&v>0.&&v<33.&&y>193.) clothColor=dye*(.65+.49*smoothstep(0.,31.,v));
            if(y<210. && w<5.) clothColor*=.52;
            if((id==14||id==17||id==25)&&abs(w-56.)<6. && mod(y,55.)<10. && y<260.) clothColor=gold;
            float tail=abs(x-16.+.29*(y-357.));
            if(y<390. && y>232.+tail && tail<21.+.05*(355.-y)) clothColor=silk*(.76+.25*cos(.21*tail)+.15*step(17.,mod(.17*x+y,22.)));
        }
        float band=y-410.+front*(43.-.51*w);
        if(band>0. || (front>.5 && length(vec2(x-16.,y-374.))<29.)) clothColor=silk*(.82+.18*cos(band*.14));
    }
    if(id==1||id==15||id==18){
        if(front>.55 && w<.29*(y-246.) && id!=18) clothColor=id==15?silver:trim;
        if(w<4. && front>.4) clothColor*=.42;
        if(id==18 && y<228.) clothColor*=.81+.17*cos(y*.17);
        if(id==15 && front>.4 && abs(y-184.-.57*w)<5.) clothColor=silver;
    }
    if(id==0){
        clothColor*=mix(1.,1.25,smoothstep(-5.,5.,y-330.-.39*w));
        if(front>.4 && w<min(135.,(y-124.)*1.17) && w<.69*(452.-y)+37.){
            clothColor=trim*(.83+.1*cos(x*.03));
            if(abs(y-246.-w*.17)<7.) clothColor*=.45;
        }
        if(front<.4 && w<57.) clothColor*=.72+.2*sin(.11*(y-.74*w));
    }
    if(id==4){
        float ray=atan2(x,520.-y);
        clothColor=mix(dye,vec3(1.),.98*pow(abs(cos(ray*24.)),6.));
        clothColor=mix(clothColor,ink,smoothstep(414.,422.,y));
    }
    if(id==11) clothColor=mix(clothColor,trim,smoothstep(-5.,5.,y-276.-w*.48));
    if(id==23){
        clothColor=mix(clothColor,trim,max(smoothstep(-5.,5.,y-354.+.36*w),1.-smoothstep(136.,144.,y)));
        if(w<4. && front>.4) clothColor*=.5;
    }
    if(id==24){
        clothColor=mix(clothColor,trim*(.85+.2*cos(.19*x)),smoothstep(-5.,5.,y-368.-.53*w));
        clothColor=mix(clothColor,mix(trim,dye,.39),max(1.-smoothstep(220.,228.,y),smoothstep(8.,16.,dart)));
        clothColor=mix(trim,clothColor,smoothstep(3.,9.,abs(dart)));
    }
    if(id==5){
        if(front>.5 && w<.39*(y-300.)) clothColor=tone;
        if(front>.5 && y>296.) clothColor=mix(vec3(.95,.95,.94),clothColor,smoothstep(13.,21.,abs(w-.45*(y-296.))));
        if(front>.6 && w<4. && y<310.) clothColor*=.75;
        if(front>.6 && w<6. && y<284. && mod(y,46.)<8.) clothColor=trim;
        if(abs(w-85.-.035*(y-200.))<9.) clothColor=trim;
    }
    if(id==12||id==13||id==19){
        if(front>.42){
            float lapel=w-.40*(y-145.);
            vec3 blouse=id==19?vec3(.115,.12,.16):id==12?vec3(.88,.86,.78):vec3(.42,.55,.66);
            clothColor=mix(blouse,clothColor,smoothstep(-3.,3.,lapel));
            if(lapel>0. && lapel<29. && y>145.) clothColor=dye*(.62+.42*smoothstep(0.,22.,lapel));
            if(id==19){
                if(lapel<0. && y>305.+.023*w*w) clothColor=tone;
            }else{
                // A lined scoop follows the blouse independently of the jacket lapels.
                float edge=y-333.-.014*w*w;
                if(lapel<0. && edge>-9.) clothColor*=1.12;
                if(lapel<0. && edge>0.) clothColor=tone;
            }
            if(y<186. && abs(x-18.)<6. && mod(y,55.)<10.) clothColor=ink;
        }
    }
    if(id==14){
        // Keep the khaki shirt even across the chest.
        shade=1.;
        if(front>.45){
            if(w<.39*(y-300.)) clothColor=tone;
            if(abs(w-.42*(y-297.))<20. && y>301.) clothColor=dye*1.23;
            if(w<4.&&y<290.) clothColor*=.61;
        }
    }
    if(id==27){
        clothColor=dye*(1.29+.23*cos(.064*x));
        if(front>.45) clothColor=mix(trim*.82,clothColor,smoothstep(-4.,4.,w-max(12.,.27*(y-276.))));
        if(front>.45 && y>280.) clothColor=mix(vec3(.68,.76,.82),clothColor,smoothstep(4.,10.,abs(w-.27*(y-276.))));
        if(front>.45 && abs(w-69.)<27. && y>240. && y<305.) clothColor*=.64+.4*step(294.,y);
        if(w<6.) clothColor*=.58;
        clothColor*=mix(1.,.66,smoothstep(5.,13.,dart));
    }
    if(id==22){
        clothColor=dye*(.94+.16*cos(.065*y));
        clothColor=mix(clothColor,trim*1.25,smoothstep(-5.,5.,y-333.-.45*w));
        if(y>368. && abs(w-74.)<9.) clothColor=silver*.71;
        if(y<190. && abs(w-84.)<32.) clothColor*=.58;
        if(abs(w-75.)<59. && front>.5 && y>172. && y<336.){
            clothColor*=.54+.47*smoothstep(1.,14.,min(abs(w-16.),abs(w-134.)));
            if(abs(y-260.)<6.||abs(y-321.)<5.) clothColor*=.46;
            if(x>0. && abs(y-300.)<16. && abs(x-76.)<39.) clothColor=(abs(x-76.)+.9*abs(y-299.)<19.)?silver:ink;
        }
        if(w<6.) clothColor=ink;
        if(y<170.) clothColor*=.66;
    }
    // dataDyne diamond and contrast shoulder plates.
    if(shock||id==9){
        if(shock) clothColor=mix(clothColor,ink,smoothstep(-4.,4.,dart));
        if(shock) clothColor=mix(clothColor,vec3(.27,.29,.33),smoothstep(-4.,4.,yoke));
        if(shock && abs(yoke)<6.) clothColor=trim;
        if(id==9 && abs(dart)<5.) clothColor=vec3(.32,.31,.36);
        if(w<5. && front>.55) clothColor=ink;
        if(z<0.){
            float diamond=w/81.+abs(y-254.)/126.;
            if(diamond<1.12) clothColor=(id==9)?vec3(.32,.055,.05):silver*.64;
            if(diamond<.99) clothColor=ink;
            if(diamond<.81 && (x>4.||y<250.)) clothColor=silver;
            if(diamond<.53 && (x>12.||y<235.)) clothColor=ink;
        }
    }
    if(id==20) clothColor*=.91+.10*cos((y<270.?y:x)*.18);
    if(id==21){
        clothColor=dye*(.94+.06*cos(.39*x));
        if(front>.4 && y>339.+.012*w*w) clothColor=tone;
        if(front>.4 && y<278.-.22*w && w<94.) clothColor=trim;
        float strap=abs(w-68.-.18*(y-280.));
        clothColor=mix(clothColor,trim,max(1.-smoothstep(20.,27.,strap),1.-smoothstep(185.,193.,y)));
        clothColor=mix(clothColor,ink,(1.-smoothstep(14.,20.,strap))*(1.-smoothstep(18.,24.,abs(y-280.))));
    }
    if(jacket && front>.45){
        float zip=w-clamp(.30*(y-150.),0.,91.);
        if(zip<6.){
            vec3 lining=(id==20?vec3(.12,.19,.2):vec3(.60,.65,.69))*(.94+.04*cos(.42*x));
            float neck=y-309.-.014*x*x;
            if(neck>-9.) lining*=1.24;
            if(neck>0.) lining=tone*(.96-.32*exp(-pow(abs(x)/8.,2.)-pow(abs(y-315.)/34.,2.)));
            clothColor=mix(lining,clothColor,smoothstep(-3.,5.,zip));
            clothColor=mix(clothColor,silver*(.67+.15*sin(y*.79)),smoothstep(0.,2.,zip)*(1.-smoothstep(4.,6.,zip)));
        }
    }
    if(front>.5){
        if((id==12||id==13||id==19) && abs(-x-85.)<22. && abs(y-259.)<37.){
            clothColor=abs(-x-85.)<13. && abs(y-265.)<18.?ink:silver;
        }
        if((id==14||id==15||id==17||id==9||id==18||shock||id==22) && abs(-x-83.)<30. && abs(y-294.)<10.) clothColor=id==14?ink:silver*.78;
        if((id==14||id==15||id==17||id==22||id==9) && abs(-x+88.)<27. && abs(y-305.)<14.) clothColor=id==22||id==9?vec3(.32,.37,.44):gold;
        if(shock && abs(-x+67.)+abs(y-289.)<33.) clothColor=silver*(.8+.19*cos(.26*x));
        if(id==8 && abs(-x+86.)<22. && abs(y-281.)<27.) clothColor=abs(-x+86.)<13.?vec3(.66,.09,.07):gold;
    }
    // Keep the throat continuous across the joint and collar pieces.
    if((jacket||id==12||id==13||id==14||id==19||id==21||id==5) && y>405.+.27*w && w<63.) clothColor=tone;
    if((id==12||id==13) && y>285.){
        // Keep the cloth folds off the exposed skin and the neck joint.
        float edge=y-333.-.014*w*w;
        float skin=max(front*smoothstep(-1.,3.,edge),smoothstep(402.,419.,y)*float(w<53.));
        // Compensate for the trench mesh's baked lapel shadow.
        float valley=front*exp(-.0026*w*w-.00043*(y-333.)*(y-333.));
        vec3 throat=tone*(.96+.58*valley-.07*smoothstep(391.,440.,y));
        clothColor=mix(clothColor*shade*fold*1.12*(1.+.42*valley),throat,skin);
    }else clothColor*=shade*fold*1.12;
}
