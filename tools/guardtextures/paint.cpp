// Offline uniform painter. Run from this directory:
// g++ -O2 -std=c++17 paint.cpp -lz -o paint && ./paint
// Each row of four outfits contains front, back and limb detail panels.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <vector>
#include <zlib.h>
using std::abs;
using std::clamp;
using std::sin;
using std::cos;
using std::exp;
using std::pow;
using std::atan2;
struct vec2 { double x,y; vec2(double a,double b):x(a),y(b){} };
struct vec3 {
    double x,y,z;
    vec3(double v=0):x(v),y(v),z(v){}
    vec3(double a,double b,double c):x(a),y(b),z(c){}
    vec3 operator+(vec3 b)const{return {x+b.x,y+b.y,z+b.z};}
    vec3 operator*(double b)const{return {x*b,y*b,z*b};}
    vec3 operator/(double b)const{return *this*(1/b);}
    void operator*=(double b){*this=*this*b;}
    void operator+=(vec3 b){*this=*this+b;}
};
double min(double a,double b){return std::min(a,b);}
double max(double a,double b){return std::max(a,b);}
double length(vec2 a){return hypot(a.x,a.y);}
double mod(double a,double b){return a-b*floor(a/b);}
double step(double a,double b){return b>=a;}
double smoothstep(double a,double b,double v){
    double t=std::clamp((v-a)/(b-a),0.,1.);
    return t*t*(3-2*t);
}
template<class T> T mix(T a,T b,double f){return a*(1-f)+b*f;}
double wash(double d,double width){return exp(-d*d/(width*width));}
// A tapered brush with a light catching edge on one side of the crease.
double crease(double d,double r){return .19*wash(d-r,r)-.30*wash(d,.7*r);}
double grain(int i,int j,int seed){
    unsigned n=i*63173u+j*172933u+seed*2917u;
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return ((n^(n>>16))&65535)/65535.-.5;
}
#include "field.inc"
vec3 paint(int id,vec3 vCloth,vec3 tone){
    if(id==18||id==19)return securityTop(id,vCloth.x,vCloth.y,vCloth.z,tone);
    if(id==4||id==9||id==14||id==20||id==22||id==24)
        return fieldTop(id,vCloth.x,vCloth.y,vCloth.z,tone);
#include "patterns.inc"
    bool armour=shock||id==22||id==27||id==0||id==18||id==9||id==24;
    bool dress=coat||id==5||id==6||id==7||id==19||id==17||id==25||id==15;
    double light=1, phase=id*1.73;
    // Small waist pulls, shoulder seams and broad creases at the side.
    light+=crease(y-108-.26*w-12*sin(x*.023+phase),13)*wash(w-85,55);
    light+=crease(y-65+.16*w+8*sin(x*.041),9)*wash(w-61,54);
    light+=crease(w-126+.12*(y-255)+8*sin(y*.033+phase),10)*wash(y-240,154);
    light+=crease(y-374+.32*w,7)*wash(w-117,57);
    light+=.11*sin(w*.053+.38*sin(y*.03)+phase)*wash(y-124,115);
    if(z<0){
        light+=crease(y-326-.16*w,8);
        light+=crease(x+3*sin(y*.03),5)*.55;
        light+=crease(y-238+.42*w,15)*wash(w-100,49);
    }
    if(armour){
        // Padded inserts and bevelled ribs.
        double rib=mod(y-.18*w,36.)-18;
        light+=crease(rib,5)*wash(y-165,65)*wash(w-48,60);
        light+=crease(w-113+.14*(y-230),6)*wash(y-280,105);
        if(z<0)light+=crease(w-38,6)*wash(y-235,92);
    }
    if(dress){
        light+=crease(w-80+sin(y*.024)*5,6)*wash(y-141,95);
        if(z>0)light+=crease(y-144-.29*(w-84),6)*wash(w-95,33);
    }
    if(z>0 && (id==14||id==15||id==17||id==1||id==23||id==27||id==10)){
        // Patch pocket with a curved flap, topstitch and inset fastener.
        double u=w-83, v=y-248;
        double edge=max(abs(u)-33,abs(v)-31+.18*abs(u));
        light+=crease(edge,4)*.8+crease(v-12+.23*abs(u),5)*wash(u,33);
        light+=.35*wash(u,5)*wash(v-17,5);
    }
    if(z>0 && (jacket||coat||id==19)){
        double lap=w-(jacket?.30:.40)*(y-148);
        light+=crease(lap-15,6)*smoothstep(146,190,y);
    }
    if(id==21)light+=crease(y-257+.18*w,6)*wash(w,88);
    if(id==4)light+=crease(y-410,5);
    if(id==9 && z>0){
        // Ribbed utility panels beside the opening.
        double edge=max(abs(w-87)-31,abs(y-215)-48);
        vec3 canvas=dye*(1.28+.19*cos(.28*w)+crease(y-244,6));
        clothColor=mix(canvas,clothColor,smoothstep(-4,4,edge));
        light+=crease(edge,6);
    }
    if(id==24){
        double panel=max(w-105,abs(y-203)-56);
        clothColor=mix(mix(dye,trim,.48),clothColor,smoothstep(-4,4,panel));
        light+=crease(panel,8)+crease(y-225,6)*wash(w,72);
    }
    if(id==20||id==22){
        double seam=y-286-.28*w;
        light+=crease(seam,8);
        if(id==20)light+=.17*cos((seam<0?y:x)*.19);
    }
    if(shock || id==9 || id==24){
        double plate=y-335-.29*w;
        light+=crease(plate,6)*wash(w-116,44);
        light+=crease(w-101+.17*(y-257),7)*wash(y-250,87);
    }
    // Keep the shoulder caps and upper back in the same projection.
    if(id==0){
        double edge=w+.32*(y-340)-90;
        vec3 hide(.50,.275,.089);
        clothColor=mix(clothColor,hide*(.94+.24*wash(w-108,32)+crease(edge,7)),
            smoothstep(-5,5,edge)*smoothstep(259,301,y));
        if(z<0)light+=crease(y-303-.74*w,9)+crease(y-339-.74*w,9);
    }
    if(shock){
        double edge=y-309-.36*w;
        if(z<0)edge=y-344+.45*w;
        double cap=smoothstep(-4,5,edge)*smoothstep(33,69,w);
        clothColor=mix(clothColor,vec3(.185,.196,.22)*(1+.24*wash(edge-11,9)+crease(edge,6)),cap);
        if(z>0 && y<166)light+=.18*cos(.23*x)*wash(y-115,49);
    }
    // The other belts use the shared hip projection, below the rib cage.
    if(id==17){
        double height=armour?25:16;
        double d=y-87-.055*w;
        vec3 band=mix(ink,pants,.35)*(.92+.24*wash(d-9,7));
        band+=silver*(.29*wash(abs(d)-height+4,2.8));
        if(abs(w-74)<9)band=mix(band,dye,.65);
        if(z>0){
            double clasp=max(w-(armour?33:23),abs(d)-height+2);
            vec3 metal=(id==15||id==17?gold:silver)*(.52+.27*wash(d-8,5));
            if(armour)metal*=.77+.21*cos(x*.46);
            band=mix(metal,band,smoothstep(-2,2,clasp));
        }
        clothColor=mix(band,clothColor,smoothstep(height-2,height+3,abs(d)));
    }
    if(id==7&&z>0){
        double badge=abs(x+83)+abs(y-268)*.7;
        if(badge<24)clothColor=badge<15?dye:trim;
    }
    if(id==21&&z>0&&abs(y-229)<10&&abs(x-62)<23)clothColor=gold;
    return clothColor*std::clamp(light,.54,1.38);
}
// A separate relief map follows each sleeve or trouser leg. The longitudinal
// edges fade to neutral so the pattern can restart at a rotating joint.
double limb(int id,double u,double v){
    double t=sin(v*.03+id);
    double f=crease(u-19-5*t,5)+crease(u+38+4*t,7)*.65;
    f+=crease(v-134+.55*u+11*sin(u*.06+id),10)*wash(u,54);
    f+=crease(v-167-.33*u,7)*wash(u-12,45);
    f+=crease(v-51-.24*u,8)*wash(u+16,48);
    if(id==22||id==27||id==2||id==10||id==9||id==18){
        f+=crease(max(abs(u)-34,abs(v-84)-35),5);
        f+=.55*crease(v-95,4)*wash(u,35);
    }
    return 1+f*smoothstep(0,24,min(v,220-v));
}
using byte=unsigned char;
using Bytes=std::vector<byte>;
void word(Bytes& out,unsigned n){
    for(int shift=24;shift>=0;shift-=8)out.push_back(byte(n>>shift));
}
void chunk(Bytes& out,const char* tag,const Bytes& data){
    word(out,data.size());
    auto start=out.size();
    out.insert(out.end(),tag,tag+4);
    out.insert(out.end(),data.begin(),data.end());
    word(out,crc32(0,out.data()+start,4+data.size()));
}
#include "alternate.inc"
int main(int argc,char** argv){
    bool alternate=argc==2 && !std::strcmp(argv[1],"--alternate");
    if(argc!=1 && !alternate)return 2;
    constexpr int W=768,H=864;
    Bytes pixels;
    auto put=[&](double v){pixels.push_back(byte(std::clamp(v,0.,1.)*255+.5));};
    for(int j=0;j<H;++j){
        pixels.push_back(0);
        for(int i=0;i<W;++i){
            int id=j/96*4+i/192, side=i/64%3;
            double noise=.145*grain(i,j,id)+.105*grain(i/3,j/3,id);
            if(j>=672){
                constexpr int slots[]={4,9,14,20,22,24,0,1,2,10,27,15};
                vec3 c=waist(slots[(j/96-7)*6+i/128],(i%64+.5)*6-192,144-(j%96+.5)*4,(i/64)%2==0);
                c*=1+noise;
                put(c.x);put(c.y);put(c.z);put(1);continue;
            }
            if(side==2){
                // Independent monochrome maps packed into RGB. Long garments
                // get uninterrupted vertical folds instead of repeating sleeves.
                double u=(i%64+.5)*3-96,t=(j%96+.5)/96;
                double a=limb(id,u,t*220);
                double b=1+.13*sin(u*.088+1.7*t+id)+.055*cos(.24*u-3*t)
                    +crease(u+42+16*t,7)+crease(u-55-12*t,6)
                    +crease(t*800-97+.46*u,14)*wash(u+20,52);
                if(id==12||id==13||id==7||id==5||id==25){
                    b+=crease(t*800-(id==7||id==5||id==25?263:608),8);
                }else{
                    b+=crease(t*800-400+.47*u,14)+crease(t*800-457-.26*u,19)
                       +crease(t*800-656-.28*u,11)+crease(t*800-686+.34*u,13);
                }
                if(id==20||id==22){
                    b+=.24*cos(.194*u+.7*sin(t*22))+.16*cos(t*57+.08*u)
                        +crease(t*800-328+.62*u,15)+crease(t*800-533-.35*u,14);
                    a+=.23*cos(.182*u+sin(t*8))+.10*cos(.165*t*220+u*.05);
                }
                if(id==21){
                    double pocket=max(abs(u)-36,abs(t*800-165)-56);
                    b+=crease(pocket,8)+crease(t*800-129,6)*wash(u,40);
                }
                if(id==2||id==9||id==10||id==24||id==4||id==15){
                    double d=t*800;
                    b+=crease(abs(u)-33,5)+crease(abs(d-436)-67,9);
                    b+=wash(d-436,56)*(.32+.19*cos(.153*u));
                    b+=smoothstep(525,560,d)*(.18*cos(d*.16)+.14*sin(u*.18));
                }
                double leather=1+.21*wash(u-18,19)+crease(t*220-67+.47*u,9)
                    +crease(t*220-93-.16*u,10)+crease(abs(u)-37,5);
                put((a+noise)*.5);put((b+noise)*.5);put((leather+noise)*.5);put(1);continue;
            }
            vec3 c;
            double skin=0;
            for(int a=0;a<3;++a)for(int b=0;b<3;++b){
                vec3 pos((i%64+(a+.5)/3)*6-192,512-(j%96+(b+.5)/3)*6,side?-90:90);
                auto top=alternate?alternateTop:paint;
                vec3 base=top(id,pos,0);
                c+=base/9;
                skin+=(top(id,pos,1).x-base.x)/9;
            }
            c*=1+noise;
            put(c.x);put(c.y);put(c.z);put(1-skin/1.6);
        }
    }
    Bytes png={137,80,78,71,13,10,26,10}, hdr;
    word(hdr,W);word(hdr,H);hdr.insert(hdr.end(),{8,6,0,0,0});
    chunk(png,"IHDR",hdr);
    uLongf n=compressBound(pixels.size());
    Bytes compressed(n);
    if(compress2(compressed.data(),&n,pixels.data(),pixels.size(),9)!=Z_OK)return 1;
    compressed.resize(n);chunk(png,"IDAT",compressed);chunk(png,"IEND",{});
    FILE* file=fopen(alternate?"alternate.png":"uniforms.png","wb");
    if(!file)return 1;
    fwrite(png.data(),1,png.size(),file);
    return fclose(file);
}
