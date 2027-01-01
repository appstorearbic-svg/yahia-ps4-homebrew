#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
#include <sstream>
#include <iostream>
#include <string>
#include <vector>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "graphics.h"
#include "font8x8_basic.h"
#include "telegram_image.h"
std::stringstream debugLogStream;
#include <orbis/Sysmodule.h>
static FILE* g_boot=0;
static void trace(const char* s){if(!g_boot){mkdir("/data/GTXMOD",0777);g_boot=fopen("/data/GTXMOD/menu-boot.log","w");}if(g_boot){fprintf(g_boot,"%s\n",s);fflush(g_boot);}}
#define APP_VERSION "01.02"
#define SCREEN_W 1920
#define SCREEN_H 1080
#define VER_MAX 57
#define VER_MIN 39
#define VER_COUNT (VER_MAX-VER_MIN+1)
#define ASSET_DIR "/app0/assets/menus"
#define DATA_DIR "/app0/assets/data"
#define PLUGIN_DIR "/data/GoldHEN/plugins"
#define INI_PATH "/data/GoldHEN/plugins.ini"
static const char *REG_ID[2]={"CUSA00419","CUSA00411"};
static const char *REG_NAME[2]={"USA","EUROPE"};
struct Entry{int ver;int reg;std::string file;std::string menu;};
static std::vector<Entry> g_entries;
static std::vector<std::string> g_menus;
static int g_screen=0,g_verIdx=0,g_reg=0,g_menuIdx=0,g_detailSel=0;
static bool g_resultOk=false;
static std::string g_resultDetail;
static bool g_deleteMode=false;
static int g_selVer=VER_MAX;
static int g_cellIdx=0;
struct VCell{int x,y,ver,kind;};
static std::vector<VCell> g_cells;
static bool readFile(const std::string&p,std::string&out,size_t max){FILE*f=fopen(p.c_str(),"rb");if(!f)return false;out.clear();char b[8192];bool ok=true;for(;;){size_t n=fread(b,1,sizeof(b),f);if(n){if(out.size()+n>max){ok=false;break;}out.append(b,n);}if(n<sizeof(b)){if(ferror(f))ok=false;break;}}fclose(f);return ok;}
static std::string trimLine(std::string s){while(!s.empty()&&(s[s.size()-1]=='\r'||s[s.size()-1]==' '||s[s.size()-1]=='\t'))s.erase(s.size()-1);size_t p=s.find_first_not_of(" \t");if(p==std::string::npos)return std::string();return s.substr(p);}
static bool atomicWrite(const std::string&path,const std::string&data){std::string tmp=path+".gtxmenu.tmp";unlink(tmp.c_str());int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);if(fd<0)return false;size_t off=0;bool ok=true;while(off<data.size()){ssize_t n=write(fd,data.data()+off,data.size()-off);if(n<0&&errno==EINTR)continue;if(n<=0){ok=false;break;}off+=(size_t)n;}if(ok)if(fsync(fd)<0)ok=false;if(close(fd)<0)ok=false;if(ok)if(rename(tmp.c_str(),path.c_str())<0)ok=false;if(!ok)unlink(tmp.c_str());return ok;}
static bool mkdirs(const std::string&path){if(path.empty()||path.size()>1024||path.find("..")!=std::string::npos)return false;std::string p;for(size_t i=0;i<path.size();++i){p.push_back(path[i]);if(path[i]=='/'&&p.size()>1){if(mkdir(p.c_str(),0777)<0&&errno!=EEXIST)return false;}}if(mkdir(p.c_str(),0777)<0&&errno!=EEXIST)return false;return true;}
static bool copyFile(const std::string&src,const std::string&dst){FILE*in=fopen(src.c_str(),"rb");if(!in)return false;std::string tmp=dst+".gtxmenu-copy.tmp";unlink(tmp.c_str());FILE*out=fopen(tmp.c_str(),"wb");if(!out){fclose(in);return false;}char b[64*1024];bool ok=true;for(;;){size_t n=fread(b,1,sizeof(b),in);if(n&&fwrite(b,1,n,out)!=n){ok=false;break;}if(n<sizeof(b)){if(ferror(in))ok=false;break;}}if(ok)if(fflush(out)!=0)ok=false;if(ok)if(fsync(fileno(out))<0)ok=false;if(fclose(in)!=0)ok=false;if(fclose(out)!=0)ok=false;if(ok)if(rename(tmp.c_str(),dst.c_str())<0)ok=false;if(!ok)unlink(tmp.c_str());return ok;}
static std::string decName(std::string n){size_t p;while((p=n.find("%20"))!=std::string::npos)n.replace(p,3," ");return n;}
static bool safeFileName(const std::string&n){if(n.empty()||n.size()>120||n.find("..")!=std::string::npos||n[0]=='/')return false;for(size_t i=0;i<n.size();++i){char c=n[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'||c=='/'||c=='%'))return false;}return true;}
static void loadManifest(){g_entries.clear();std::string raw;if(!readFile(std::string(ASSET_DIR)+"/manifest.txt",raw,256*1024))return;size_t p=0;
while(p<=raw.size()){size_t e=raw.find('\n',p);std::string ln=trimLine(raw.substr(p,e==std::string::npos?std::string::npos:e-p));if(e==std::string::npos)p=raw.size()+1;else p=e+1;
if(ln.empty()||ln[0]=='#')continue;size_t s1=ln.find('|');if(s1==std::string::npos)continue;size_t s2=ln.find('|',s1+1);if(s2==std::string::npos)continue;
std::string vs=trimLine(ln.substr(0,s1)),rs=trimLine(ln.substr(s1+1,s2-s1-1)),fs=trimLine(ln.substr(s2+1));
size_t s3=fs.find('|');std::string ms;if(s3!=std::string::npos){ms=trimLine(fs.substr(s3+1));fs=trimLine(fs.substr(0,s3));}
if(vs.size()<3||vs[0]!='1'||vs[1]!='.')continue;bool dg=true;for(size_t i=2;i<vs.size();++i)if(vs[i]<'0'||vs[i]>'9')dg=false;if(!dg)continue;
int ver=atoi(vs.c_str()+2);if(ver<VER_MIN||ver>VER_MAX)continue;int reg=-1;for(int i=0;i<2;++i)if(rs==REG_ID[i])reg=i;if(reg<0||!safeFileName(fs))continue;
if(ms.empty()){std::string b=fs;size_t sl=b.rfind('/');if(sl!=std::string::npos)b=b.substr(sl+1);size_t dt=b.rfind('.');if(dt!=std::string::npos)b=b.substr(0,dt);ms=b;}
bool rep=false;for(size_t i=0;i<g_entries.size();++i)if(g_entries[i].ver==ver&&g_entries[i].reg==reg&&g_entries[i].menu==ms){g_entries[i].file=fs;rep=true;}
if(!rep){Entry en;en.ver=ver;en.reg=reg;en.file=fs;en.menu=ms;g_entries.push_back(en);}}}
static void rebuildMenus(int v){g_menus.clear();for(size_t i=0;i<g_entries.size();++i){const Entry&e=g_entries[i];if(e.ver!=v)continue;bool dup=false;for(size_t j=0;j<g_menus.size();++j)if(g_menus[j]==e.menu)dup=true;if(!dup)g_menus.push_back(e.menu);}}
static const Entry* entryFor(int v,const std::string&m,int r){for(size_t i=0;i<g_entries.size();++i){const Entry&e=g_entries[i];if(e.ver==v&&e.reg==r&&e.menu==m)return &e;}return NULL;}
static bool verReady(int v){for(size_t i=0;i<g_entries.size();++i)if(g_entries[i].ver==v)return true;return false;}
static bool copyTree(const std::string&src,const std::string&dst){DIR*d=opendir(src.c_str());if(!d)return false;struct dirent*e;bool ok=true;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=src+"/"+n,t=dst+"/"+decName(n);struct stat st;
if(stat(s.c_str(),&st)!=0){ok=false;continue;}
if(S_ISDIR(st.st_mode)){if(!mkdirs(t)||!copyTree(s,t))ok=false;}else if(!copyFile(s,t))ok=false;}
closedir(d);return ok;}
static bool removeTree(const std::string&path){DIR*d=opendir(path.c_str());if(!d)return false;struct dirent*e;bool ok=true;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=path+"/"+n;struct stat st;
if(stat(s.c_str(),&st)!=0){ok=false;continue;}
if(S_ISDIR(st.st_mode)){if(!removeTree(s))ok=false;}else if(unlink(s.c_str())<0)ok=false;}
closedir(d);return ok&&rmdir(path.c_str())==0;}
static void installData(int ver,int reg,std::string&info){char vb[16];snprintf(vb,sizeof(vb),"1.%d",ver);std::string base=std::string(DATA_DIR)+"/"+vb+"/"+REG_ID[reg];DIR*d=opendir(base.c_str());if(!d)return;struct dirent*e;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=base+"/"+n;struct stat st;
if(stat(s.c_str(),&st)!=0||!S_ISDIR(st.st_mode))continue;std::string t="/data/"+decName(n);
if(mkdirs(t)&&copyTree(s,t))info+="\nDATA: "+t+" (COPIED)";else info+="\nDATA: "+t+" (FAILED)";}
closedir(d);}
static bool installMenu(int ver,int reg,std::string&detail){
const Entry*en=g_menuIdx<(int)g_menus.size()?entryFor(ver,g_menus[g_menuIdx],reg):NULL;
if(!en){detail="NO MENU FILE FOR THIS VERSION/REGION IN THIS BUILD.";return false;}
std::string rel=decName(en->file),base=rel;size_t sl=base.rfind('/');if(sl!=std::string::npos)base=base.substr(sl+1);
std::string src=std::string(ASSET_DIR)+"/"+en->file,dst=std::string(PLUGIN_DIR)+"/"+base;
const std::string pluginLine=dst,section=std::string("[")+REG_ID[reg]+"]";
if(!mkdirs(PLUGIN_DIR)){detail="CANNOT CREATE /data/GoldHEN/plugins\n"+std::string(strerror(errno));return false;}
if(!copyFile(src,dst)){detail="COPY FAILED:\n"+src+"\n-> "+dst+"\n"+strerror(errno);return false;}
std::string dataInfo;installData(ver,reg,dataInfo);
std::string raw;if(!readFile(INI_PATH,raw,4*1024*1024))raw.clear();
const std::string oldRaw=raw;const std::string nl=raw.find("\r\n")!=std::string::npos?"\r\n":"\n";
std::vector<std::string> lines;size_t p=0;
while(p<=raw.size()){size_t e=raw.find('\n',p);lines.push_back(trimLine(raw.substr(p,e==std::string::npos?std::string::npos:e-p)));if(e==std::string::npos)break;p=e+1;}
size_t sectionAt=lines.size(),sectionEnd=lines.size();
for(size_t i=0;i<lines.size();++i){if(lines[i]==section){sectionAt=i;sectionEnd=lines.size();for(size_t j=i+1;j<lines.size();++j)if(!lines[j].empty()&&lines[j][0]=='['){sectionEnd=j;break;}break;}}
bool hasLine=false;
if(sectionAt<lines.size())for(size_t i=sectionAt+1;i<sectionEnd;++i)if(lines[i]==pluginLine){hasLine=true;break;}
const char*iniStatus;
if(sectionAt==lines.size()){if(!raw.empty()&&raw[raw.size()-1]!='\n')raw+=nl;if(!raw.empty())raw+=nl;raw+=section+nl+pluginLine+nl;iniStatus="SECTION CREATED + LINE ADDED";}
else if(!hasLine){size_t at=sectionAt+1;while(at<sectionEnd&&lines[at].empty())++at;lines.insert(lines.begin()+at,pluginLine);raw.clear();for(size_t i=0;i<lines.size();++i){raw+=lines[i];raw+=nl;}iniStatus="LINE ADDED UNDER SECTION";}
else iniStatus="LINE ALREADY PRESENT (NO DUPLICATE)";
if(raw!=oldRaw){if(!oldRaw.empty())copyFile(INI_PATH,std::string(INI_PATH)+".bak");
if(!atomicWrite(INI_PATH,raw)){detail="PRX COPIED OK, BUT plugins.ini UPDATE FAILED:\n"+std::string(INI_PATH)+"\n"+strerror(errno);return false;}}
detail=std::string("MENU: ")+g_menus[g_menuIdx]+"\nPRX: "+dst+dataInfo+"\nINI: "+INI_PATH+"\n"+section+": "+iniStatus;return true;}
static bool deleteMenu(int ver,int reg,std::string&detail){
const Entry*en=g_menuIdx<(int)g_menus.size()?entryFor(ver,g_menus[g_menuIdx],reg):NULL;
if(!en){detail="NO MENU FILE FOUND.";return false;}
std::string rel=decName(en->file),base=rel;size_t sl=base.rfind('/');if(sl!=std::string::npos)base=base.substr(sl+1);
std::string dst=std::string(PLUGIN_DIR)+"/"+base;
const std::string pluginLine=dst,section=std::string("[")+REG_ID[reg]+"]";
detail="";bool any=false;struct stat st;
if(stat(dst.c_str(),&st)==0){if(unlink(dst.c_str())==0){detail+="PRX: "+dst+" (REMOVED)";any=true;}else detail+="PRX: "+dst+" (FAILED)";}
else detail+="PRX: "+dst+" (NOT FOUND)";
char vb[16];snprintf(vb,sizeof(vb),"1.%d",ver);std::string abase=std::string(DATA_DIR)+"/"+vb+"/"+REG_ID[reg];
DIR*d=opendir(abase.c_str());
if(d){struct dirent*e;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s2=abase+"/"+n;struct stat st2;
if(stat(s2.c_str(),&st2)!=0||!S_ISDIR(st2.st_mode))continue;std::string t="/data/"+decName(n);
if(removeTree(t)){detail+="\nDATA: "+t+" (REMOVED)";any=true;}else detail+="\nDATA: "+t+" (NOT FOUND)";}
closedir(d);}
std::string raw;if(!readFile(INI_PATH,raw,4*1024*1024))raw.clear();
const std::string oldRaw=raw;const std::string nl=raw.find("\r\n")!=std::string::npos?"\r\n":"\n";
std::vector<std::string> lines;size_t p=0;
while(p<=raw.size()){size_t e=raw.find('\n',p);lines.push_back(trimLine(raw.substr(p,e==std::string::npos?std::string::npos:e-p)));if(e==std::string::npos)break;p=e+1;}
size_t sectionAt=lines.size(),sectionEnd=lines.size();
for(size_t i=0;i<lines.size();++i){if(lines[i]==section){sectionAt=i;sectionEnd=lines.size();for(size_t j=i+1;j<lines.size();++j)if(!lines[j].empty()&&lines[j][0]=='['){sectionEnd=j;break;}break;}}
bool lineRemoved=false;
if(sectionAt<lines.size()){size_t at=sectionAt+1;while(at<sectionEnd){if(lines[at]==pluginLine){lines.erase(lines.begin()+at);sectionEnd--;lineRemoved=true;}else at++;}}
if(lineRemoved){raw.clear();for(size_t i=0;i<lines.size();++i){raw+=lines[i];raw+=nl;}
if(!oldRaw.empty())copyFile(INI_PATH,std::string(INI_PATH)+".bak");
if(!atomicWrite(INI_PATH,raw))detail+="\nINI: UPDATE FAILED";else detail+="\nINI: "+section+" LINE REMOVED";}
else detail+="\nINI: "+section+" LINE NOT FOUND";
if(!any){detail="NO MENU INSTALLED FOR THIS SELECTION.";return false;}
return true;}
static Scene2D*g_scene;
enum Screen{SCR_VERSIONS=0,SCR_MENU,SCR_REGION,SCR_DETAIL,SCR_RESULT,SCR_TELE};
static Color C_BG={10,14,22},C_PANEL={22,30,46},C_PANEL2={16,22,34},C_SEL={36,52,82},C_GREEN={34,197,94},C_DIM={110,124,146},C_WHITE={238,242,247},C_AMBER={245,158,11},C_RED={239,68,68},C_BORDER={52,68,100};
static void rect(int x,int y,int w,int h,const Color&c){if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>SCREEN_W)w=SCREEN_W-x;if(y+h>SCREEN_H)h=SCREEN_H-y;if(w>0&&h>0)g_scene->DrawRectangle(x,y,w,h,c);}
static void frameRect(int x,int y,int w,int h,int t,const Color&c){rect(x,y,w,t,c);rect(x,y+h-t,w,t,c);rect(x,y,t,h,c);rect(x+w-t,y,t,h,c);}
static void text(const char*s,int x,int y,int sc,const Color&c){for(;*s;++s,x+=8*sc){unsigned char ch=(unsigned char)*s;if(ch<32||ch>126)continue;const char*g=font8x8_basic[ch];for(int r=0;r<8;++r)for(int b=0;b<8;++b)if(g[r]&(1<<b))rect(x+b*sc,y+r*sc,sc,sc,c);}}
static void textC(const char*s,int cx,int y,int sc,const Color&c){text(s,cx-(int)strlen(s)*4*sc,y,sc,c);}
static void sq(int x,int y,int s,const Color&c){rect(x,y,s,2,c);rect(x,y+s-2,s,2,c);rect(x,y,2,s,c);rect(x+s-2,y,2,s,c);}
static void beachHint(int cx,int y,int sc,const Color&c){const char*m=" + <--      L1 + ";int ss=6*sc,tw=ss*2+(int)strlen(m)*8*sc,x=cx-tw/2;sq(x,y+sc,ss,c);text(m,x+ss,y,sc,c);sq(x+ss+(int)strlen(m)*8*sc,y+sc,ss,c);}
static void raiHint(int cx,int y,int sc,const Color&c){const char*m=" + L1";int ss=6*sc,tw=ss+(int)strlen(m)*8*sc,x=cx-tw/2;sq(x,y+sc,ss,c);text(m,x+ss,y,sc,c);}
static void beachHint57(int cx,int y,int sc,const Color&c){const char*m=" + <---";int ss=6*sc,tw=ss+(int)strlen(m)*8*sc,x=cx-tw/2;sq(x,y+sc,ss,c);text(m,x+ss,y,sc,c);}
static void button(int x,int y,int w,int h,const char*label,int sc,bool sel,bool ready){Color bg=sel?C_SEL:(ready?C_PANEL:C_PANEL2);Color br=sel?C_AMBER:C_BORDER;Color fg=ready?(sel?C_WHITE:C_GREEN):C_DIM;
if(g_deleteMode){br=C_RED;if(ready&&sel)fg=C_WHITE;else if(ready)fg=C_RED;else fg=C_DIM;}
rect(x,y,w,h,bg);frameRect(x,y,w,h,sel?4:2,br);textC(label,x+w/2,y+h/2-4*sc,sc,fg);}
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
for(int q=0;q<18;++q)rect(x+UX[q]*rx/100,y+UY[q]*ry/100,3,2,c);}}
for(int i=0;i<120;++i){int x=(rnd(i,2200)+2200-(f*3)%2200)%2200-140,y=(rnd(i+500,1200)+f*(16+rnd(i+900,10)))%1200-60;
rect(x,y,2,14+rnd(i+300,10),y<SH?Color{70,92,98}:Color{50,70,76});}
for(int s=0;s<2;++s){int ox=s?1852:68,d=s?-1:1;
for(int k=0;k<5;++k){int rise=95+k*30,sw=((f/8+k)%5)-2;
for(int t=0;t<10;++t){int px=ox+d*(14+k*7)*t/2+sw*t/10,py=SCREEN_H-8-rise*t/10+t*t/6,lw=16-t;
rect(px-lw,py,lw,3,Color{26,58,34});rect(px+2,py,lw,3,Color{18,42,26});rect(px,py-3,2,6,Color{22,50,30});}}}
for(int r=0;r<6;++r){int w=150-r*18;rect(20+r*9,1006+r*11,w,12,r<2?Color{46,66,30}:Color{15,21,15});}
for(int r=0;r<5;++r){int w=124-r*16;rect(1548+r*8,928+r*10,w,11,r==0?Color{34,44,40}:Color{22,30,32});}
for(int r=0;r<5;++r){int w=132-r*18;rect(880+r*9,996+r*11,w,12,r==0?Color{30,40,34}:Color{16,23,24});}
for(int i=0;i<8;++i)if((f+i*13)%44<22)rect(1560+rnd(i+200,90),930+rnd(i+260,26),3,3,Color{150,170,90});}
static void header(const char*sub){bgScene();rect(0,0,SCREEN_W,6,g_deleteMode?C_RED:C_GREEN);textC(g_deleteMode?"DELETE MODE":"GTXMOD MENU",SCREEN_W/2,40,6,g_deleteMode?C_RED:C_GREEN);textC(sub,SCREEN_W/2,116,3,C_WHITE);char vb[32];snprintf(vb,sizeof(vb),"v%s",APP_VERSION);text(vb,SCREEN_W-(int)strlen(vb)*16-30,24,2,C_DIM);}
static void footer(const char*s){textC(s,SCREEN_W/2,1020,2,C_DIM);}
static const char* dispVer(int v){static char b[16];if(v==45)return "1.00";if(v==44)return "1.05";snprintf(b,sizeof(b),"1.%d",v);return b;}
static void buildCells(){g_cells.clear();int bw=300,bh=104,gx=40,gy=26,x0=(SCREEN_W-(5*bw+4*gx))/2,y0=250;auto add=[&](int col,int row,int ver,int kind){VCell c;c.x=x0+col*(bw+gx);c.y=y0+row*(bh+gy);c.ver=ver;c.kind=kind;g_cells.push_back(c);};int seq[]={57,56,55,54,53,52,51,50,49,48,47,46,45,44};for(int i=0;i<14;++i)add(i%5,i/5,seq[i],0);if(!g_deleteMode){add(2,3,-1,1);add(4,3,0,2);}if(g_cellIdx>=(int)g_cells.size())g_cellIdx=0;}
static int iabs(int x){return x<0?-x:x;}
static void moveCell(int dx,int dy){if(g_cells.empty())return;int bx=g_cells[g_cellIdx].x,by=g_cells[g_cellIdx].y;int best=-1,bestScore=1000000000;for(int i=0;i<(int)g_cells.size();++i){if(i==g_cellIdx)continue;int ddx=g_cells[i].x-bx,ddy=g_cells[i].y-by;if(dx>0&&ddx<=0)continue;if(dx<0&&ddx>=0)continue;if(dy>0&&ddy<=0)continue;if(dy<0&&ddy>=0)continue;int score=(dx?iabs(ddy)*1000+iabs(ddx):iabs(ddx)*1000+iabs(ddy));if(score<bestScore){bestScore=score;best=i;}}if(best>=0)g_cellIdx=best;}
static void drawVersions(){buildCells();header(g_deleteMode?"SELECT VERSION TO DELETE":"GTA V MOD MENU INSTALLER - GOLDHEN");int ready=0;for(size_t i=0;i<g_cells.size();++i)if(g_cells[i].kind==0&&verReady(g_cells[i].ver))++ready;char line[96];snprintf(line,sizeof(line),"SELECT GAME VERSION   (READY: %d/%d)",ready,14);textC(line,SCREEN_W/2,180,3,C_WHITE);const int bw=300,bh=104;for(int i=0;i<(int)g_cells.size();++i){VCell&c=g_cells[i];bool sel=(i==g_cellIdx);if(c.kind==0){char lb[16];snprintf(lb,sizeof(lb),"%s",dispVer(c.ver));button(c.x,c.y,bw,bh,lb,4,sel,verReady(c.ver));}else if(c.kind==1){rect(c.x,c.y,bw,bh,sel?C_SEL:Color{12,28,48});frameRect(c.x,c.y,bw,bh,sel?4:2,sel?C_AMBER:Color{33,150,243});textC("TELEGRAM",c.x+bw/2,c.y+bh/2-16,4,Color{33,150,243});}else{rect(c.x,c.y,bw,bh,sel?C_SEL:C_PANEL2);frameRect(c.x,c.y,bw,bh,sel?4:2,sel?C_AMBER:C_RED);textC("DELETE",c.x+bw/2,c.y+bh/2-16,4,sel?C_WHITE:C_RED);}}footer(g_deleteMode?"DPAD: MOVE    X: DELETE    O: EXIT DELETE":"DPAD: MOVE    X: SELECT");}
static void drawMenu(){int ver=g_selVer;char t[64];snprintf(t,sizeof(t),"%s %s - SELECT MOD MENU",g_deleteMode?"DELETE":"VERSION",dispVer(ver));header(t);
int n=(int)g_menus.size();
for(int i=0;i<n;++i){int x=(SCREEN_W-760)/2,y=300+i*180;bool rdy=entryFor(ver,g_menus[i],0)!=NULL||entryFor(ver,g_menus[i],1)!=NULL;
button(x,y,760,140,g_menus[i].c_str(),5,i==g_menuIdx,rdy);}
footer("UP/DOWN: MOVE    X: SELECT    O: BACK");}
static void drawRegion(){int ver=g_selVer;const char*mn=g_menuIdx<(int)g_menus.size()?g_menus[g_menuIdx].c_str():"";char t[64];snprintf(t,sizeof(t),"%s %s %s",g_deleteMode?"DELETE":"VERSION",dispVer(ver),mn);header(t);if(ver==45||ver==44){int i=(ver==45?0:1);int x=(SCREEN_W-760)/2,y=400;bool rdy=entryFor(ver,g_menus[g_menuIdx],i)!=NULL;char lb[64];snprintf(lb,sizeof(lb),"%s - %s",REG_ID[i],REG_NAME[i]);button(x,y,760,150,lb,4,true,rdy);textC(rdy?(g_deleteMode?"INSTALLED":"MENU READY"):"NOT INSTALLED",x+380,y+108,2,rdy?C_GREEN:C_DIM);}else{for(int i=0;i<2;++i){int x=(SCREEN_W-760)/2,y=340+i*190;bool rdy=entryFor(ver,g_menus[g_menuIdx],i)!=NULL;char lb[64];snprintf(lb,sizeof(lb),"%s - %s",REG_ID[i],REG_NAME[i]);button(x,y,760,150,lb,4,i==g_reg,rdy);textC(rdy?(g_deleteMode?"INSTALLED":"MENU READY"):"NOT INSTALLED",x+380,y+108,2,rdy?C_GREEN:C_DIM);}}footer("UP/DOWN: MOVE    X: SELECT    O: BACK");}
static void drawDetail(){int ver=g_selVer;const Entry*en=entryFor(ver,g_menus[g_menuIdx],g_reg);const char*f=en?en->file.c_str():NULL;char t[80];snprintf(t,sizeof(t),"%s %s %s - %s",g_deleteMode?"DELETE":"VERSION",dispVer(ver),g_menus[g_menuIdx].c_str(),REG_NAME[g_reg]);header(t);
int px=(SCREEN_W-1240)/2,py=260;rect(px,py,1240,400,C_PANEL);frameRect(px,py,1240,400,2,g_deleteMode?C_RED:C_BORDER);
if(!g_deleteMode){textC("TO OPEN THE MENU, PRESS",SCREEN_W/2,py+80,3,C_WHITE);if(g_menuIdx<(int)g_menus.size()&&g_menus[g_menuIdx]=="RaiDougie"){raiHint(SCREEN_W/2,py+160,5,C_GREEN);}else if(g_menuIdx<(int)g_menus.size()&&g_menus[g_menuIdx]=="Beach"){(ver==57?beachHint57:beachHint)(SCREEN_W/2,py+160,5,C_GREEN);}else{const char*hint=(g_menuIdx<(int)g_menus.size()&&(g_menus[g_menuIdx].find("Oxagon")!=std::string::npos||g_menus[g_menuIdx].find("Scorpion")!=std::string::npos))?"X + <--   OR   X + LEFT":"R1 + <--   OR   R1 + LEFT";textC(hint,SCREEN_W/2,py+160,5,C_GREEN);}}
else{textC("THIS WILL REMOVE THE MENU FROM YOUR PS4",SCREEN_W/2,py+80,3,C_WHITE);textC("ARE YOU SURE?",SCREEN_W/2,py+160,5,C_RED);}
textC(f?(g_deleteMode?"MENU FOUND - PRESS DELETE":"MENU FILE READY - PRESS INSTALL"):"NO MENU FOUND",SCREEN_W/2,py+300,2,f?C_DIM:C_RED);
button(SCREEN_W/2-330,740,300,110,g_deleteMode?"DELETE":"INSTALL",4,g_detailSel==0,f!=NULL);
button(SCREEN_W/2+30,740,300,110,"BACK",4,g_detailSel==1,true);
footer("LEFT/RIGHT: MOVE    X: SELECT    O: BACK");}
static void drawTelegram(){rect(0,0,SCREEN_W,SCREEN_H,C_BG);g_scene->DrawRGBA(TELEGRAM_PIXELS,TELEGRAM_W,TELEGRAM_H,0,0,SCREEN_W,SCREEN_H);textC("TELEGRAM",SCREEN_W/2,40,6,Color{33,150,243});footer("O: BACK");}
static void drawResult(){header(g_deleteMode?"DELETE RESULT":"INSTALL RESULT");textC(g_resultOk?(g_deleteMode?"DELETE COMPLETE":"INSTALL COMPLETE"):(g_deleteMode?"DELETE FAILED":"INSTALL FAILED"),SCREEN_W/2,300,5,g_resultOk?C_GREEN:C_RED);
int y=430;size_t p=0;
while(p<=g_resultDetail.size()){size_t e=g_resultDetail.find('\n',p);std::string ln=g_resultDetail.substr(p,e==std::string::npos?std::string::npos:e-p);
if(!ln.empty())textC(ln.c_str(),SCREEN_W/2,y,3,C_WHITE);y+=48;if(e==std::string::npos)break;p=e+1;}
footer("X / O: BACK");}
static void doInstall(){rect(0,0,SCREEN_W,SCREEN_H,C_BG);textC(g_deleteMode?"DELETING...":"INSTALLING...",SCREEN_W/2,500,5,g_deleteMode?C_RED:C_AMBER);
g_scene->SubmitFlip(900000);g_scene->FrameWait(900000);g_scene->FrameBufferSwap();
g_resultOk=g_deleteMode?deleteMenu(g_selVer,g_reg,g_resultDetail):installMenu(g_selVer,g_reg,g_resultDetail);g_screen=SCR_RESULT;}
static int g_hold[4]={0,0,0,0};
static bool dirEvent(unsigned cur,unsigned prev,unsigned mask,int i){if(cur&mask){if(!(prev&mask)){g_hold[i]=0;return true;}++g_hold[i];return g_hold[i]>25&&(g_hold[i]%8)==0;}g_hold[i]=0;return false;}
static void handleInput(unsigned cur,unsigned prev){unsigned pressed=cur&~prev;
bool up=dirEvent(cur,prev,ORBIS_PAD_BUTTON_UP,0),dn=dirEvent(cur,prev,ORBIS_PAD_BUTTON_DOWN,1),lf=dirEvent(cur,prev,ORBIS_PAD_BUTTON_LEFT,2),rt=dirEvent(cur,prev,ORBIS_PAD_BUTTON_RIGHT,3);
bool ok=pressed&ORBIS_PAD_BUTTON_CROSS,back=pressed&ORBIS_PAD_BUTTON_CIRCLE;
int n=(int)g_menus.size();
switch(g_screen){
case SCR_VERSIONS:{buildCells();if(lf)moveCell(-1,0);if(rt)moveCell(1,0);if(up)moveCell(0,-1);if(dn)moveCell(0,1);if(ok&&!g_cells.empty()){VCell&c=g_cells[g_cellIdx];if(c.kind==2){g_deleteMode=true;buildCells();g_cellIdx=0;}else if(c.kind==1){g_screen=SCR_TELE;}else{g_selVer=c.ver;rebuildMenus(g_selVer);g_menuIdx=0;g_reg=(g_selVer==44?1:0);g_screen=SCR_MENU;}}if(back&&g_deleteMode){g_deleteMode=false;buildCells();g_cellIdx=0;}break;}
case SCR_MENU:
if(n>0){if(up)g_menuIdx=(g_menuIdx+n-1)%n;if(dn)g_menuIdx=(g_menuIdx+1)%n;}
if(ok&&n>0){g_reg=(g_selVer==44?1:0);g_screen=SCR_REGION;}
if(back){g_screen=g_deleteMode?SCR_VERSIONS:SCR_VERSIONS;if(g_deleteMode)g_deleteMode=false;}break;
case SCR_REGION:
if(g_selVer!=45&&g_selVer!=44){if(up||dn)g_reg^=1;}
if(ok){g_detailSel=0;g_screen=SCR_DETAIL;}
if(back)g_screen=SCR_MENU;break;
case SCR_DETAIL:
if(lf||rt)g_detailSel^=1;
if(ok){if(g_detailSel==0)doInstall();else g_screen=SCR_REGION;}
if(back)g_screen=SCR_REGION;break;
default:if(ok||back){g_screen=SCR_VERSIONS;if(g_deleteMode)g_deleteMode=false;}break;}}
int main(){setvbuf(stdout,NULL,_IONBF,0);loadManifest();
trace("main entered");sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_VIDEO_OUT);sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);trace("modules loaded");g_scene=new Scene2D(SCREEN_W,SCREEN_H,4);
if(!g_scene->Init(0xC000000,2)){trace("video init FAILED");return 1;}
g_scene->SetActiveFrameBuffer(0);trace("video ok");if(scePadInit()!=0){trace("pad init failed");return 4;}trace("pad ok");
OrbisUserServiceInitializeParams up;up.priority=ORBIS_KERNEL_PRIO_FIFO_LOWEST;
sceUserServiceInitialize(&up);int userId=0;sceUserServiceGetInitialUser(&userId);
int pad=scePadOpen(userId,0,0,NULL);trace("user ok");if(pad<0){trace("pad open failed");return 7;}trace("pad opened");int frameID=0;unsigned prev=0;
for(;;){OrbisPadData pd;memset(&pd,0,sizeof(pd));unsigned cur=0;
if(pad>=0&&scePadReadState(pad,&pd)==0)cur=pd.buttons;
handleInput(cur,prev);
switch(g_screen){case SCR_VERSIONS:drawVersions();break;case SCR_MENU:drawMenu();break;case SCR_REGION:drawRegion();break;case SCR_DETAIL:drawDetail();break;case SCR_TELE:drawTelegram();break;default:drawResult();break;}
g_scene->SubmitFlip(frameID);g_scene->FrameWait(frameID);g_scene->FrameBufferSwap();++frameID;prev=cur;}
return 0;}
