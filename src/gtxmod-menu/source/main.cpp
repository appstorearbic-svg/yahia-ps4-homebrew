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
#define PLUGIN_DIR "/data/GoldHEN/plugins"
#define INI_PATH "/data/GoldHEN/plugins.ini"
static const char *REG_ID[2]={"CUSA00419","CUSA00411"};
static const char *REG_NAME[2]={"USA","EUROPE"};
struct Entry{int ver;int reg;std::string file;};
static std::vector<Entry> g_entries;
static const char *entryFile(int v,int r){for(size_t i=0;i<g_entries.size();++i)if(g_entries[i].ver==v&&g_entries[i].reg==r)return g_entries[i].file.c_str();return NULL;}
static bool verReady(int v){return entryFile(v,0)||entryFile(v,1);}
static bool readFile(const std::string&p,std::string&out,size_t max){FILE*f=fopen(p.c_str(),"rb");if(!f)return false;out.clear();char b[8192];bool ok=true;for(;;){size_t n=fread(b,1,sizeof(b),f);if(n){if(out.size()+n>max){ok=false;break;}out.append(b,n);}if(n<sizeof(b)){if(ferror(f))ok=false;break;}}fclose(f);return ok;}
static std::string trimLine(std::string s){while(!s.empty()&&(s[s.size()-1]=='\r'||s[s.size()-1]==' '||s[s.size()-1]=='\t'))s.erase(s.size()-1);size_t p=s.find_first_not_of(" \t");return p==std::string::npos?std::string():s.substr(p);}
static bool atomicWrite(const std::string&path,const std::string&data){std::string tmp=path+".gtxmenu.tmp";unlink(tmp.c_str());int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);if(fd<0)return false;size_t off=0;bool ok=true;while(off<data.size()){ssize_t n=write(fd,data.data()+off,data.size()-off);if(n<0&&errno==EINTR)continue;if(n<=0){ok=false;break;}off+=(size_t)n;}if(ok&&fsync(fd)<0)ok=false;if(close(fd)<0)ok=false;if(ok&&rename(tmp.c_str(),path.c_str())<0)ok=false;if(!ok)unlink(tmp.c_str());return ok;}
static bool mkdirs(const std::string&path){if(path.empty()||path.size()>1024||path.find("..")!=std::string::npos)return false;std::string p;for(size_t i=0;i<path.size();++i){p.push_back(path[i]);if(path[i]=='/'&&p.size()>1){if(mkdir(p.c_str(),0777)<0&&errno!=EEXIST)return false;}}if(mkdir(p.c_str(),0777)<0&&errno!=EEXIST)return false;return true;}
static bool copyFile(const std::string&src,const std::string&dst){FILE*in=fopen(src.c_str(),"rb");if(!in)return false;std::string tmp=dst+".gtxmenu-copy.tmp";unlink(tmp.c_str());FILE*out=fopen(tmp.c_str(),"wb");if(!out){fclose(in);return false;}char b[64*1024];bool ok=true;for(;;){size_t n=fread(b,1,sizeof(b),in);if(n&&fwrite(b,1,n,out)!=n){ok=false;break;}if(n<sizeof(b)){if(ferror(in))ok=false;break;}}if(ok&&fflush(out)!=0)ok=false;if(ok&&fsync(fileno(out))<0)ok=false;if(fclose(in)!=0)ok=false;if(fclose(out)!=0)ok=false;if(ok&&rename(tmp.c_str(),dst.c_str())<0)ok=false;if(!ok)unlink(tmp.c_str());return ok;}
static bool safeFileName(const std::string&n){if(n.empty()||n.size()>120||n.find("..")!=std::string::npos)return false;for(size_t i=0;i<n.size();++i){char c=n[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;}return true;}
static void loadManifest(){g_entries.clear();std::string raw;if(!readFile(std::string(ASSET_DIR)+"/manifest.txt",raw,256*1024))return;size_t p=0;
while(p<=raw.size()){size_t e=raw.find('\n',p);std::string ln=trimLine(raw.substr(p,e==std::string::npos?std::string::npos:e-p));if(e==std::string::npos)p=raw.size()+1;else p=e+1;
if(ln.empty()||ln[0]=='#')continue;size_t s1=ln.find('|');if(s1==std::string::npos)continue;size_t s2=ln.find('|',s1+1);if(s2==std::string::npos)continue;
std::string vs=trimLine(ln.substr(0,s1)),rs=trimLine(ln.substr(s1+1,s2-s1-1)),fs=trimLine(ln.substr(s2+1));
if(vs.size()<3||vs[0]!='1'||vs[1]!='.')continue;bool dg=true;for(size_t i=2;i<vs.size();++i)if(vs[i]<'0'||vs[i]>'9')dg=false;if(!dg)continue;
int ver=atoi(vs.c_str()+2);if(ver<VER_MIN||ver>VER_MAX)continue;int reg=-1;for(int i=0;i<2;++i)if(rs==REG_ID[i])reg=i;if(reg<0||!safeFileName(fs))continue;
bool rep=false;for(size_t i=0;i<g_entries.size();++i)if(g_entries[i].ver==ver&&g_entries[i].reg==reg){g_entries[i].file=fs;rep=true;}
if(!rep){Entry en;en.ver=ver;en.reg=reg;en.file=fs;g_entries.push_back(en);}}}
static bool copyTree(const std::string&src,const std::string&dst){DIR*d=opendir(src.c_str());if(!d)return false;struct dirent*e;bool ok=true;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=src+"/"+n,t=dst+"/"+n;struct stat st;
if(stat(s.c_str(),&st)!=0){ok=false;continue;}
if(S_ISDIR(st.st_mode)){if(!mkdirs(t)||!copyTree(s,t))ok=false;}else if(!copyFile(s,t))ok=false;}
closedir(d);return ok;}
static void installData(std::string&info){DIR*d=opendir("/app0/assets/data");if(!d)return;struct dirent*e;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=std::string("/app0/assets/data/")+n;struct stat st;
if(stat(s.c_str(),&st)!=0||!S_ISDIR(st.st_mode))continue;std::string t="/data/"+n;
if(mkdirs(t)&&copyTree(s,t))info+="\nDATA FOLDER: "+t+" (COPIED)";else info+="\nDATA FOLDER: "+t+" (FAILED)";}
closedir(d);}
#include "install_ext.inc"
static bool installMenu(int ver,int reg,std::string&detail){
const char*file=entryFile(ver,reg);
if(!file){detail="NO MENU FILE FOR THIS VERSION/REGION IN THIS BUILD.\nSEND THE PRX FILE AND REBUILD THE APP.";return false;}
std::string src=std::string(ASSET_DIR)+"/"+file,dst=std::string(PLUGIN_DIR)+"/"+file;
const std::string pluginLine=dst,section=std::string("[")+REG_ID[reg]+"]";
if(!mkdirs(PLUGIN_DIR)){detail="CANNOT CREATE /data/GoldHEN/plugins\n"+std::string(strerror(errno));return false;}
if(!copyFile(src,dst)){detail="COPY FAILED:\n"+src+"\n-> "+dst+"\n"+strerror(errno);return false;}
std::string dataInfo;installData(dataInfo);
std::string dataInfo;installData(reg,dataInfo);std::string raw;if(!readFile(INI_PATH,raw,4*1024*1024))raw.clear();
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
detail=std::string("PRX: ")+dst+dataInfo+"\nINI: "+INI_PATH+"\n"+section+": "+iniStatus;return true;}
static Scene2D*g_scene;
enum Screen{SCR_VERSIONS=0,SCR_REGION,SCR_DETAIL,SCR_RESULT};
static int g_screen=SCR_VERSIONS,g_verIdx=0,g_reg=0,g_detailSel=0;
static bool g_resultOk=false;
static std::string g_resultDetail;
static Color C_BG={10,14,22},C_PANEL={22,30,46},C_PANEL2={16,22,34},C_SEL={36,52,82},C_GREEN={34,197,94},C_DIM={110,124,146},C_WHITE={238,242,247},C_AMBER={245,158,11},C_RED={239,68,68},C_BORDER={52,68,100};
static void rect(int x,int y,int w,int h,const Color&c){if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>SCREEN_W)w=SCREEN_W-x;if(y+h>SCREEN_H)h=SCREEN_H-y;if(w>0&&h>0)g_scene->DrawRectangle(x,y,w,h,c);}
static void frameRect(int x,int y,int w,int h,int t,const Color&c){rect(x,y,w,t,c);rect(x,y+h-t,w,t,c);rect(x,y,t,h,c);rect(x+w-t,y,t,h,c);}
static void text(const char*s,int x,int y,int sc,const Color&c){for(;*s;++s,x+=8*sc){unsigned char ch=(unsigned char)*s;if(ch<32||ch>126)continue;const char*g=font8x8_basic[ch];for(int r=0;r<8;++r)for(int b=0;b<8;++b)if(g[r]&(1<<b))rect(x+b*sc,y+r*sc,sc,sc,c);}}
static void textC(const char*s,int cx,int y,int sc,const Color&c){text(s,cx-(int)strlen(s)*4*sc,y,sc,c);}
static void button(int x,int y,int w,int h,const char*label,int sc,bool sel,bool ready){rect(x,y,w,h,sel?C_SEL:(ready?C_PANEL:C_PANEL2));frameRect(x,y,w,h,sel?4:2,sel?C_AMBER:C_BORDER);textC(label,x+w/2,y+h/2-4*sc,sc,ready?(sel?C_WHITE:C_GREEN):C_DIM);}
#include "splash.inc"
static void header(const char*sub){bgScene();rect(0,0,SCREEN_W,6,C_GREEN);textC("GTXMOD MENU",SCREEN_W/2,40,6,C_GREEN);textC(sub,SCREEN_W/2,116,3,C_WHITE);char vb[32];snprintf(vb,sizeof(vb),"v%s",APP_VERSION);text(vb,SCREEN_W-(int)strlen(vb)*16-30,24,2,C_DIM);}
static void footer(const char*s){textC(s,SCREEN_W/2,1020,2,C_DIM);}
static void drawVersions(){header("GTA V MOD MENU INSTALLER - GOLDHEN");int ready=0;for(int i=0;i<VER_COUNT;++i)if(verReady(VER_MAX-i))++ready;
char line[96];snprintf(line,sizeof(line),"SELECT GAME VERSION   (READY: %d/%d)",ready,VER_COUNT);textC(line,SCREEN_W/2,180,3,C_WHITE);
const int bw=300,bh=104,gx=40,gy=26,x0=(SCREEN_W-(5*bw+4*gx))/2,y0=250;
for(int i=0;i<VER_COUNT;++i){int x=x0+(i%5)*(bw+gx),y=y0+(i/5)*(bh+gy);char lb[16];snprintf(lb,sizeof(lb),"1.%d",VER_MAX-i);button(x,y,bw,bh,lb,4,i==g_verIdx,verReady(VER_MAX-i));}
footer("DPAD: MOVE    X: SELECT");}
static void drawRegion(){int ver=VER_MAX-g_verIdx;char t[64];snprintf(t,sizeof(t),"VERSION 1.%d - SELECT REGION",ver);header(t);
for(int i=0;i<2;++i){int x=(SCREEN_W-760)/2,y=340+i*190;bool rdy=entryFile(ver,i)!=NULL;char lb[64];snprintf(lb,sizeof(lb),"%s - %s",REG_ID[i],REG_NAME[i]);
button(x,y,760,150,lb,4,i==g_reg,rdy);textC(rdy?"MENU READY":"NO MENU FILE",x+380,y+108,2,rdy?C_GREEN:C_DIM);}
footer("UP/DOWN: MOVE    X: SELECT    O: BACK");}
static void drawDetail(){int ver=VER_MAX-g_verIdx;const char*f=entryFile(ver,g_reg);char t[80];snprintf(t,sizeof(t),"GTA V 1.%d - %s",ver,REG_NAME[g_reg]);header(t);
int px=(SCREEN_W-1240)/2,py=260;rect(px,py,1240,400,C_PANEL);frameRect(px,py,1240,400,2,C_BORDER);
textC("TO OPEN THE MENU, PRESS",SCREEN_W/2,py+80,3,C_WHITE);
textC("R1 + <--   OR   R1 + LEFT",SCREEN_W/2,py+160,5,C_GREEN);
textC(f?"MENU FILE READY - PRESS INSTALL":"NO MENU FILE IN THIS BUILD",SCREEN_W/2,py+300,2,f?C_DIM:C_RED);
button(SCREEN_W/2-330,740,300,110,"INSTALL",4,g_detailSel==0,f!=NULL);
button(SCREEN_W/2+30,740,300,110,"BACK",4,g_detailSel==1,true);
footer("LEFT/RIGHT: MOVE    X: SELECT    O: BACK");}
static void drawResult(){header("INSTALL RESULT");textC(g_resultOk?"INSTALL COMPLETE":"INSTALL FAILED",SCREEN_W/2,300,5,g_resultOk?C_GREEN:C_RED);
int y=430;size_t p=0;
while(p<=g_resultDetail.size()){size_t e=g_resultDetail.find('\n',p);std::string ln=g_resultDetail.substr(p,e==std::string::npos?std::string::npos:e-p);
if(!ln.empty())textC(ln.c_str(),SCREEN_W/2,y,3,C_WHITE);y+=48;if(e==std::string::npos)break;p=e+1;}
footer("X / O: BACK TO VERSIONS");}
static void doInstall(){rect(0,0,SCREEN_W,SCREEN_H,C_BG);textC("INSTALLING...",SCREEN_W/2,500,5,C_AMBER);
g_scene->SubmitFlip(900000);g_scene->FrameWait(900000);g_scene->FrameBufferSwap();
g_resultOk=installMenu(VER_MAX-g_verIdx,g_reg,g_resultDetail);g_screen=SCR_RESULT;}
static int g_hold[4]={0,0,0,0};
static bool dirEvent(unsigned cur,unsigned prev,unsigned mask,int i){if(cur&mask){if(!(prev&mask)){g_hold[i]=0;return true;}++g_hold[i];return g_hold[i]>25&&(g_hold[i]%8)==0;}g_hold[i]=0;return false;}
static void handleInput(unsigned cur,unsigned prev){unsigned pressed=cur&~prev;
bool up=dirEvent(cur,prev,ORBIS_PAD_BUTTON_UP,0),dn=dirEvent(cur,prev,ORBIS_PAD_BUTTON_DOWN,1),lf=dirEvent(cur,prev,ORBIS_PAD_BUTTON_LEFT,2),rt=dirEvent(cur,prev,ORBIS_PAD_BUTTON_RIGHT,3);
bool ok=pressed&ORBIS_PAD_BUTTON_CROSS,back=pressed&ORBIS_PAD_BUTTON_CIRCLE;
switch(g_screen){
case SCR_VERSIONS:
if(lf)g_verIdx=(g_verIdx+VER_COUNT-1)%VER_COUNT;
if(rt)g_verIdx=(g_verIdx+1)%VER_COUNT;
if(up)g_verIdx=(g_verIdx+VER_COUNT-5)%VER_COUNT;
if(dn)g_verIdx=(g_verIdx+5)%VER_COUNT;
if(ok){g_reg=0;g_screen=SCR_REGION;}break;
case SCR_REGION:
if(up||dn)g_reg^=1;
if(ok){g_detailSel=0;g_screen=SCR_DETAIL;}
if(back)g_screen=SCR_VERSIONS;break;
case SCR_DETAIL:
if(lf||rt)g_detailSel^=1;
if(ok){if(g_detailSel==0)doInstall();else g_screen=SCR_REGION;}
if(back)g_screen=SCR_REGION;break;
default:if(ok||back)g_screen=SCR_VERSIONS;break;}}
int main(){setvbuf(stdout,NULL,_IONBF,0);loadManifest();
trace("main entered");sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_VIDEO_OUT);sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);trace("modules loaded");g_scene=new Scene2D(SCREEN_W,SCREEN_H,4);
if(!g_scene->Init(0xC000000,2)){trace("video init FAILED");return 1;}
g_scene->SetActiveFrameBuffer(0);trace("video ok");if(scePadInit()!=0){trace("pad init failed");return 4;}trace("pad ok");
OrbisUserServiceInitializeParams up;up.priority=ORBIS_KERNEL_PRIO_FIFO_LOWEST;
sceUserServiceInitialize(&up);int userId=0;sceUserServiceGetInitialUser(&userId);
int pad=scePadOpen(userId,0,0,NULL);trace("user ok");if(pad<0){trace("pad open failed");return 7;}trace("pad opened");int frameID=0;unsigned prev=0;
for(;;){OrbisPadData pd;memset(&pd,0,sizeof(pd));unsigned cur=0;
if(pad>=0&&scePadReadState(pad,&pd)==0)cur=pd.buttons;
if(frameID==0)trace("first frame");handleInput(cur,prev);
switch(g_screen){case SCR_VERSIONS:drawVersions();break;case SCR_REGION:drawRegion();break;case SCR_DETAIL:drawDetail();break;default:drawResult();break;}
g_scene->SubmitFlip(frameID);g_scene->FrameWait(frameID);g_scene->FrameBufferSwap();++frameID;prev=cur;}
return 0;}
