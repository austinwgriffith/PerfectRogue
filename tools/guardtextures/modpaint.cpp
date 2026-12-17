// Offline finish pass for the custom outfit kit. Input is the original models
// directory, output is a separate directory containing only changed diffuse maps.
// Build with g++ -O3 -std=c++17 modpaint.cpp -lz -o modpaint
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "../../port/include/external/stb_image.h"
#include <zlib.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <algorithm>
#include <cmath>
#include <vector>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace std;
using Bytes=vector<unsigned char>;
struct P {
    double x,y,z;
    P operator+(P p)const{return {x+p.x,y+p.y,z+p.z};}
    P operator-(P p)const{return {x-p.x,y-p.y,z-p.z};}
    P operator*(double n)const{return {x*n,y*n,z*n};}
};
double sat(double v){return clamp(v,0.,1.);}
double soft(double d,double w){double a=sat(1-abs(d)/w);return a*a*(3-2*a);}
double rep(double d,double w){return remainder(d,w);}
P mix(P a,P b,double f){return a+(b-a)*sat(f);}
constexpr double tau=6.283185307179586;
const P gold{248,194,96},pearl{250,231,214},silver{194,215,238},ink{18,14,32};

P finish(P base,P p,int j,int id){
    double x=p.x,y=p.y,z=p.z,a=abs(x);
    bool maid=id==4||(id>=10&&id<=13),sailor=id==8||id==9||(id>=14&&id<=16);
    bool swim=id==5||id==6||(id>=32&&id<40);
    bool body=j==1||j==4;
    double front=sat((z-15)/45),side=sat((a-57)/75);
    double l=(base.x+base.y+base.z)/3;
    P trim=(id%3==1?silver:gold);
    // Long highlights follow the grain, gathering into soft folds at the waist.
    double t=x+.16*y+9*sin(.024*y+id)+.08*z;
    double r=y+.28*a+9*sin(.035*x+.01*z+id);
    double fold=sin(.116*r)+.48*sin(.205*r+.5);
    double gleam=pow(.5+.5*cos(t*.053+id),4);
    double shine=maid||sailor||swim|| (id>=22&&id<50)?.52:1.;
    double light=body?(.15*gleam-.045+.08*sin(.048*t)+
        .115*fold*soft(y-94,131)-.12*side):.085*sin(.056*a+.013*y)+.05*cos(.13*a+.02*z);
    P c=base*(1+light*shine)+P{24,22,28}*(shine*(body?gleam:.15)*sat(l/40));
    auto dye=[&](P color,double alpha){c=mix(c,color,alpha);};
    auto piping=[&](double d,P color,double w,double strength){
        dye(ink,soft(d+3,w*1.9)*strength*.78);
        dye(color,soft(d,w)*strength);
        dye(pearl,soft(d-1,w*.45)*strength*.48);
    };
    if(sailor) c=mix(base,c,.32);
    if(!body){
        if(j==2||j==3||j==5||j==7){
            if(maid){
                piping(a-254,pearl,7,.84);
                piping(a-242,gold,4,.65);
            }else if(id>=45&&id<50){
                dye(ink,.34*soft(rep(a+.45*y,45),7));
                piping(a-554,trim,6,.8);
            }else if(id>=40&&id<45){
                piping(a-558,trim,5,.73);
                dye(ink,.36*soft(a-553,12));
            }
        }
        return c;
    }
    // Angle is periodic around the body, including the centre back seam.
    double arc=atan2(x,z)/tau;
    if(maid||id>=17&&id<=21){
        double d=abs(arc)*700;
        double border=y-(maid?201:224)-10*cos(arc*tau*16);
        piping(border,pearl,6,.77);
        dye(pearl,.52*soft(hypot(rep(d,43.75),y-(maid?205:228))-9,4));
        if(maid){
            piping(a-70+.11*(y-165),pearl,6,front*.82);
            dye(gold,front*.9*soft(hypot(x,rep(y-12,45)),8));
            piping(y-62,pearl,9,.8);
        }else{
            piping(a-64-.12*(y-165),trim,4,front*.62);
            dye(pearl,.65*front*soft(abs(x)-abs(rep(y,42)),5)*soft(y-157,77));
        }
    }else if(sailor){
        // Leave the knot and front opening clear of the collar braid.
        double brooch=abs(x)+abs(y-297);
        piping(brooch-12,gold,5,front);
        dye(pearl,soft(brooch,7)*front);
        double back=sat((-z-17)/40)*sat((98-a)/12);
        piping(y-328,pearl,5,back);
        piping(y-337,gold,4,back*.8);
    }else if(swim){
        double wave=y-255-24*sin(arc*tau*2+id)-8*cos(arc*tau*4);
        piping(wave,pearl,8,.84);
        piping(wave+15,P{110,207,214},6,.76);
        piping(y-19+.31*a,pearl,6,.9);
        dye(silver,.45*soft(a-98-.08*y,18));
    }else if(id<8){
        double band=y-212-.34*a;
        piping(band,trim,6,.86);
        piping(y-43+.24*a,trim,7,.89);
        double u=rep(arc*800+18*sin(.024*y),100),v=rep(y+id*7,69);
        dye(pearl,.83*soft(abs(u*v)/18,2)*soft(hypot(u,v),18));
        dye(trim,.75*soft(abs(x)+abs(y-273)-21,6)*front);
    }else if(id<27){
        double strap=(id%2?x:-x)+.68*(y-238);
        dye(ink,.87*soft(strap,23));
        piping(abs(strap)-13,silver,4,.73);
        dye(silver,soft(hypot(strap,rep(y,36)),7));
        dye(ink,.88*soft(y-36,26));
        dye(silver,.94*soft(hypot(rep(arc*720,40),y-37),9));
        piping(max(a-30,abs(y-37)-15),silver,6,front);
    }else if(id<32){
        double vine=arc*720+(.25+.06*(id-27))*y+9*sin(.046*y);
        double u=rep(vine,120),v=rep(y,48);
        dye(P{43,80,47},soft(u,17)*.68);
        piping(u,gold,4,.84);
        double leaf=hypot((abs(u)-15)*.56,(v-.64*(abs(u)-15)));
        dye(P{177,206,98},.82*soft(leaf,11));
        dye(pearl,.56*soft(leaf,5));
        piping(y-47+.42*a,gold,6,.88);
    }else if(id<45){
        constexpr int collar[]={250,230,280,215,262};
        double lapel=a-(y-collar[id-40])*.42;
        dye(ink,.38*soft(lapel-32,9)*front*sat((y-196)/62));
        dye(pearl,.57*soft(lapel-26,6)*front*sat((y-196)/62));
        piping(a-10,pearl,4,.46*front);
        double button=hypot(x,rep(y+20-23,47));
        dye(ink,.68*soft(button,12)*front);
        dye(trim,soft(button,8)*front);
        dye(pearl,.9*soft(button,4)*front);
        dye(ink,.14*soft(rep(x+.06*y,26),5));
        piping(y-80,trim,5,.86);
    }else if(id<50){
        double wrap=(id%2?x:-x)+.53*(y-242);
        piping(abs(wrap)-19,trim,5,.68*front);
        double scale=abs(rep(arc*720,60))+abs(rep(y,56));
        dye(gold,.25*soft(scale-26,4)*sat((y-105)/45));
        dye(ink,.37*soft(rep(y+.27*x,18),7)*soft(y-78,36));
        piping(abs(x-45)+abs(y-79)-22,gold,6,front);
    }else{
        double u=rep(arc*720+18*sin(.022*y+id),120),v=rep(y+id*6,87);
        double theta=atan2(v,u),dist=hypot(u,v);
        int petals=4+id%4;
        double petal=soft(dist-14-6*cos(theta*petals),6);
        dye(id%2?gold:pearl,(id>=55?.36:.28)*petal);
        dye(pearl,.81*soft(dist,6));
        piping(y-(id>=55?85:69),trim,6,.8);
        piping(a-72-.13*(y-143),pearl,5,front*.43);
    }
    return c;
}
void word(Bytes& out,unsigned n){
    for(int shift=24;shift>=0;shift-=8)out.push_back(static_cast<unsigned char>(n>>shift));
}
void chunk(Bytes& out,const char* tag,const Bytes& data){
    word(out,data.size());
    auto start=out.size();
    out.insert(out.end(),tag,tag+4);
    out.insert(out.end(),data.begin(),data.end());
    word(out,crc32(0,out.data()+start,4+data.size()));
}
Bytes readPNG(fs::path path,int channels){
    int w,h,n;
    auto pixels=stbi_load(path.string().c_str(),&w,&h,&n,channels);
    if(!pixels||w!=256||h!=256)throw runtime_error(path.string());
    Bytes out(pixels,pixels+w*h*channels);
    stbi_image_free(pixels);
    return out;
}
void savePNG(fs::path path,const Bytes& data){
    Bytes raw,hdr,png={137,80,78,71,13,10,26,10};
    for(int i=0;i<256;i++){
        raw.push_back(0);
        raw.insert(raw.end(),data.begin()+1024*i,data.begin()+1024*(i+1));
    }
    word(hdr,256);word(hdr,256);hdr.insert(hdr.end(),{8,6,0,0,0});
    chunk(png,"IHDR",hdr);
    uLongf n=compressBound(raw.size());
    Bytes compressed(n);
    if(compress2(compressed.data(),&n,raw.data(),raw.size(),5)!=Z_OK)throw runtime_error("compression");
    compressed.resize(n);chunk(png,"IDAT",compressed);chunk(png,"IEND",{});
    ofstream out(path,ios::binary);
    out.write((char*)png.data(),png.size());
    out.close();
    if(readPNG(path,4)!=data)throw runtime_error("PNG round trip");
}
P skirt(P c,int id,double u,double v){
    // Cyclic UV around a twelve-panel skirt, with a separately woven hem.
    double phase=tau*12*u+.44*sin(v*3.4+tau*6*u);
    double f=sin(phase),ridge=pow(.5+.5*cos(phase+.9),4);
    c=c*(.99+.13*f-.21*soft(f, .42)+.06*cos(2*phase))+
        P{27,23,28}*(ridge*(.36+v));
    double h=v-.91;
    if(id>=45)h+=.036*cos(tau*(6+(id-40)%4)*u);
    P trim=id<40?pearl:(id%2?silver:gold);
    c=mix(c,ink,soft(h+.02,.034)*.62);
    c=mix(c,trim,soft(h,.014)*.85);
    c=mix(c,trim,soft(h+.052,.009)*.56);
    if(id>=45){
        double d=abs(rep(u*24,1))+.5*abs((h+.13)/.06);
        c=mix(c,trim,soft(d-.3,.12)*.63);
    }
    return c;
}
struct Tile{P p,q,r;int joint,size,count;};
struct UV{double u,v;};
void bake(fs::path src,fs::path dst,string name,int id){
    vector<P> verts(1);
    vector<int> joints(1);
    vector<UV> uv(1);
    map<string,map<int,Tile>> sheets;
    ifstream obj(src/(name+".obj"));
    string line,mat;
    while(getline(obj,line)){
        int i,k,l,a,b,c,j;
        double x,y,z;
        if(sscanf(line.c_str(),"v %lf %lf %lf",&x,&y,&z)==3)verts.push_back({x,y,z});
        else if(sscanf(line.c_str(),"vj %d",&j)==1)joints.push_back(j);
        else if(sscanf(line.c_str(),"vt %lf %lf",&x,&y)==2)uv.push_back({x*256,(1-y)*256});
        else if(line.rfind("usemtl ",0)==0)mat=line.substr(7);
        else if(sscanf(line.c_str(),"f %d/%d %d/%d %d/%d",&i,&a,&k,&b,&l,&c)==6){
            auto& sheet=sheets[mat];
            if(mat=="plaid")continue;
            int sx=lround(uv.at(a).u-2.5),sy=lround(uv.at(a).v-2.5);
            int size=lround(uv.at(b).u-uv.at(a).u)+5;
            if((size!=16&&size!=32)||sx<0||sy<0||sx+size>256||sy+size>256||
              abs(uv.at(c).v-uv.at(a).v-size+5)>.001)throw runtime_error("UV "+name);
            Tile& t=sheet[sy*256+sx];
            t={verts.at(i),verts.at(k)-verts.at(i),verts.at(l)-verts.at(i),joints.at(i),size,t.count+1};
        }
    }
    int written=0;
    for(auto& [key,sheet]:sheets){
        string file=name+"_"+key+".png";
        Bytes orig=readPNG(src/file,4),pixels=orig;
        auto paint=[&](int i,P color,double weight){
            int k=4*i;
            for(auto v:{color.x,color.y,color.z}){
                pixels[k]=lround(clamp(orig[k]+(v-orig[k])*weight,0.,255.));
                k++;
            }
        };
        auto sample=[&](int i){return P{double(orig[4*i]),double(orig[4*i+1]),double(orig[4*i+2])};};
        if(key=="plaid"){
            for(int i=0;i<65536;++i)paint(i,skirt(sample(i),id,(i%256+.5)/256,(i/256+.5)/256),1);
        }else{
            auto mask=readPNG(src/(name+"_skin_"+key.substr(5)+".png"),1);
            for(auto& [start,t]:sheet){
                if(t.count>1)continue;
                for(int y=0;y<t.size;y++)for(int x=0;x<t.size;x++){
                    int i=start+y*256+x;
                    if(mask[i]==255)continue;
                    P base=sample(i),color{};
                    // Bleed adjacent fabric colours slightly into one another.
                    // A two-texel guard fits inside each UV island padding.
                    if(x>=2&&y>=2&&x<t.size-2&&y<t.size-2){
                        P sum{};
                        double weight=0;
                        for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
                            int k=i+dy*256+dx;
                            double w=(3-abs(dx))*(3-abs(dy))*(1-mask[k]/255.);
                            sum=sum+sample(k)*w;
                            weight+=w;
                        }
                        base=mix(base,sum*(1/weight),.42);
                    }
                    for(double dx:{-.25,.25})for(double dy:{-.25,.25}){
                        P p=t.p+t.q*((x-2+dx)/(t.size-5))+t.r*((y-2+dy)/(t.size-5));
                        color=color+finish(base,p,t.joint,id)*.25;
                    }
                    paint(i,color,1-mask[i]/255.);
                }
            }
            for(int i=0;i<65536;i++)if(mask[i]==255&&!equal(orig.begin()+4*i,orig.begin()+4*i+4,pixels.begin()+4*i))
                throw runtime_error("skin changed");
        }
        if(orig!=pixels){savePNG(dst/file,pixels);written++;}
    }
    if(!written)throw runtime_error(name);
    printf("%s %d\n",name.c_str(),written);
}
int main(int argc,char**argv){
    if(argc!=3||fs::absolute(argv[1])==fs::absolute(argv[2]))return 1;
    fs::create_directories(argv[2]);
    ifstream manifest(fs::path(argv[1])/"models.txt");
    string line,tag,body,file;
    int id,count=0;
    while(getline(manifest,line)){
        istringstream row(line);
        if(row>>tag>>id>>body>>file&&tag=="model"){
            bake(argv[1],argv[2],fs::path(file).stem().string(),id);
            count++;
        }
    }
    return count?0:1;
}


