// Screen analysis + decisions. Coordinates assume the game view scaled to 1760x912.
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "tpl.h"
#define W 1760
#define H 912
typedef unsigned char u8;
static const u8* px(const u8*f,int x,int y){return f+((size_t)y*W+x)*4;}   // B,G,R,A

static float match(const u8*f,const unsigned char t[][5],int n,int y0,int&bx){
  int best=1<<30;
  for(int dy=-2;dy<=2;dy+=2) for(int x=525;x<=1245;x++){
    int s=0;
    for(int i=0;i<n&&s<best;i++){const u8*p=px(f,x+t[i][0]-13,y0+dy+t[i][1]);
      s+=abs(p[0]-t[i][2])+abs(p[1]-t[i][3])+abs(p[2]-t[i][4]);}
    if(s<best){best=s;bx=x;}
  }
  return best/(3.0f*n);
}
// rod: 1 Oppressor, 2 Black Fairy
static bool playerBar(const u8*f,int rod,float&c,float&w){
  int lo=rod==1?525:537, hi=rod==1?1244:1228; static u8 col[W];
  for(int x=lo;x<=hi;x++){
    if(rod==1){int n=0;for(int y=762;y<=780;y+=3){const u8*p=px(f,x,y);n+=p[0]>=60&&p[0]<=190&&p[0]-p[2]>=14&&p[0]-p[2]<=60;}col[x]=n>=5;}
    else{ // Black Fairy box has a thin light outline along its top and bottom
      auto G=[&](int y){return (int)px(f,x,y)[1];};
      auto mx=[&](int y){int a=G(y),b=G(y+1),c=G(y+2);return a>b?(a>c?a:c):(b>c?b:c);};
      auto mn=[&](int y){int a=G(y),b=G(y+1),c=G(y+2);return a<b?(a<c?a:c):(b<c?b:c);};
      bool white=false;for(int y=766;y<=792;y+=3){const u8*p=px(f,x,y);white|=p[0]>215&&p[1]>215&&p[2]>215;}
      col[x]=white||(mx(759)-mn(756)>40||mx(793)-mn(796)>25);}
  }
  int bs=0,be=-1,s=-1,e=-200,a=-1;
  for(int x=lo;x<=hi+1;x++){ bool on=x<=hi&&col[x];
    if(on){ if(a<0)a=x; continue; }
    if(a>=0&&x-a>=14){ if(s<0||a-e>(rod==1?80:60))s=a; e=x-1; if(e-s>be-bs){bs=s;be=e;} }   // ignore thin fret posts
    a=-1; }
  if(be-bs<80)return false;
  c=(bs+be)/2.0f; w=be-bs; return true;
}
// Oppressor landing marker: the white corner brackets around the "!"
static bool brackets(const u8*f,float&c,float&w){
  int l=-1,r=-1;
  for(int x=525;x<=1244;x++){int top=0,bot=0;
    for(int y=748;y<=808;y++){const u8*p=px(f,x,y);if(p[0]>232&&p[1]>232&&p[2]>232){if(y<772)top++;else if(y>784)bot++;}}
    if(top>=7&&bot>=7){if(l<0)l=x;r=x;}
  }
  if(l<0||r-l<18||r-l>190)return false;
  c=(l+r)/2.0f;w=r-l;return true;
}
// Black Fairy Soul Judgement: the green-capped cursor sliding over the cleaver
static bool cursor(const u8*f,float&cx){
  int n=0,sum=0;
  for(int x=560;x<1200;x++){int c=0;for(int y=425;y<470;y++){const u8*p=px(f,x,y);c+=p[1]>p[0]+20&&p[1]>=p[2]&&p[1]>95;}
    if(c>=6){n++;sum+=x;}}
  if(n<3||n>16)return false;
  cx=(float)sum/n;return true;
}
// Big near-black spiked ball (used for the second Oppressor bounce)
static bool ball(const u8*f,float&bx,float&by){
  const int GW=190,GH=176; static int I[GH+1][GW+1];
  for(int j=0;j<GH;j++){int row=0;for(int i=0;i<GW;i++){const u8*p=px(f,500+i*4,j*4);
      row+=p[0]<28&&p[1]<28&&p[2]<28; I[j+1][i+1]=I[j][i+1]+row;}}
  int best=0;
  for(int j=0;j+18<=GH;j++)for(int i=0;i+18<=GW;i++){int s=I[j+18][i+18]-I[j][i+18]-I[j+18][i]+I[j][i];
    if(s>best){best=s;bx=500+(i+9)*4;by=(j+9)*4;}}
  return best>=285;   // 88% of 18x18
}

struct Cfg{int rod=1; float parry=1.38f, shiftLead=0.045f, kd=0.16f;};
struct Out{bool hold=false,rclick=false,shift=false;};
struct Bot{ Bot(){} Bot(Cfg c):cfg(c){}
  Cfg cfg; int rod=0; double seen=-9,prevT=0,tgtStart=-1,tgtSeen=-9,parried=-9,shiftAt=-9,curT=-9,bounceAt=-9;
  float err=0,derr=0,tgtX=0,curX=0,ballY=0,ballX=0,goodW=0,fish=880,barC=880; double goodT=-9; bool pressed=false,second=false,lastHold=false;
  Out step(const u8*f,double t){
    Out o; int fx=0; const int R=cfg.rod;
    float sc=R==1?match(f,OPP_T,sizeof(OPP_T)/5,OPP_Y,fx):match(f,BF_T,sizeof(BF_T)/5,BF_Y,fx);
    if(sc<(R==1?30:34)){ rod=R;seen=t;fish=fx; }   // only trust the fish position on a real match
    if(t-seen>0.35){rod=0;tgtStart=-1;second=false;pressed=false;err=derr=0;goodW=0;goodT=-9;o.hold=lastHold=false;return o;}
    float c=0,w=0; bool bar=playerBar(f,rod,c,w);
    if(bar){ if(t-goodT>0.5||(w>goodW*0.75f&&w<goodW*1.25f)){goodW=w;goodT=t;barC=c;} else bar=false; }  // drop half-hidden readings
    float target=fish;
    if(rod==1){
      float bc,bw;
      if(brackets(f,bc,bw)&&t-parried>0.4){ if(tgtStart<0){tgtStart=t;pressed=false;} tgtX=bc;tgtSeen=t;
        if(!pressed&&(t-tgtStart>=cfg.parry)){o.rclick=true;} }
      else if(tgtStart>=0&&!pressed){ double a=t-tgtStart;
        if(a>=cfg.parry||(a>1.15&&t-tgtSeen>0.03))o.rclick=true; else if(t-tgtSeen>0.3&&a<0.6)tgtStart=-1; }
      if(o.rclick){pressed=true;parried=t;second=true;tgtStart=-1;ballY=0;bounceAt=-9;
        printf("parry 1\n");}
      if(tgtStart>=0){float m=w>0?w*0.32f:80; target=fish<tgtX-m?tgtX-m:fish>tgtX+m?tgtX+m:fish;}
      if(second&&!o.rclick){ double a=t-parried; float bx,by;
        if(a>0.35&&ball(f,bx,by)){ if(by>ballY+4&&by>430&&ballY>0){ if(by>600){o.rclick=true;second=false;printf("parry 2 (ball seen)\n");} }
            ballY=by;ballX=bx;bounceAt=t; }
        if(second&&t-bounceAt<0.4) target=ballX<600?600:ballX>1180?1180:ballX;
        if(second&&a>1.2&&t-bounceAt>0.3){o.rclick=true;second=false;printf("parry 2 (timer)\n");}
        if(a>2.5)second=false;
      }
    } else if(rod==2){
      float x;
      if(t-shiftAt>2.0&&cursor(f,x)){
        double dt=t-curT;
        if(fabsf(x-curX)<1){}
        else { if(dt>0&&dt<0.15){float v=(x-curX)/dt; float d=881-x;
          if(fabsf(v)>80&&d*v>-fabsf(v)*0.02f&&fabsf(d)<=fabsf(v)*cfg.shiftLead+4){o.shift=true;shiftAt=t;printf("soul judgement: shift\n");}}
          curX=x;curT=t; }
      }
    }
    if(bar){
      float e=target-c, dt=t-prevT;
      if(dt>0.001f&&dt<0.2f) derr=0.6f*derr+0.4f*(e-err)/dt;
      err=e; prevT=t; lastHold=e+cfg.kd*derr>0;
    }
    bool h=lastHold;
    if(t-goodT>0.25) h=fmod(t,0.1)<0.05;            // bar hidden: tap so it stays roughly put
    else { float lo=rod==1?525:537, hi=rod==1?1244:1228, half=goodW/2;
      if(target<lo+half*0.8f) h=false; else if(target>hi-half*0.8f) h=true; }
    o.hold=h; return o;
  }
};

// Auto recast: charge a cast whenever no reel is on screen.
struct Caster{
  float holdFor=0.80f, after=1.5f; double next=0, until=0; bool wasReel=false;
  void arm(double t,double delay){ next=t+delay; until=0; wasReel=false; }
  bool step(bool reel,double t){   // true = keep the mouse button down to charge
    if(reel){wasReel=true;until=0;return false;}
    if(wasReel){wasReel=false;next=t+after;}                      // short pause after a catch
    if(until>0){ if(t<until)return true; until=0; next=t+10; return false; }  // released, wait for bite
    if(t>=next){ until=t+holdFor; return true; }
    return false;
  }
};
