#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "core.h"
#include "rods.h"
static bool lmb=false,on=false,autoCast=true,fast=false,wasActive=false,timedOut=false,dirty=true;
static Bot bot; static Caster caster; static HWND ui; static double rUp=0,sUp=0,ran=0; static int casts=0,reels=0;
static float perfectHold=0.80f; static int rod=0,tab=0,scroll=0,stopSel=0,dpi=96; static bool openList=false; static char query[32]="",statusText[96]="";
static const int STOP_MIN[]={0,30,60,120,240}; static const char* STOP_TXT[]={"never","30 min","1 hour","2 hours","4 hours"};
static const int WW=320,WH=596,ROWS=7;
static int S(int v){return v*dpi/96;}
static void mouse(DWORD flag){INPUT i={0};i.type=INPUT_MOUSE;i.mi.dwFlags=flag;SendInput(1,&i,sizeof i);}
static void shiftKey(bool down){INPUT i={0};i.type=INPUT_KEYBOARD;i.ki.wScan=0x2A;i.ki.dwFlags=KEYEVENTF_SCANCODE|(down?0:KEYEVENTF_KEYUP);SendInput(1,&i,sizeof i);}
static void hold(bool h){if(h!=lmb){mouse(h?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP);lmb=h;}}
static double now(){LARGE_INTEGER c,f;QueryPerformanceCounter(&c);QueryPerformanceFrequency(&f);return (double)c.QuadPart/f.QuadPart;}
static void setStatus(const char*s){if(strcmp(statusText,s)){strncpy(statusText,s,95);dirty=true;}}
static int engine(const char*n){return !strcmp(n,"Oppressor")?1:!strcmp(n,"Black Fairy")?2:0;}
static void reset(){hold(false); Cfg c=bot.cfg; bot=Bot(c); wasActive=false; dirty=true;}
static void apply(){bot.cfg.rod=tab?0:engine(RODS[rod]);reset();}
static void pick(int i){rod=i;openList=false;apply();}
static void toggle(){on=!on;if(on){ran=0;timedOut=false;HWND w=FindWindowA(NULL,"Roblox");if(w)SetForegroundWindow(w);}reset();}
static void timing(int d){if(bot.cfg.rod==1)bot.cfg.parry+=d*0.03f;else bot.cfg.shiftLead-=d*0.01f;dirty=true;}
// ---- search ----
static bool hit(const char*name){if(!query[0])return true;
  for(const char*p=name;*p;p++){int i=0;while(query[i]&&p[i]&&tolower((unsigned char)p[i])==tolower((unsigned char)query[i]))i++;if(!query[i])return true;}return false;}
static int filtered(int*out){int n=0;for(int i=MINI_COUNT;i<ROD_COUNT;i++)if(hit(RODS[i]))out[n++]=i;return n;}
// ---- drawing ----
static struct Hit{RECT r;int id;} hits[40]; static int nhits=0; static HFONT fSmall,fBig,fTitle; static HICON icon;
static RECT box(int x,int y,int w,int h){RECT r={S(x),S(y),S(x+w),S(y+h)};return r;}
static void fill(HDC d,RECT r,COLORREF c){HBRUSH b=CreateSolidBrush(c);FillRect(d,&r,b);DeleteObject(b);}
static void text(HDC d,const char*s,RECT r,COLORREF c,HFONT f,UINT fmt=DT_LEFT){SelectObject(d,f);SetTextColor(d,c);DrawTextA(d,s,-1,&r,fmt|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);}
static void button(HDC d,int id,int x,int y,int w,int h,const char*s,bool lit){
  RECT r=box(x,y,w,h);HBRUSH b=CreateSolidBrush(lit?RGB(30,110,190):RGB(18,20,34));HPEN p=CreatePen(PS_SOLID,1,lit?RGB(110,220,255):RGB(55,65,100));
  HGDIOBJ ob=SelectObject(d,b),op=SelectObject(d,p);RoundRect(d,r.left,r.top,r.right,r.bottom,S(10),S(10));
  SelectObject(d,ob);SelectObject(d,op);DeleteObject(b);DeleteObject(p);
  text(d,s,r,RGB(235,240,255),fSmall,DT_CENTER);hits[nhits].r=r;hits[nhits++].id=id;}
static void stepper(HDC d,int y,int id,const char*label){text(d,label,box(16,y,190,24),RGB(190,200,230),fSmall);
  button(d,id,212,y,42,24,"-",false);button(d,id+1,262,y,42,24,"+",false);}
static void paint(HDC d,double t){
  nhits=0;char b[96];fill(d,box(0,0,WW,WH),RGB(0,0,0));SetBkMode(d,TRANSPARENT);
  unsigned seed=7;for(int i=0;i<140;i++){seed=seed*1103515245+12345;int x=(seed>>8)%WW;seed=seed*1103515245+12345;int y=(seed>>8)%WH;
    int v=90+(int)((i*37+(int)(t*3))%9)*18;int sz=i%17==0?3:i%5==0?2:1;RECT s={S(x),S(y),S(x)+sz,S(y)+sz};fill(d,s,RGB(v,v,v+20>255?255:v+20));}
  DrawIconEx(d,S(14),S(10),icon,S(40),S(40),0,NULL,DI_NORMAL);
  text(d,"FISCH MACRO",box(62,10,240,40),RGB(110,220,255),fTitle);
  int sec=(int)ran;sprintf(b,"%02d:%02d:%02d",sec/3600,sec/60%60,sec%60);
  text(d,b,box(0,52,WW,40),on?RGB(255,255,255):RGB(110,115,140),fBig,DT_CENTER);
  sprintf(b,"casts %d    reels %d",casts,reels);text(d,b,box(0,92,WW,18),RGB(140,150,185),fSmall,DT_CENTER);
  text(d,statusText,box(8,112,304,20),RGB(255,200,110),fSmall,DT_CENTER);
  button(d,1,16,136,288,34,on?"PAUSE  (F6)":"START  (F6)",on);
  button(d,2,16,178,140,26,"Perfect (timed)",!fast);button(d,3,164,178,140,26,"Fast cast",fast);
  sprintf(b,fast?"Cast hold 0.20 s (fast)":"Cast hold %.2f s",perfectHold);stepper(d,210,4,b);
  if(bot.cfg.rod==1)sprintf(b,"Parry after %.2f s",bot.cfg.parry);else if(bot.cfg.rod==2)sprintf(b,"Shift lead %.0f ms",bot.cfg.shiftLead*1000);else strcpy(b,"Cast only: you reel");
  stepper(d,238,6,b);sprintf(b,"Bar damping %.2f",bot.cfg.kd);stepper(d,266,8,b);
  button(d,10,16,296,140,24,autoCast?"Auto cast: on":"Auto cast: off",autoCast);
  sprintf(b,"Stop: %s",STOP_TXT[stopSel]);button(d,11,164,296,140,24,b,stopSel!=0);
  button(d,12,16,330,140,26,"Mechanical Rods",tab==0);button(d,13,164,330,140,26,"Normal Rods",tab==1);
  if(!tab){   // Mechanical rods: drop-down picker
    sprintf(b,"Rod: %s   %s",RODS[rod],openList?"\xab":"\xbb");button(d,14,16,362,288,28,b,true);
    if(openList)for(int i=0;i<MINI_COUNT;i++){sprintf(b,"%s%s",RODS[i],engine(RODS[i])?" *":"");button(d,100+i,16+(i/7)*146,394+(i%7)*23,142,21,b,i==rod);}
    text(d,openList?"* has auto reel":engine(RODS[rod])?"Auto cast and auto reel":"Cast only: you reel this one",box(16,556,288,18),RGB(140,150,185),fSmall,DT_CENTER);
  }else{      // Normal rods: one mode, the list is just for reference
    fill(d,box(16,362,288,24),RGB(28,30,48));
    if(query[0])sprintf(b,"%s_",query);else strcpy(b,"Type to search rods...");text(d,b,box(24,362,272,24),query[0]?RGB(255,255,255):RGB(120,125,160),fSmall);
    static int list[512];int n=filtered(list);if(scroll>n-ROWS)scroll=n-ROWS;if(scroll<0)scroll=0;
    for(int i=0;i<ROWS&&scroll+i<n;i++)text(d,RODS[list[scroll+i]],box(24,390+i*22,272,22),RGB(190,200,230),fSmall);
    if(!n)text(d,"No rod matches",box(16,390,288,22),RGB(140,150,185),fSmall,DT_CENTER);
    text(d,"All normal rods: auto cast, you reel",box(16,556,288,18),RGB(140,150,185),fSmall,DT_CENTER);
  }
  text(d,"F6 start   F7 quit   F2/F3 timing",box(0,576,WW,18),RGB(110,115,140),fSmall,DT_CENTER);
}
static void click(int id){
  if(id>=100){pick(id-100);return;}
  if(id==1)toggle(); if(id==2)fast=false; if(id==3)fast=true;
  if(id==4&&perfectHold>0.2f)perfectHold-=0.05f; if(id==5&&perfectHold<2.0f)perfectHold+=0.05f;
  if(id==6)timing(-1); if(id==7)timing(1);
  if(id==8){bot.cfg.kd=bot.cfg.kd>0.03f?bot.cfg.kd-0.02f:0.02f;} if(id==9)bot.cfg.kd+=0.02f;
  if(id==10){autoCast=!autoCast;reset();} if(id==11)stopSel=(stopSel+1)%5;
  if(id==12){if(tab){tab=0;apply();openList=true;}else openList=!openList;}
  if(id==13&&!tab){tab=1;scroll=0;openList=false;apply();}
  if(id==14)openList=!openList;
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){
  if(m==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);HDC mem=CreateCompatibleDC(dc);HBITMAP bm=CreateCompatibleBitmap(dc,S(WW),S(WH));
    HGDIOBJ old=SelectObject(mem,bm);paint(mem,now());BitBlt(dc,0,0,S(WW),S(WH),mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bm);DeleteDC(mem);EndPaint(h,&ps);return 0;}
  if(m==WM_ERASEBKGND)return 1;
  if(m==WM_LBUTTONDOWN){POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};for(int i=0;i<nhits;i++)if(PtInRect(&hits[i].r,p)){click(hits[i].id);break;}
    InvalidateRect(h,NULL,FALSE);return 0;}
  if(m==WM_MOUSEWHEEL){scroll+=(short)HIWORD(wp)>0?-3:3;InvalidateRect(h,NULL,FALSE);return 0;}
  if(m==WM_CHAR&&tab){int l=(int)strlen(query);if(wp==8&&l)query[l-1]=0;else if(wp==27)query[0]=0;else if(wp>=32&&wp<127&&l<30){query[l]=(char)wp;query[l+1]=0;}
    scroll=0;InvalidateRect(h,NULL,FALSE);return 0;}
  if(m==WM_NCLBUTTONDOWN||(m==WM_ACTIVATE&&LOWORD(wp)))hold(false);
  if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
  return DefWindowProcA(h,m,wp,lp);
}
// ---- settings, kept in a .ini next to the exe ----
static void iniPath(char*p){DWORD n=GetModuleFileNameA(NULL,p,MAX_PATH);char*d=strrchr(p,'.');if(n&&d&&!strchr(d,'\\'))strcpy(d,".ini");else strcat(p,".ini");}
static float getF(const char*key,float def,float lo,float hi,const char*ini){char d[32],b[32];sprintf(d,"%.3f",def);
  GetPrivateProfileStringA("settings",key,d,b,sizeof b,ini);float v=(float)atof(b);return v>=lo&&v<=hi?v:def;}
static void putF(const char*key,float v,const char*ini){char b[32];sprintf(b,"%.3f",v);WritePrivateProfileStringA("settings",key,b,ini);}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
  SetProcessDPIAware(); timeBeginPeriod(1);
  HDC screen=GetDC(NULL), mem=CreateCompatibleDC(screen); dpi=GetDeviceCaps(screen,LOGPIXELSX);
  char ini[MAX_PATH+8],name[64];iniPath(ini);
  GetPrivateProfileStringA("settings","rodName","Oppressor",name,sizeof name,ini);
  int found=-1,opp=0;for(int i=0;i<ROD_COUNT;i++){if(!strcmp(RODS[i],name))found=i;if(!strcmp(RODS[i],"Oppressor"))opp=i;}
  rod=found<0||found>=MINI_COUNT?opp:found;
  tab=getF("normalMode",0,0,1,ini)>0.5f;bot.cfg.rod=tab?0:engine(RODS[rod]);
  bot.cfg.parry=getF("parry",bot.cfg.parry,0.2f,4,ini);
  bot.cfg.shiftLead=getF("shiftLead",bot.cfg.shiftLead,-0.5f,0.5f,ini);
  bot.cfg.kd=getF("damping",bot.cfg.kd,0.02f,2,ini);
  perfectHold=getF("castHold",perfectHold,0.15f,2.05f,ini);
  fast=getF("fastCast",0,0,1,ini)>0.5f;autoCast=getF("autoRecast",1,0,1,ini)>0.5f;stopSel=(int)getF("autoStop",0,0,4,ini);
  fSmall=CreateFontA(-S(13),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,"Segoe UI");
  fTitle=CreateFontA(-S(22),0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,"Segoe UI");
  fBig=CreateFontA(-S(34),0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,"Consolas");
  icon=LoadIconA(inst,MAKEINTRESOURCEA(1));
  WNDCLASSA wc={0}; wc.lpfnWndProc=proc; wc.hInstance=inst; wc.lpszClassName="FischMacroUI"; wc.hIcon=icon;
  wc.hCursor=LoadCursor(NULL,IDC_ARROW); RegisterClassA(&wc);
  RECT r={0,0,S(WW),S(WH)}; DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX; AdjustWindowRect(&r,style,FALSE);
  ui=CreateWindowExA(WS_EX_TOPMOST,"FischMacroUI","Fisch macro",style,0,S(30),r.right-r.left,r.bottom-r.top,NULL,NULL,inst,NULL);
  ShowWindow(ui,SW_SHOW);
  BITMAPINFO bi={0}; bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth=W; bi.bmiHeader.biHeight=-H;
  bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32;
  void*bits=NULL; HBITMAP bmp=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&bits,NULL,0); SelectObject(mem,bmp);
  SetStretchBltMode(mem,HALFTONE); SetBrushOrgEx(mem,0,0,NULL);
  double shown=0,last=now(),reelAt=-9; bool wasCasting=false; MSG msg={0};
  for(;;){
    while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){ if(msg.message==WM_QUIT)goto done; TranslateMessage(&msg);DispatchMessageA(&msg); }
    if(GetAsyncKeyState(VK_F6)&1)toggle();
    if(GetAsyncKeyState(VK_F7)&1)break;
    if(GetAsyncKeyState(VK_F2)&1)timing(-1);
    if(GetAsyncKeyState(VK_F3)&1)timing(1);
    double t=now(); if(on)ran+=t-last; last=t;
    if(on&&STOP_MIN[stopSel]&&ran>=STOP_MIN[stopSel]*60.0){on=false;timedOut=true;reset();}
    if(dirty||t-shown>0.25){shown=t;dirty=false;InvalidateRect(ui,NULL,FALSE);}
    if(rUp&&t>rUp){mouse(MOUSEEVENTF_RIGHTUP);rUp=0;}
    if(sUp&&t>sUp){shiftKey(false);sUp=0;}
    HWND w=FindWindowA(NULL,"Roblox");
    if(!on||!w||GetForegroundWindow()!=w){hold(false); wasActive=false; wasCasting=false;
      setStatus(!on?(timedOut?"Auto-stop time reached":"Paused. Press Start or F6."):!w?"Roblox isn't open.":"Click the Roblox window.");
      Sleep(20);continue;}
    RECT rc;GetClientRect(w,&rc);POINT o={0,0};ClientToScreen(w,&o);
    int cw=rc.right,ch=rc.bottom; if(cw<400||ch<300){Sleep(50);continue;}
    Out a; bool reeling=false;
    if(bot.cfg.rod){
      const int x0=480,x1=1290,y1=850;
      StretchBlt(mem,x0,0,x1-x0,y1,screen,o.x+x0*cw/W,o.y,(x1-x0)*cw/W,y1*ch/H,SRCCOPY); GdiFlush();
      a=bot.step((const u8*)bits,t); reeling=bot.rod!=0;
    }
    if(!wasActive){wasActive=true;caster.arm(t,0.3);}
    // Rods without auto reel: hold off casting while you are clicking to reel.
    if(!bot.cfg.rod&&!lmb&&(GetAsyncKeyState(VK_LBUTTON)&0x8000))caster.arm(t,4.0);
    caster.holdFor=fast?0.20f:perfectHold; caster.after=fast?0.8f:1.5f;
    bool casting=autoCast&&caster.step(reeling,t);
    hold(reeling?a.hold:casting);                     // the reel and its minigame always win over casting
    if(a.rclick){mouse(MOUSEEVENTF_RIGHTDOWN);rUp=t+0.05;}
    if(a.shift){shiftKey(true);sUp=t+0.05;}
    if(casting&&!wasCasting)casts++;
    wasCasting=casting;
    if(reeling){if(t-reelAt>2.0)reels++;reelAt=t;}
    setStatus(reeling?"Reeling: following the fish":casting?"Casting":"Waiting for a bite");
    Sleep(4);
  }
done:
  hold(false); if(rUp)mouse(MOUSEEVENTF_RIGHTUP); if(sUp)shiftKey(false);
  WritePrivateProfileStringA("settings","rodName",RODS[rod],ini); putF("normalMode",(float)tab,ini);
  putF("parry",bot.cfg.parry,ini); putF("shiftLead",bot.cfg.shiftLead,ini); putF("damping",bot.cfg.kd,ini);
  putF("castHold",perfectHold,ini); putF("fastCast",fast,ini); putF("autoRecast",autoCast,ini); putF("autoStop",(float)stopSel,ini);
  return 0;
}
