#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>

namespace pl {
static const int NP=20, NPRE=32;
static const char* NAMES[NP]={"Bloop","Bend Time","FM","Ratio","Fold","Glide","Cutoff","Reso","Vowel","Wobble",
 "Wob Rate","Step Rate","Gate","Jump","Pattern","Chaos","Echo","Space","Drive","Output"};
struct Preset{const char* name; const char* v;};
// one digit (0-9) per knob, Output excluded
static const Preset P[NPRE]={
 {"Liquid Portal","8432256562431434323"},{"Blob Factory","9353145653233551213"},{"Acid Droplets","8265373852631442313"},{"Alien Gargle","7546423578743365324"},
 {"Neon Eel","6534287667321476432"},{"Bubble Reactor","9231135740432537212"},{"Slime Voltage","2473534766544345244"},{"Frog Computer","8362245384341658321"},
 {"Plasma Drip","9323018730224269542"},{"Error Creature","7689552665554579327"},{"Jelly Radio","5443156498332333443"},{"Goo Carousel","8434366563761344433"},
 {"Cosmic Hiccup","9164423674431787523"},{"Mercury Talk","4432175489362365322"},{"Zap Tadpoles","1186323842751645423"},{"Mind Melt","6654477577834456645"},
 {"Deep Gloop","9631124575331236232"},{"Laser Plankton","0256532853842777522"},{"Wet Circuit","8357644762444552326"},{"DMT Aquarium","8432256653521468764"},
 {"Squelch Serpent","6441367876531334426"},{"Data Bubbles","9172201720551878311"},{"Toxic Yawn","3625678386211124457"},{"Hyper Droplet","9240132841851663312"},
 {"Vowel Parasite","5533344589653455335"},{"Crystal Spit","9187400831432699641"},{"Mutant Gulp","7724555678433345236"},{"Orbit Ooze","7533287664121454565"},
 {"Nano Chatter","8265463753852897213"},{"Lava Lamp","6422015671112224663"},{"Demon Bath","2715778575442356458"},{"Portal Overload","8567666767753788538"}};

struct Svf{float a=0,b=0,lp=0,bp=0;
 void run(float in,float g,float k){float a1=1/(1+g*(g+k)),v3=in-b,v1=a1*a+g*a1*v3,v2=b+g*v1;a=2*v1-a;b=2*v2-b;lp=v2;bp=v1;}};

struct Engine{
 float sr=44100,p[NP]={};
 double beats=0; long long step=-1;
 float stepPos=0,ph=0,mph=0,pitch=48,target=48,env=0,amp=0,note=48,vel=1,dcx=0,dcy=0,level=0,wob=0;
 bool gateOn=false;
 Svf lp,form[3];
 std::vector<float> dl[2],cm[4]; int dw=0,cw[4]={}; float damp[4]={};
 void prepare(double s){ sr=(float)s; for(auto& d:dl) d.assign((size_t)(sr*2),0.f);
  const float t[4]={.0297f,.0371f,.0411f,.0437f}; for(int i=0;i<4;++i){cm[i].assign((size_t)(sr*t[i]),0.f);cw[i]=0;damp[i]=0;}
  dw=0;step=-1;amp=env=0;gateOn=false;lp={};for(auto& f:form)f={}; }
 void noteOn(int n,float v){ if(!gateOn){beats=0;step=-1;} note=(float)n;vel=.5f+.5f*v;gateOn=true; }
 void noteOff(){gateOn=false;}
 static float rnd(int a,int b){uint32_t x=(uint32_t)a*374761393u+(uint32_t)b*668265263u;x=(x^(x>>13))*1274126177u;return ((x^(x>>16))&0xffffff)/16777216.f;}

 void render(float* L,float* R,int n,float bpm){
  static const int spb[6]={2,3,4,6,8,12};
  static const float wr[8]={.5f,1,2,3,4,6,8,12};
  static const float ratios[10]={.25f,.5f,1,1.5f,2,3,3.5f,5,7,11.31f};
  static const float scale[8]={0,1,4,5,7,8,10,12};
  static const float vw[5][3]={{800,1150,2900},{400,1700,2600},{270,2300,3000},{450,800,2830},{325,700,2530}};
  const int rate=spb[(int)std::lround(p[11]*5)], seed=(int)std::lround(p[14]*9)*101+7;
  const double inc=bpm/60.0/sr;
  const int echoLen=std::min((int)dl[0].size()-1,(int)(sr*60/bpm*.75f));
  for(int i=0;i<n;++i){
   const long long s=(long long)std::floor(beats*rate+1e-6); stepPos=(float)(beats*rate-s);
   const int k=(int)(s%16);
   const float r1=rnd(seed,k),r2=rnd(seed+1,k),r3=rnd(seed+2,k);
   const float c1=rnd(seed+3,(int)s),c2=rnd(seed+4,(int)s);
   if(s!=step){ step=s;
    const int range=(int)std::lround(p[13]*16);
    const int deg=range>0?(int)(r1*(range+1)):0;
    target=note+scale[deg%8]+12*(deg/8);
    if(c1<p[15]*.5f) target+=c2<.5f?12.f:-12.f;
    env=1; }
   const float gl=p[5]*p[5]*.12f; pitch+=(target-pitch)*(gl>0?1-std::exp(-1/(gl*sr+1)):1);
   const float bt=.008f+p[1]*p[1]*.25f; env*=std::exp(-1/(bt*sr));
   const bool open=gateOn && stepPos<.15f+p[12]*.85f;
   amp+=((open?1.f:0.f)-amp)*(1-std::exp(-1/((open?.002f:.008f)*sr)));
   wob=(float)std::sin(6.283185307*(beats*wr[(int)std::lround(p[10]*7)]+r2*.5));
   const float w=wob*p[9];
   const float bend=(p[0]-.5f)*2*36;            // >0 rising bubble, <0 falling zap
   const float semis=pitch-bend*env;
   const float f=std::min(440*std::pow(2.f,(semis-69)/12),sr*.2f);
   mph+=f*ratios[(int)std::lround(p[3]*9)]/sr; mph-=std::floor(mph);
   const float fm=p[2]*p[2]*7*(.35f+.65f*env+.3f*w)*(1+p[15]*(c2-.5f)*1.5f);
   ph+=f/sr; ph-=std::floor(ph);
   float x=std::sin(6.2831853f*ph+fm*std::sin(6.2831853f*mph));
   x=std::sin(x*(1.5708f+p[4]*7*(1+.3f*w)));
   float cut=80*std::pow(2.f,p[6]*7.5f+w*2+env*1.5f+(r3-.5f)*p[15]*3);
   cut=std::min(std::max(cut,40.f),sr*.42f);
   lp.run(x,std::tan(3.14159265f*cut/sr),1.8f-p[7]*1.72f);
   float y=lp.lp*(1-p[7]*.35f);
   float vpos=r3*4+w*2+(1-env)*p[8]*2; vpos-=4*std::floor(vpos/4);
   const int v0=std::min(3,(int)vpos); const float vf=vpos-v0; float voc=0;
   for(int j=0;j<3;++j){ const float fc=vw[v0][j]*(1-vf)+vw[v0+1][j]*vf;
    form[j].run(x,std::tan(3.14159265f*std::min(fc,sr*.42f)/sr),.12f); voc+=form[j].bp*.12f*(j==0?1.f:.7f); }
   y=(y*(1-p[8])+voc*p[8]*1.6f)*amp*vel;
   const float g=1+p[18]*7; y=std::tanh(y*g)/std::tanh(g)*.7f;
   const float hy=y-dcx+.995f*dcy; dcx=y; dcy=hy; y=hy;
   const int rd=(dw-echoLen+(int)dl[0].size())%(int)dl[0].size();
   const float e0=dl[0][rd],e1=dl[1][rd];
   dl[0][dw]=y*p[16]+e1*p[16]*.6f; dl[1][dw]=e0*.75f; dw=(dw+1)%(int)dl[0].size();
   float rv[2]={0,0};
   for(int c=0;c<4;++c){ const float o=cm[c][cw[c]]; damp[c]=o*.65f+damp[c]*.35f;
    cm[c][cw[c]]=y*.25f+damp[c]*(.7f+p[17]*.22f); cw[c]=(cw[c]+1)%(int)cm[c].size(); rv[c&1]+=o; }
   const float out=p[19]*p[19]*1.7f;
   L[i]=std::tanh((y+e0+rv[0]*p[17]*.8f)*out); R[i]=std::tanh((y+e1+rv[1]*p[17]*.8f)*out);
   level=std::max(std::fabs(y),level*.9995f);
   beats+=inc;
  }
 }
 void load(int n){ for(int j=0;j<19;++j) p[j]=(P[n].v[j]-'0')/9.f; }
};
}
