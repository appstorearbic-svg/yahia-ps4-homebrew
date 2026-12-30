// GTXMOD intro: logo drawn stroke-by-stroke by code (X/O to skip)
struct LogoSeg{int x1,y1,x2,y2;};
static const LogoSeg L_G[]={{6,0,1,0},{1,0,0,1},{0,1,0,9},{0,9,1,10},{1,10,5,10},{5,10,6,9},{6,9,6,5},{6,5,3,5}};
static const LogoSeg L_T[]={{0,0,6,0},{3,0,3,10}};
static const LogoSeg L_X[]={{0,0,6,10},{6,0,0,10}};
static const LogoSeg L_M[]={{0,10,0,0},{0,0,3,4},{3,4,6,0},{6,0,6,10}};
static const LogoSeg L_O[]={{1,0,5,0},{5,0,6,1},{6,1,6,9},{6,9,5,10},{5,10,1,10},{1,10,0,9},{0,9,0,1},{0,1,1,0}};
static const LogoSeg L_D[]={{0,0,0,10},{0,0,4,0},{4,0,6,2},{6,2,6,8},{6,8,4,10},{4,10,0,10}};
static const LogoSeg*L_GS[6]={L_G,L_T,L_X,L_M,L_O,L_D};
static const int L_N[6]={8,2,2,4,8,6};
static Color mixC(Color a,Color b,int t,int n){if(t<0)t=0;if(t>n)t=n;Color c={(uint8_t)(a.r+(b.r-a.r)*t/n),(uint8_t)(a.g+(b.g-a.g)*t/n),(uint8_t)(a.b+(b.b-a.b)*t/n)};return c;}
static int sLen(const LogoSeg&s){int dx=s.x2-s.x1,dy=s.y2-s.y1;if(dx<0)dx=-dx;if(dy<0)dy=-dy;int n=(dx>dy?dx:dy)*22/10;return n<1?1:n;}
static void sDraw(const LogoSeg&s,int ox,int oy,int pct,const Color&gl,const Color&co){int n=sLen(s),lim=n*pct/100;
for(int i=0;i<=lim;++i){int x=ox+s.x1*22+(s.x2-s.x1)*22*i/n,y=oy+s.y1*22+(s.y2-s.y1)*22*i/n;
if((i&1)==0){rect(x-10,y-10,20,20,gl);}rect(x-5,y-5,11,11,co);
if(pct<100&&i==lim){rect(x-8,y-8,16,16,C_AMBER);}}}
static void intro(int pad){const int LW=132,GP=44,TW=6*LW+5*GP,X0=(SCREEN_W-TW)/2,Y0=330,DR=150,HO=55,FA=18;
int total=0;for(int l=0;l<6;++l)for(int s=0;s<L_N[l];++s)total+=sLen(L_GS[l][s]);int fid=1000;
for(int f=0;f<DR+HO+FA;++f){OrbisPadData pd;memset(&pd,0,sizeof(pd));
if(pad>=0&&scePadReadState(pad,&pd)==0&&(pd.buttons&(ORBIS_PAD_BUTTON_CROSS|ORBIS_PAD_BUTTON_CIRCLE)))break;
rect(0,0,SCREEN_W,SCREEN_H,C_BG);for(int y=0;y<SCREEN_H;y+=6)rect(0,y,SCREEN_W,1,C_PANEL2);
int t=f-DR-HO;Color co=mixC(C_GREEN,C_BG,t,FA),gl=mixC(Color{12,60,34},C_BG,t,FA),wh=mixC(C_WHITE,C_BG,t,FA),dm=mixC(C_DIM,C_BG,t,FA);
int budget=f>=DR?total:total*f/DR,used=0;
for(int l=0;l<6;++l){int ox=X0+l*(LW+GP);for(int s=0;s<L_N[l];++s){int n=sLen(L_GS[l][s]),rem=budget-used,pct=rem>=n?100:(rem<=0?0:rem*100/n);
if(pct>0){sDraw(L_GS[l][s],ox,Y0,pct,gl,co);}used+=n;}}
if(f>=DR){int sw=TW*(f-DR<20?f-DR:20)/20;rect(X0,584,sw,4,co);frameRect(0,0,SCREEN_W,SCREEN_H,6,co);
textC("PS4 MOD MENU",SCREEN_W/2,640,4,wh);textC("GTA V MODS STORE",SCREEN_W/2,706,2,dm);}
rect(X0,780,TW,14,C_PANEL);rect(X0,780,TW*f/(DR+HO+FA),14,co);textC("X: SKIP",SCREEN_W/2,980,2,C_DIM);
g_scene->SubmitFlip(fid);g_scene->FrameWait(fid);g_scene->FrameBufferSwap();++fid;}}
