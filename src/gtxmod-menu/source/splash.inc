// GTXMOD background: midnight rain lake (code-drawn scene, inspired by @pythonwsumy)
static unsigned rhash(unsigned n){n=n*1103515245u+12345u;n^=n>>13;n*=0x5bd1e995u;n^=n>>15;return n;}
static int rnd(int i,int m){return (int)(rhash((unsigned)i)%(unsigned)m);}
static Color mixC(Color a,Color b,int t,int n){if(t<0)t=0;if(t>n)t=n;Color c={(uint8_t)(a.r+(b.r-a.r)*t/n),(uint8_t)(a.g+(b.g-a.g)*t/n),(uint8_t)(a.b+(b.b-a.b)*t/n)};return c;}
static void pine(int x,int base,int h,int w,const Color&c){for(int r=0;r<h;r+=6){int ww=w*r/h;if(ww<2)ww=2;rect(x-ww/2,base-h+r,ww,6,c);}}
static void bgScene(){static int f=0;++f;const int SH=452,CX=800;
static const int UX[18]={100,94,77,50,17,-17,-50,-77,-94,-100,-94,-77,-50,-17,17,50,77,94};
static const int UY[18]={0,34,64,87,98,98,87,64,34,0,-34,-64,-87,-98,-98,-87,-64,-34};
for(int i=0;i<24;++i)rect(0,i*SH/24,SCREEN_W,SH/24+1,mixC(Color{8,15,18},Color{40,58,62},i,23));
rect(CX-170,SH-170,340,170,Color{30,47,51});rect(CX-110,SH-120,220,120,Color{34,52,56});
for(int i=0;i<70;++i){int x=i*28+rnd(i,14),h=42+rnd(i+99,72),w=24+rnd(i+7,16);pine(x,SH+2,h,w,(i&1)?Color{16,30,33}:Color{12,24,27});}
for(int i=0;i<4;++i){pine(40+i*62,SH+8,250+rnd(i+31,130),96+rnd(i+55,30),Color{7,14,16});pine(1880-i*62,SH+8,250+rnd(i+71,130),96+rnd(i+91,30),Color{7,14,16});}
rect(0,SH,SCREEN_W,6,Color{24,40,34});
for(int i=0;i<26;++i){int y=SH+6+i*(SCREEN_H-SH-6)/26;rect(0,y,SCREEN_W,(SCREEN_H-SH-6)/26+1,mixC(Color{26,44,48},Color{8,15,18},i,25));}
for(int i=0;i<36;++i){int x=i*54+rnd(i+5,20),h=(42+rnd(i+99,72))*3/5,w=24+rnd(i+7,16);for(int r=0;r<h;r+=7){int ww=w*(h-r)/h;if(ww<2)ww=2;rect(x-ww/2+((r*7+i)%7)-3,SH+6+r,ww,7,Color{10,20,23});}}
for(int k=0;k<15;++k){if((f+k*3)%19<2)continue;int wob=((f/3+k*5)%9)-4,w=22-k;if(w<4)w=4;rect(CX-11+wob,SH+12+k*12,w,5,mixC(Color{214,142,52},Color{26,44,48},k,16));}
rect(CX-52,SH-58,104,58,Color{44,30,24});rect(CX+8,SH-46,26,46,Color{26,18,14});
for(int r=0;r<7;++r){int ww=20+r*18;rect(CX-ww/2,SH-84+r*4,ww,4,Color{20,15,12});}
rect(CX+26,SH-98,10,24,Color{30,22,18});
rect(CX-22,SH-50,44,38,Color{110,74,30});rect(CX-14,SH-42,28,22,((f/9)&1)?Color{255,184,74}:Color{238,158,56});
rect(CX-1,SH-42,2,22,Color{60,40,20});rect(CX-14,SH-32,28,2,Color{60,40,20});
for(int k=0;k<3;++k){int a=(f/2+k*33)%96;rect(CX+24+((f/4+k*7)%16)-8+a/8,SH-102-a,8+k*3,7,mixC(Color{78,90,94},Color{34,52,56},a,96));}
for(int i=0;i<7;++i){int x=200+rnd(i*3+1,1520),y=SH+80+rnd(i*3+2,500),per=110+rnd(i,60),age=(f+rnd(i+40,per))%per;
for(int j=0;j<3;++j){int a=age-j*14;if(a<=0||a>=70)continue;int rx=a+a/10,ry=rx/3+2;Color c=mixC(Color{72,102,106},Color{20,34,38},a,70);
for(int p=0;p<18;++p)rect(x+UX[p]*rx/100,y+UY[p]*ry/100,3,2,c);}}
for(int i=0;i<120;++i){int x=(rnd(i,2200)+2200-(f*3)%2200)%2200-140,y=(rnd(i+500,1200)+f*(16+rnd(i+900,10)))%1200-60;
rect(x,y,2,14+rnd(i+300,10),y<SH?Color{70,92,98}:Color{50,70,76});}
for(int s=0;s<2;++s){int ox=s?1852:68,d=s?-1:1;
for(int k=0;k<5;++k){int rise=95+k*30,sw=((f/8+k)%5)-2;
for(int t=0;t<10;++t){int px=ox+d*(14+k*7)*t/2+sw*t/10,py=SCREEN_H-8-rise*t/10+t*t/6,lw=16-t;
rect(px-lw,py,lw,3,Color{26,58,34});rect(px+2,py,lw,3,Color{18,42,26});rect(px,py-3,2,6,Color{22,50,30});}}}
for(int r=0;r<6;++r){int w=150-r*18;rect(20+r*9,1006+r*11,w,12,r<2?Color{46,66,30}:Color{15,21,15});}
for(int r=0;r<5;++r){int w=124-r*16;rect(1548+r*8,928+r*10,w,11,r==0?Color{34,44,40}:Color{22,30,32});}
for(int r=0;r<5;++r){int w=132-r*18;rect(880+r*9,996+r*11,w,12,r==0?Color{30,40,34}:Color{16,23,24});}
for(int i=0;i<8;++i)if((f+i*13)%44<22)rect(1560+rnd(i+200,90),930+rnd(i+260,26),3,3,Color{150,170,90});
for(int t=0;t<27;++t){int x=SCREEN_W-t*24,y=34+t*8+t*t/9;rect(x,y,26,7,Color{46,30,20});
if((t&1)==0)for(int n=0;n<5;++n)rect(x-4+n*5,y+7+n*3,3,15-n*2,Color{14,32,22});}
for(int t=0;t<17;++t){int x=SCREEN_W-t*22,y=296+t*6;rect(x,y,24,6,Color{40,26,18});
if((t&1)==0)for(int n=0;n<4;++n)rect(x-2+n*5,y+6+n*3,3,13-n*2,Color{12,28,20});}
text("GTXMOD // RAIN LAKE",30,22,2,Color{96,118,124});}
