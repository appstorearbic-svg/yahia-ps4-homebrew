#ifndef GRAPHICS_USES_FONT
#define GRAPHICS_USES_FONT 1
#endif
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>
#include <sstream>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <algorithm>
#include <vector>
#include <string>
#include "graphics.h"
#include "png.h"
#include "http_client.hpp"
#include "mod_catalog.hpp"
#include "mod_installer.hpp"
#include "preview.hpp"

std::stringstream debugLogStream;
Scene2D::~Scene2D() {}
static const int W=1920,H=1080;
static const Color BG={4,8,18}, PANEL={10,18,31}, ROW={14,27,45};
static const Color ACTIVE={214,42,48}, RED={255,45,45}, WHITE={242,247,255};
static const Color MUTED={157,181,205}, GREEN={73,226,157}, BAD={255,105,124}, BLUE={54,157,255};
static const Color DEEP={8,14,26}, NAV={7,22,39}, GLOW={22,85,181}, GOLD={56,189,248};
struct ArabicForm { uint32_t cp, iso, fin, ini, med; bool joinNext, joinPrev; };
static const ArabicForm A[] = {
 {0x0621,0xFE80,0,0,0,0,0},{0x0622,0xFE81,0xFE82,0,0,0,1},{0x0623,0xFE83,0xFE84,0,0,0,1},{0x0625,0xFE87,0xFE88,0,0,0,1},{0x0627,0xFE8D,0xFE8E,0,0,0,1},{0x0628,0xFE8F,0xFE90,0xFE91,0xFE92,1,1},{0x0629,0xFE93,0xFE94,0,0,0,1},{0x062A,0xFE95,0xFE96,0xFE97,0xFE98,1,1},{0x062B,0xFE99,0xFE9A,0xFE9B,0xFE9C,1,1},{0x062C,0xFE9D,0xFE9E,0xFE9F,0xFEA0,1,1},{0x062D,0xFEA1,0xFEA2,0xFEA3,0xFEA4,1,1},{0x062E,0xFEA5,0xFEA6,0xFEA7,0xFEA8,1,1},{0x062F,0xFEA9,0xFEAA,0,0,0,1},{0x0630,0xFEAB,0xFEAC,0,0,0,1},{0x0631,0xFEAD,0xFEAE,0,0,0,1},{0x0632,0xFEAF,0xFEB0,0,0,0,1},{0x0633,0xFEB1,0xFEB2,0xFEB3,0xFEB4,1,1},{0x0634,0xFEB5,0xFEB6,0xFEB7,0xFEB8,1,1},{0x0635,0xFEB9,0xFEBA,0xFEBB,0xFEBC,1,1},{0x0636,0xFEBD,0xFEBE,0xFEBF,0xFEC0,1,1},{0x0637,0xFEC1,0xFEC2,0xFEC3,0xFEC4,1,1},{0x0638,0xFEC5,0xFEC6,0xFEC7,0xFEC8,1,1},{0x0639,0xFEC9,0xFECA,0xFECB,0xFECC,1,1},{0x063A,0xFECD,0xFECE,0xFECF,0xFED0,1,1},{0x0641,0xFED1,0xFED2,0xFED3,0xFED4,1,1},{0x0642,0xFED5,0xFED6,0xFED7,0xFED8,1,1},{0x0643,0xFED9,0xFEDA,0xFEDB,0xFEDC,1,1},{0x0644,0xFEDD,0xFEDE,0xFEDF,0xFEE0,1,1},{0x0645,0xFEE1,0xFEE2,0xFEE3,0xFEE4,1,1},{0x0646,0xFEE5,0xFEE6,0xFEE7,0xFEE8,1,1},{0x0647,0xFEE9,0xFEEA,0xFEEB,0xFEEC,1,1},{0x0648,0xFEED,0xFEEE,0,0,0,1},{0x0649,0xFEEF,0xFEF0,0,0,0,1},{0x064A,0xFEF1,0xFEF2,0xFEF3,0xFEF4,1,1}
};
static const ArabicForm *form(uint32_t cp){for(size_t i=0;i<sizeof(A)/sizeof(A[0]);++i)if(A[i].cp==cp)return &A[i];return 0;}
static std::vector<uint32_t> utf8(const char*s){std::vector<uint32_t>v;const unsigned char*p=(const unsigned char*)s;while(*p){uint32_t c;int n;if(*p<128){c=*p;n=1;}else if((*p&224)==192){c=*p&31;n=2;}else if((*p&240)==224){c=*p&15;n=3;}else{c=*p&7;n=4;}for(int i=1;i<n;++i)c=(c<<6)|(p[i]&63);v.push_back(c);p+=n;}return v;}
static uint32_t shaped(const std::vector<uint32_t>&v,size_t i){const ArabicForm*c=form(v[i]);if(!c)return v[i];const ArabicForm*p=i?form(v[i-1]):0,*n=i+1<v.size()?form(v[i+1]):0;bool jp=p&&p->joinNext&&c->joinPrev,jn=n&&c->joinNext&&n->joinPrev;if(jp&&jn&&c->med)return c->med;if(jp&&c->fin)return c->fin;if(jn&&c->ini)return c->ini;return c->iso;}
static FT_Face gEn=nullptr,gAr=nullptr;
static void arabic(Scene2D*s,FT_Face face,const std::string&str,int right,int base,Color fg){
    std::vector<uint32_t>raw=utf8(str.c_str()),v;
    for(size_t i=0;i<raw.size();){
        bool latin=(raw[i]<128)&&((raw[i]>='A'&&raw[i]<='Z')||(raw[i]>='a'&&raw[i]<='z')||(raw[i]>='0'&&raw[i]<='9'));
        if(latin){size_t j=i;while(j<raw.size()&&raw[j]<128&&((raw[j]>='A'&&raw[j]<='Z')||(raw[j]>='a'&&raw[j]<='z')||(raw[j]>='0'&&raw[j]<='9')))++j;for(size_t k=j;k>i;--k)v.push_back(raw[k-1]);i=j;}
        else{v.push_back(raw[i]);++i;}
    }
    int pen=right;
    for(size_t i=0;i<v.size();++i){
        uint32_t original=v[i],cp=shaped(v,i);const ArabicForm*af=form(original);
        FT_Face use=af?face:gEn;FT_UInt gi=FT_Get_Char_Index(use,cp);
        if(!gi&&af){cp=original;gi=FT_Get_Char_Index(use,cp);} if(!gi)continue;
        if(FT_Load_Glyph(use,gi,FT_LOAD_DEFAULT)||FT_Render_Glyph(use->glyph,ft_render_mode_normal))continue;
        FT_GlyphSlot g=use->glyph;pen-=g->advance.x>>6;
        for(int y=0;y<g->bitmap.rows;++y)for(int x=0;x<g->bitmap.width;++x){int dx=pen+x+g->bitmap_left,dy=base+y-g->bitmap_top;if(dx<0||dy<0||dx>=W||dy>=H)continue;uint8_t a=g->bitmap.buffer[y*g->bitmap.pitch+x];if(a){Color c={(uint8_t)(fg.r*a/255),(uint8_t)(fg.g*a/255),(uint8_t)(fg.b*a/255)};s->DrawPixel(dx,dy,c);}}
    }
}
static bool hasArabic(const std::string&s){for(size_t i=0;i<s.size();++i)if((unsigned char)s[i]>=0xD8&&(unsigned char)s[i]<=0xDF)return true;return false;}
static void smart(Scene2D*s,const std::string&str,int right,int base,Color c){if(str.empty())return;arabic(s,gAr,str,right,base,c);}
static void text(Scene2D*s,FT_Face f,const char*t,int x,int y,Color c){s->DrawText((char*)t,f,x,y,BG,c);}
static Scene2D *gScene=nullptr;static PNG *gLeft=nullptr,*gRight=nullptr,*gHero=nullptr;static PreviewImage *gWallpaper=nullptr,*gPreview=nullptr,*gDetailsPreview=nullptr,*gDeletePreview=nullptr;static int gFrame=0;static int media=0,focus=0,detailsImage=0;static std::string previewPath;
static const int searchCols=9;
struct CompletedMod { std::string id,name,image,fileName,path; std::vector<gtxcatalog::CallName> callNames; };
static std::vector<gtxcatalog::Mod> mods;static std::vector<size_t> shown;static std::vector<gtxinstall::InstalledMod> installed;static std::vector<PreviewImage*> previewCache;static std::string appMessage,listError,searchQuery,savedSearchQuery;static int screen=0,category=0,sel=0,searchCursor=0,installedSel=0,orbxChoice=0,savedCategory=0,savedSel=0,savedFocus=1;static bool searchArabic=true,searchUpper=true,codeMode=false,httpReady=false,offline=false;static uint64_t progNow=0,progTotal=0,progStartedMs=0,progSpeedBps=0,progEtaSec=0;static std::string progTitle="";static std::vector<gtxinstall::Result> installResults;static std::string installError;
static std::vector<CompletedMod> completedMods;static int completedMenuSel=0,completedSel=0,completedAction=0,completedDetailChoice=0,callNameSel=0,installedAction=0,installedListReturnScreen=6,saveChoice=0,deleteCompletedChoice=0;static bool resultIsDelete=false;static std::string pendingDownloadPath,pendingDownloadId,pendingDownloadName,pendingDownloadImage,pendingDownloadFileName;static std::vector<gtxcatalog::CallName> pendingDownloadCallNames;
static FILE *bootLog=nullptr;static int gPad=-1;static bool downloadCancelled=false;static int cancelChoice=0;static bool gPresentedThisLoop=false;static int resultReturnScreen=6;
static void trace(const char *stage){if(!bootLog){mkdir("/data/GTXMOD",0777);bootLog=fopen("/data/GTXMOD/boot.log","w");}if(bootLog){fprintf(bootLog,"%s\n",stage);fflush(bootLog);}}
static std::string crop(const std::string&s,size_t max){if(s.size()<=max)return s;size_t n=max;while(n>0&&(((unsigned char)s[n]&0xc0)==0x80))--n;return s.substr(0,n)+"…";}
static void smartWrap(Scene2D*s,const std::string&str,int right,int base,size_t maxBytes,int maxLines,int lineGap,Color c){size_t pos=0;for(int line=0;line<maxLines&&pos<str.size();++line){size_t end=std::min(pos+maxBytes,str.size());if(end<str.size()){size_t split=str.find_last_of(" /",end);if(split!=std::string::npos&&split>pos+8)end=(str[split]=='/'?split+1:split);while(end>pos&&end<str.size()&&(((unsigned char)str[end]&0xc0)==0x80))--end;if(end==pos)end=std::min(pos+maxBytes,str.size());}smart(s,str.substr(pos,end-pos),right,base+line*lineGap,c);pos=end;while(pos<str.size()&&str[pos]==' ')++pos;}}
static void box(int x,int y,int w,int h,Color fill,Color edge={0,0,0}){
    gScene->DrawRectangle(x,y,w,h,fill);
    if(edge.r||edge.g||edge.b){gScene->DrawRectangle(x,y,w,3,edge);gScene->DrawRectangle(x,y,3,h,edge);}
}
static void frame(int x,int y,int w,int h,Color c){
    gScene->DrawRectangle(x,y,w,4,c);gScene->DrawRectangle(x,y+h-4,w,4,c);
    gScene->DrawRectangle(x,y,4,h,c);gScene->DrawRectangle(x+w-4,y,4,h,c);
}
static void neon(int x,int y,int w,int h,bool active){
    Color edge=active?GOLD:Color{25,78,153};
    box(x,y,w,h,active?Color{46,42,8}:Color{7,25,58},edge);
    if(active){frame(x,y,w,h,GOLD);gScene->DrawRectangle(x+7,y+7,w-14,3,{255,220,70});}
}
static void logo(){text(gScene,gEn,"GTXMOD",800,67,WHITE);text(gScene,gEn,"PS4",1035,67,RED);}
// ===== GTXMOD PRO UI (visual only - functions untouched) =====
static const Color PCYAN={56,189,248}, PBLUE={8,123,208}, PRED={239,68,68}, PGREEN={34,197,94};
static const Color PGLOW[7]={{6,14,26},{8,20,36},{10,26,46},{12,32,56},{14,38,66},{16,44,76},{18,50,86}};
static void animatedBG(){
    if(gWallpaper&&gWallpaper->valid())gWallpaper->drawFit(gScene,0,0,W,H);
    else{
        gScene->FrameBufferFill(BG);
        int off=(gFrame*2)%120;
        for(int k=0;k<20;k++){int xx=(off+k*120)%(W+120)-60;if(xx<0||xx>W-2)continue;box(xx,0,2,H,Color{10,26,46},Color{10,26,46});}
        for(int y=120;y<H;y+=120) box(0,y,W,2,Color{10,26,46},Color{10,26,46});
        int gx=200+(gFrame*3)%(W-400), gy=200+(gFrame*2)%(H-400);
        for(int i=6;i>=0;i--){int r=20*(i+1);box(gx-r,gy-r,r*2,r*2,PGLOW[i],PGLOW[i]);}
    }
    box(0,0,W,4,PCYAN);
}
static void proHeader(){
    box(0,0,W,120,Color{10,30,58},Color{10,30,58});
    box(0,116,W,4,PCYAN);
    box(60,30,10,60,PCYAN,PCYAN); box(78,30,10,60,PBLUE,PBLUE);
    text(gScene,gEn,"GTXMOD PS4",100,55,WHITE);
    smart(gScene,"مدير مودات",1860,80,MUTED);
    text(gScene,gEn,"GTA V",1720,55,Color{100,240,180});
}
static void proCard(int x,int y,int w,int h,bool sel,const char*label,const char*sub,const Color&accent,int idx){
    box(x,y,w,h,sel?Color{16,48,92}:Color{10,25,47},sel?accent:Color{27,76,145});
    box(x,y,6,h,accent,accent);
    box(x,y,w,3,sel?accent:Color{20,50,90},sel?accent:Color{20,50,90});
    if(sel) frame(x-4,y-4,w+8,h+8,accent);
    box(x+w-90,y+(h/2)-28,56,56,sel?accent:Color{20,50,90},sel?accent:Color{27,76,145});
    char n[8];snprintf(n,sizeof(n),"%d",idx+1);
    smart(gScene,n,x+w-40,y+(h/2)+12,sel?Color{4,8,18}:WHITE);
    smart(gScene,label,x+w-120,y+(h/2)-6,sel?accent:WHITE);
    smart(gScene,sub,x+w-120,y+(h/2)+40,MUTED);
}
static void completedEntryCard(int x,int y,int w,int h,bool selected){
    const Color blue={8,123,208},red={230,35,45},edge=selected?GOLD:Color{27,76,145};
    box(x,y,w,h,selected?Color{16,48,92}:Color{10,25,47},edge);box(x,y,6,h,selected?GOLD:blue,selected?GOLD:blue);box(x,y,w,3,selected?GOLD:Color{20,50,90},selected?GOLD:Color{20,50,90});if(selected)frame(x-4,y-4,w+8,h+8,GOLD);
    box(x+w-90,y+(h/2)-28,56,56,red,selected?GOLD:Color{27,76,145});smart(gScene,"4",x+w-52,y+(h/2)+12,WHITE);
    smart(gScene,"مودات المكتملة",x+w-120,y+(h/2)-6,WHITE);
    smart(gScene,"تثبيت من الملفات المحفوظة أو إلغاء التثبيت أو الحذف النهائي",x+w-120,y+(h/2)+40,WHITE);
}
static void completedMenuCard(int x,int y,int w,int h,bool selected,const char*label,const char*sub,int index){
    const Color red=selected?Color{218,30,42}:Color{170,72,78},darkRed=selected?Color{145,14,25}:Color{125,55,60};box(x,y,w,h,red,selected?GOLD:Color{188,102,108});box(x,y,7,h,darkRed,darkRed);box(x,y,w,3,selected?GOLD:darkRed,selected?GOLD:darkRed);if(selected)frame(x-4,y-4,w+8,h+8,GOLD);
    box(x+w-90,y+(h/2)-28,56,56,darkRed,selected?GOLD:Color{188,102,108});char n[8];snprintf(n,sizeof(n),"%d",index+1);smart(gScene,n,x+w-52,y+(h/2)+12,WHITE);
    smart(gScene,label,x+w-120,y+(h/2)-6,WHITE);smart(gScene,sub,x+w-120,y+(h/2)+40,WHITE);
}
static void header(){
    gScene->DrawRectangle(0,0,W,94,DEEP);
    gScene->DrawRectangle(0,91,W,4,RED);
    logo();
    gScene->DrawRectangle(1512,39,12,12,httpReady?GREEN:RED);
    text(gScene,gEn,httpReady?"ONLINE":"OFFLINE",1540,52,httpReady?GREEN:BAD);
}
static void hero(){
    int x=36,y=118,w=1820,h=270;box(x,y,w,h,DEEP,{22,104,220});
    gScene->DrawRectangle(x+8,y+8,w-16,4,RED);
    if(gHero)gHero->Draw(gScene,1540,125);
    smart(gScene,"طوّر تجربتك في",1360,175,WHITE);
    text(gScene,gEn,"GTA V",1030,225,RED);
    smart(gScene,"مودات مختارة لجهاز PS4 المعدّل",1360,300,MUTED);
}
static void categories(){int y=410;for(size_t i=0;i<gtxcatalog::categoryCount;i++){int x=36+(int)i*203;bool active=(int)i==category;neon(x,y,190,62,active);smart(gScene,gtxcatalog::categories[i],x+170,y+40,active?WHITE:MUTED);}smart(gScene,"التصنيفات",1850,507,GOLD);}
static void drawPreview(const gtxcatalog::Mod&m,int x,int y,int w,int h){box(x,y,w,h,Color{8,30,70},{29,99,208});if(media==0&&gPreview&&gPreview->valid()){gPreview->drawFit(gScene,x+5,y+5,w-10,h-10);}else if(media==1&& !m.video.empty()){text(gScene,gEn,"PLAY",x+w/2-50,y+h/2,RED);smart(gScene,"معاينة الفيديو",x+w-35,y+h/2+70,WHITE);}else{smart(gScene,media==1?"لا يوجد فيديو لهذا المنشور":"لا توجد صورة لهذا المنشور",x+w-25,y+h/2, MUTED);}}
static void card(const gtxcatalog::Mod&m,int x,int y,int w,int h,bool active){
    box(x,y,w,h,Color{7,25,58},active?RED:Color{28,76,145});
    if(active)frame(x,y,w,h,RED);
    if(active)gScene->DrawRectangle(x,y,8,h,RED);
    size_t pageStart=shown.empty()?0:((size_t)sel/3)*3;
    size_t slot=(size_t)((x-36)/610);
    size_t modIndex=(pageStart+slot<shown.size())?shown[pageStart+slot]:(size_t)-1;
    PreviewImage *cached=(modIndex<previewCache.size())?previewCache[modIndex]:nullptr;
    if(cached&&cached->valid()) cached->drawFit(gScene,x+5,y+5,w-10,145);
    else box(x+5,y+5,w-10,145,Color{13,48,97});
    std::string tag="#"+m.category;
    smart(gScene,tag,x+w-22,y+194,active?WHITE:BLUE);
    smart(gScene,crop(m.name,32),x+w-22,y+244,WHITE);
    box(x+18,y+h-58,w-36,38,active?ACTIVE:ROW,active?RED:Color{27,76,145});
    smart(gScene,"اضغط X لعرض معلومات",x+w-35,y+h-32,WHITE);
}
static std::string lowerAscii(const std::string&s){std::string o=s;for(size_t i=0;i<o.size();++i)if(o[i]>='A'&&o[i]<='Z')o[i]=(char)(o[i]-'A'+'a');return o;}
static int editDistance(const std::string&a,const std::string&b){std::vector<int> d(b.size()+1);for(size_t j=0;j<=b.size();++j)d[j]=(int)j;for(size_t i=1;i<=a.size();++i){int prev=d[0];d[0]=(int)i;for(size_t j=1;j<=b.size();++j){int old=d[j];d[j]=std::min(std::min(d[j]+1,d[j-1]+1),prev+(a[i-1]==b[j-1]?0:1));prev=old;}}return d[b.size()];}
static bool fuzzyMatch(const gtxcatalog::Mod&m){
    std::string q=lowerAscii(searchQuery);if(q.empty())return true;
    std::string hay=lowerAscii(m.name+" "+m.category+" "+m.description);
    if(hay.find(q)!=std::string::npos)return true;
    if((q=="iraq"||q=="iraqi")&&(hay.find("عراق")!=std::string::npos||hay.find("العراق")!=std::string::npos))return true;
    if(q.size()>=2){for(size_t i=0;i<hay.size();){while(i<hay.size()&&hay[i]==' ')++i;size_t j=i;while(j<hay.size()&&hay[j]!=' ')++j;if(j>i){std::string word=hay.substr(i,j-i);if(word.find(q)==0||editDistance(q,word)<=2)return true;}i=j;}}
    return false;
}
static const char *AR_KEYS[]={"ا","ب","ت","ث","ج","ح","خ","د","ذ","ر","ز","س","ش","ص","ض","ط","ظ","ع","غ","ف","ق","ك","ل","م","ن","ه","و","ي"};
static int searchKeyCount(){return 32;}
static std::string searchKey(int i){const char upper[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";return std::string(1,upper[i%32]);}
static void drawSearch(){
    animatedBG();proHeader();
    box(100,150,1720,110,Color{10,25,47},PCYAN);
    box(100,150,6,110,PCYAN,PCYAN);
    if(searchQuery.empty())smart(gScene,codeMode?"اكتب كود المنشور الظاهر بالموقع":"اكتب اسم المود",1780,220,MUTED);else text(gScene,gEn,searchQuery.c_str(),120,198,Color{72,255,112});
    int cols=9,kw=180,kh=92,gx=100,gy=300;
    for(int i=0;i<searchKeyCount();++i){
        int r=i/cols,c=i%cols;
        int x=gx+c*(kw+10), y=gy+r*(kh+10);
        bool a=(i==searchCursor);
        box(x,y,kw,kh,a?Color{16,48,92}:Color{10,25,47},a?PCYAN:Color{27,76,145});
        if(a)frame(x-3,y-3,kw+6,kh+6,PCYAN);
        std::string k=searchKey(i);
        text(gScene,gEn,k.c_str(),x+kw/2-14,y+kh/2+16,Color{255,255,255});
    }
    box(100,740,420,70,Color{10,25,47},Color{27,76,145});smart(gScene,"X اضافة حرف",500,785,WHITE);
    box(540,740,340,70,Color{10,25,47},Color{27,76,145});smart(gScene,"O رجوع",860,785,WHITE);
    box(900,740,420,70,Color{10,25,47},Color{27,76,145});smart(gScene,"مثلث حذف الحرف",1300,785,WHITE);
    box(1340,740,380,70,Color{10,25,47},PCYAN);smart(gScene,"مربع بحث",1700,785,PCYAN);
    if(!appMessage.empty()){box(100,850,1720,100,Color{45,12,24},BAD);smartWrap(gScene,appMessage,1760,910,56,1,36,BAD);}
}
static void drawList(){
    animatedBG();proHeader();hero();categories();
    box(36,490,620,48,Color{4,12,25},searchQuery.empty()?Color{27,76,145}:RED);
    smart(gScene,searchQuery.empty()?"اضغط مربع للبحث":("بحث: "+searchQuery),610,522,searchQuery.empty()?MUTED:WHITE);
    smart(gScene,category==1?"الأحدث":(searchQuery.empty()?"الأحدث":"نتائج البحث"),1850,535,WHITE);
    char countText[48];snprintf(countText,sizeof(countText),"%d مود",(int)shown.size());smart(gScene,countText,1490,535,BLUE);
    size_t pageStart=shown.empty()?0:((size_t)sel/3)*3;
    for(size_t i=0;i<3&&pageStart+i<shown.size();++i){const gtxcatalog::Mod&m=mods[shown[pageStart+i]];card(m,36+(int)i*610,565,578,345,focus==1&&(int)(pageStart+i)==sel);}
    if(shown.empty()){box(36,565,1820,345,DEEP,{28,91,181});smart(gScene,listError.empty()?"ماكو منشورات بهذا التصنيف حالياً":crop(listError,70),1780,735,listError.empty()?MUTED:BAD);smart(gScene,"اضغط مثلث لتحديث المنشورات من الموقع",1780,800,WHITE);}
    gScene->DrawRectangle(0,H-70,W,4,RED);text(gScene,gEn,"GTXMOD PS4",38,H-25,WHITE);smart(gScene,"L1/R1 التصنيف   ←/→ اختيار   🔍 اضغط مربع للبحث   X معلومات   O خروج",1850,H-25,WHITE);
}
static void drawDetails(){
    animatedBG();proHeader();
    if(shown.empty()||sel<0||sel>=(int)shown.size()){smart(gScene,"لا يوجد منشور محدد",1760,300,BAD);smart(gScene,"O رجوع",1760,900,WHITE);return;}
    const gtxcatalog::Mod&m=mods[shown[(size_t)sel]];
    box(45,130,1830,805,DEEP,{29,99,208});
    frame(45,130,1830,805,Color{18,102,230});
    box(85,205,760,540,Color{8,30,70},{29,99,208});
    PreviewImage *cached=(shown[(size_t)sel]<previewCache.size())?previewCache[shown[(size_t)sel]]:nullptr;
    if(gDetailsPreview&&gDetailsPreview->valid())gDetailsPreview->drawFit(gScene,95,215,740,520);else if(cached&&cached->valid())cached->drawFit(gScene,95,215,740,520);
    else smart(gScene,"لا توجد صورة لهذا المنشور",790,485,MUTED);
    smart(gScene,"معلومات المنشور",1780,215,RED);
    smart(gScene,crop(m.name,42),1780,295,WHITE);
    smart(gScene,"التصنيف",1780,365,BLUE);
    std::string tag="#"+m.category;smart(gScene,tag,1780,415,WHITE);
    smart(gScene,"السيرة الذاتية",1780,490,BLUE);
    std::string description=m.description.empty()?"لا توجد سيرة ذاتية لهذا المنشور":m.description;
    for(int i=0;i<3&&!description.empty();++i){std::string line=crop(description,42);smart(gScene,line,1780,545+i*48,WHITE);if(line.size()>=description.size())break;description=description.substr(line.size());}
    smart(gScene,"الحجم",1780,715,BLUE);
    smart(gScene,m.size.empty()?"غير محدد":m.size,1780,760,WHITE);
    if(m.images.size()>1){char pc[48];snprintf(pc,sizeof(pc),"الصورة %d من %d",detailsImage+1,(int)m.images.size());smart(gScene,pc,810,785,GOLD);smart(gScene,"يمين/يسار تغيير الصورة",810,825,MUTED);}
    box(1010,825,780,58,ACTIVE,RED);smart(gScene,"اضغط X للتثبيت",1740,862,WHITE);
    smart(gScene,"O رجوع",810,900,WHITE);
}
static void drawOffline(){
    animatedBG();box(260,260,1400,620,DEEP,{29,99,208});
    smart(gScene,"تعذر تهيئة الاتصال بموقع GTXMOD",1510,390,RED);
    smartWrap(gScene,listError.empty()?"السبب غير متاح":listError,1560,500,64,2,48,WHITE);
    smart(gScene,"تحقق من الاتصال ثم اضغط مثلث لإعادة المحاولة",1510,660,GREEN);
    smart(gScene,"O خروج",1510,820,MUTED);
}
static std::string installedName(const gtxinstall::InstalledMod&m){if(!m.name.empty()&&m.name!=m.id)return m.name;for(const auto&x:mods)if(x.id==m.id&&!x.name.empty())return x.name;return m.id.empty()?"مود مثبت":("مود "+m.id);}

static void drawEntryChoice(){
    animatedBG();proHeader();
    smart(gScene,"اختر العملية",1740,190,WHITE);
    proCard(180,225,1560,140,installedSel==0,"تحميل مود","ادخل كود المنشور من الموقع لجلبه وتثبيته فقط",PCYAN,0);
    proCard(180,390,1560,140,installedSel==1,"حذف المود","إزالة مود مثبت وتحديث dlclist.xml",PRED,1);
    proCard(180,555,1560,140,installedSel==2,"تحميل ORBX","تثبيت محرك المودات وتفعيل الإضافة",PGREEN,2);
    completedEntryCard(180,720,1560,140,installedSel==3);
    smart(gScene,"فوق/تحت اختيار   X تأكيد",1740,925,MUTED);
}
static void drawCompletedMenu(){
    animatedBG();proHeader();smart(gScene,"مودات المكتملة",1740,220,WHITE);
    completedMenuCard(180,285,1560,145,completedMenuSel==0,"المودات","عرض الملفات المحفوظة وتثبيتها بدون إنترنت",0);
    completedMenuCard(180,470,1560,145,completedMenuSel==1,"الغاء تثبيت المود","إزالة المود من اللعبة مع إبقاء الملف المحفوظ",1);
    completedMenuCard(180,655,1560,145,completedMenuSel==2,"حذف المود كلياً","إزالته من اللعبة وحذف ملفه المحفوظ نهائياً",2);
    smart(gScene,"فوق/تحت اختيار   X تأكيد   O رجوع",1740,890,MUTED);
}
static void drawOrbxConfirm(){
    animatedBG();proHeader();box(170,170,1580,650,DEEP,{29,99,208});frame(170,170,1580,650,GOLD);
    smart(gScene,"هل تريد تحميل محرك ORBX؟",1650,295,WHITE);
    smart(gScene,"هو محرك مودات جاهز لجهاز PS4",1650,390,MUTED);
    smart(gScene,"سيتم نقل ملفات ORBX إلى /data/orbx",1650,455,MUTED);
    box(560,610,360,85,orbxChoice==0?GREEN:ROW,orbxChoice==0?RED:Color{27,76,145});
    box(1000,610,360,85,orbxChoice==1?BAD:ROW,orbxChoice==1?RED:Color{27,76,145});
    smart(gScene,"تحميل",850,667,WHITE);smart(gScene,"إلغاء",1290,667,WHITE);
    smart(gScene,"يمين/يسار اختيار   X تأكيد   O رجوع",1600,790,WHITE);
}
static void drawSiteName(){
    animatedBG();proHeader();box(220,250,1480,420,DEEP,{29,99,208});
    smart(gScene,"الموقع هذا:",1500,390,WHITE);text(gScene,gEn,"https://gtxmod-ps4.pages.dev",560,500,RED);
    smart(gScene,"O رجوع",1650,790,WHITE);
}
static void drawInstalledList(){
    animatedBG();proHeader();smart(gScene,installedAction==1?"المودات المثبتة لإلغاء تثبيتها":"المودات المثبتة",1700,210,WHITE);
    if(installed.empty()){smart(gScene,installedAction==1?"لا توجد مودات محفوظة مثبتة بدون إنترنت":"لا توجد مودات مثبتة",1700,460,MUTED);smart(gScene,"O رجوع",1700,850,WHITE);return;}
    size_t start=installedSel>5?(size_t)installedSel-5:0;
    for(size_t row=0;row<6&&start+row<installed.size();++row){size_t index=start+row;int y=265+(int)row*92;bool a=(int)index==installedSel;box(180,y,1500,68,a?Color{12,42,74}:PANEL,a?GOLD:Color{27,76,145});smart(gScene,crop(installedName(installed[index]),56),1600,y+44,a?GOLD:WHITE);}
    char position[64];snprintf(position,sizeof(position),"%d / %d",installedSel+1,(int)installed.size());smart(gScene,position,260,850,BLUE);
    smart(gScene,"فوق/تحت للتنقل   X عرض المود   O رجوع",1700,870,WHITE);
}
static void drawDeleteDetails(){
    animatedBG();proHeader();box(120,170,1680,700,DEEP,{29,99,208});smart(gScene,installedAction==1?"تفاصيل المود لإلغاء تثبيته":"تفاصيل المود المحدد للحذف",1660,245,WHITE);
    if(installedSel>=0&&installedSel<(int)installed.size()){
        const auto&m=installed[(size_t)installedSel];
        box(190,300,560,430,Color{8,30,70},{29,99,208});
        if(gDeletePreview&&gDeletePreview->valid())gDeletePreview->drawFit(gScene,200,310,540,410);
        else smart(gScene,m.image.empty()?"لا توجد صورة لهذا المنشور":"تعذر تحميل صورة المنشور",710,520,MUTED);
        smart(gScene,crop(installedName(m),64),1660,365,GOLD);
        smart(gScene,installedAction==1?"سيتم إلغاء تثبيته مع إبقاء الملف المحفوظ":"سيتم حذف هذا المود من اللعبة",1660,465,WHITE);
        char n[64];snprintf(n,sizeof(n),"%d مسارات مسجلة",(int)m.paths.size());smart(gScene,n,1660,535,MUTED);
        box(880,650,700,86,BAD,RED);smart(gScene,installedAction==1?"إلغاء تثبيت المود فقط":"حذف المود من اللعبة",1510,704,WHITE);
    }
    smart(gScene,installedAction==1?"X إلغاء التثبيت   O رجوع للقائمة":"X تأكيد الحذف   O رجوع للقائمة",1660,835,WHITE);
}
static void drawCompletedList(){
    animatedBG();proHeader();smart(gScene,completedAction==1?"اختر موداً لحذفه كلياً":"المودات المحفوظة",1700,210,WHITE);
    if(completedMods.empty()){smart(gScene,"لا توجد مودات محفوظة بعد",1700,460,MUTED);smart(gScene,"O رجوع",1700,850,WHITE);return;}
    size_t start=completedSel>5?(size_t)completedSel-5:0;
    for(size_t row=0;row<6&&start+row<completedMods.size();++row){size_t index=start+row;int y=265+(int)row*92;bool active=(int)index==completedSel;box(180,y,1500,68,active?Color{12,42,74}:PANEL,active?GOLD:Color{27,76,145});smart(gScene,crop(completedMods[index].name.empty()?completedMods[index].id:completedMods[index].name,56),1600,y+44,active?GOLD:WHITE);}
    char position[64];snprintf(position,sizeof(position),"%d / %d",completedSel+1,(int)completedMods.size());smart(gScene,position,260,850,BLUE);
    smart(gScene,"فوق/تحت للتنقل   X اختيار   O رجوع",1700,870,WHITE);
}
static void drawCompletedDetails(){
    animatedBG();proHeader();box(120,170,1680,700,DEEP,{29,99,208});
    if(completedSel<0||completedSel>=(int)completedMods.size()){smart(gScene,"لا يوجد مود محفوظ محدد",1660,300,BAD);smart(gScene,"O رجوع",1660,835,WHITE);return;}
    const CompletedMod&m=completedMods[(size_t)completedSel];smart(gScene,completedAction==1?"حذف المود المحفوظ نهائياً":"المود المحفوظ بدون إنترنت",1660,245,WHITE);
    smart(gScene,crop(m.name.empty()?m.id:m.name,60),1660,370,GOLD);smart(gScene,m.fileName,1660,445,MUTED);
    if(completedAction==1){
        smart(gScene,"سيُحذف من اللعبة إذا كان مثبتاً، ثم من مجلد GTXMOD",1660,535,WHITE);
        box(650,650,700,86,BAD,RED);smart(gScene,"حذف المود كلياً",1290,704,WHITE);
        smart(gScene,"X متابعة إلى التأكيد   O رجوع",1660,835,WHITE);
    }else{
        smart(gScene,"اختر تثبيت الملف المحفوظ أو عرض أسماء الاستدعاء",1660,535,WHITE);
        const Color red={218,30,42},dark={55,18,27},edge0=completedDetailChoice==0?GOLD:Color{170,45,55},edge1=completedDetailChoice==1?GOLD:Color{170,45,55};
        box(260,625,670,115,completedDetailChoice==0?red:dark,edge0);if(completedDetailChoice==0)frame(256,621,678,123,GOLD);
        smart(gScene,"تثبيت المود",850,695,WHITE);
        box(990,625,670,115,m.callNames.empty()?Color{45,45,50}:(completedDetailChoice==1?red:dark),m.callNames.empty()?Color{80,80,85}:edge1);if(completedDetailChoice==1&&!m.callNames.empty())frame(986,621,678,123,GOLD);
        smart(gScene,"اسم استدعاء",1580,695,m.callNames.empty()?MUTED:WHITE);
        if(m.callNames.empty())smart(gScene,"ماكو أسماء استدعاء محفوظة لهذا المنشور",1660,795,MUTED);
        else{char count[48];snprintf(count,sizeof(count),"%d اسم استدعاء",(int)m.callNames.size());smart(gScene,count,1660,795,GOLD);}
        smart(gScene,"يمين/يسار اختيار   X تأكيد   O رجوع",1660,850,WHITE);
    }
}
static void drawCompletedCallNames(){
    animatedBG();proHeader();box(120,155,1680,770,DEEP,{29,99,208});
    if(completedSel<0||completedSel>=(int)completedMods.size()){smart(gScene,"لا يوجد مود محفوظ محدد",1660,300,BAD);smart(gScene,"O رجوع",1660,860,WHITE);return;}
    const CompletedMod&m=completedMods[(size_t)completedSel];smart(gScene,"أسماء الاستدعاء",1660,205,WHITE);smart(gScene,crop(m.name.empty()?m.id:m.name,48),1660,255,GOLD);
    if(m.callNames.empty()){smart(gScene,"هذا المنشور لا يحتوي على أسماء استدعاء محفوظة",1660,510,MUTED);smart(gScene,"O رجوع",1660,860,WHITE);return;}
    smart(gScene,"اسم الاستدعاء",1580,315,PCYAN);smart(gScene,"التكملة",820,315,PCYAN);
    size_t start=callNameSel>6?(size_t)callNameSel-6:0;
    for(size_t row=0;row<7&&start+row<m.callNames.size();++row){size_t index=start+row;int y=340+(int)row*72;bool active=(int)index==callNameSel;
        box(210,y,1500,58,active?Color{82,18,28}:PANEL,active?GOLD:Color{48,86,137});
        char number[16];snprintf(number,sizeof(number),"%d",(int)index+1);box(1618,y+7,64,44,active?PRED:Color{145,22,32},active?GOLD:Color{190,42,52});smart(gScene,number,1664,y+37,WHITE);
        smart(gScene,crop(m.callNames[index].name,42),1530,y+38,WHITE);
        smart(gScene,m.callNames[index].completion.empty()?"—":crop(m.callNames[index].completion,42),800,y+38,WHITE);
    }
    char position[64];snprintf(position,sizeof(position),"%d / %d",callNameSel+1,(int)m.callNames.size());smart(gScene,position,280,895,BLUE);
    smart(gScene,"فوق/تحت للتنقل بين كل الأسماء   O رجوع",1650,895,WHITE);
}
static void drawSaveCompletedPrompt(){
    animatedBG();proHeader();box(220,210,1480,600,DEEP,{29,99,208});frame(220,210,1480,600,PCYAN);
    smart(gScene,"هل ترغب في حفظ الملف؟",1510,340,WHITE);
    smart(gScene,"حتى تتمكن من تثبيته وإلغاء تثبيته بدون إنترنت؟",1510,420,MUTED);
    box(560,560,350,90,saveChoice==0?BAD:ROW,saveChoice==0?RED:Color{27,76,145});
    box(1010,560,350,90,saveChoice==1?GREEN:ROW,saveChoice==1?PCYAN:Color{27,76,145});
    smart(gScene,"لا",790,620,WHITE);smart(gScene,"نعم",1240,620,WHITE);
    smart(gScene,"يمين/يسار اختيار   X تأكيد",1500,745,WHITE);
}
static void drawDeleteCompletedConfirm(){
    animatedBG();proHeader();box(220,210,1480,600,DEEP,{29,99,208});frame(220,210,1480,600,RED);
    smart(gScene,"تأكيد حذف المود كلياً؟",1510,340,WHITE);
    smart(gScene,"سيُحذف من اللعبة ومن مجلد المودات المحفوظة نهائياً",1510,430,BAD);
    box(560,560,350,90,deleteCompletedChoice==0?GREEN:ROW,deleteCompletedChoice==0?PCYAN:Color{27,76,145});
    box(1010,560,350,90,deleteCompletedChoice==1?BAD:ROW,deleteCompletedChoice==1?RED:Color{27,76,145});
    smart(gScene,"إلغاء",790,620,WHITE);smart(gScene,"حذف نهائي",1240,620,WHITE);
    smart(gScene,"يمين/يسار اختيار   X تأكيد   O رجوع",1500,745,WHITE);
}
static void drawStatus(const std::string &title,const std::string &body,bool showProgress){
    animatedBG(); proHeader();
    box(0,145,W,720,DEEP,{29,99,208});
    if(!title.empty())smart(gScene,title,1800,235,WHITE);
    if(!body.empty())smart(gScene,body,1750,370,WHITE);
    if(showProgress){
        gScene->DrawRectangle(190,540,1200,34,ROW);int percent=progTotal?(int)((progNow*100)/progTotal):0;if(percent>100)percent=100;
        gScene->DrawRectangle(190,540,(1200*percent)/100,34,RED);char pc[16];snprintf(pc,sizeof(pc),"%d%%",percent);text(gScene,gEn,pc,1390,520,WHITE);
        char rate[64];
        if(progSpeedBps>=1024ULL*1024ULL)snprintf(rate,sizeof(rate),"%.2f MB/s",(double)progSpeedBps/(1024.0*1024.0));
        else if(progSpeedBps>=1024ULL)snprintf(rate,sizeof(rate),"%.0f KB/s",(double)progSpeedBps/1024.0);
        else snprintf(rate,sizeof(rate),"%llu B/s",(unsigned long long)progSpeedBps);
        uint64_t mm=progEtaSec/60,ss=progEtaSec%60;char eta[32];snprintf(eta,sizeof(eta),"%02llu:%02llu",(unsigned long long)mm,(unsigned long long)ss);
        text(gScene,gEn,rate,850,635,RED);text(gScene,gEn,eta,1510,635,GOLD);
    }
    if(!appMessage.empty())smart(gScene,crop(appMessage,72),1750,690,BAD);
    smart(gScene,"O رجوع",1750,900,WHITE);
}
static void drawCancelDialog(){
    drawStatus("","هل تريد إلغاء التحميل فعلاً؟",progTotal>0);
    box(520,650,390,82,cancelChoice==0?GREEN:ROW,cancelChoice==0?RED:Color{27,76,145});
    box(1010,650,390,82,cancelChoice==1?BAD:ROW,cancelChoice==1?RED:Color{27,76,145});
    smart(gScene,"نعم",800,705,WHITE);smart(gScene,"لا",1290,705,WHITE);
    smart(gScene,"←/→ اختيار   X تأكيد   O استمرار",1450,820,WHITE);
    gScene->SubmitFlip(gFrame);gScene->FrameWait(gFrame);gScene->FrameBufferSwap();++gFrame;
}
static bool confirmCancel(){
    cancelChoice=0;
    while(true){
        drawCancelDialog();OrbisPadData d;memset(&d,0,sizeof(d));
        if(gPad>=0&&scePadReadState(gPad,&d)>=0){
            if(d.buttons&ORBIS_PAD_BUTTON_LEFT){cancelChoice=0;}
            else if(d.buttons&ORBIS_PAD_BUTTON_RIGHT){cancelChoice=1;}
            else if(d.buttons&ORBIS_PAD_BUTTON_CROSS)return cancelChoice==0;
            else if(d.buttons&ORBIS_PAD_BUTTON_CIRCLE)return false;
        }
        usleep(16000);
    }
}
static void drawResult(){
    animatedBG(); proHeader();
    box(0,145,W,720,DEEP,{29,99,208});
    const char*resultTitle=resultIsDelete?"تعذر حذف المود":(installError.empty()?"اكتمل التثبيت":"تعذر إكمال التثبيت");smart(gScene,resultTitle,1800,235,WHITE);
    int y=330;for(const auto&r:installResults){box(0,y-38,W,62,ROW,r.ok?GREEN:BAD);smart(gScene,r.text,1700,y,r.ok?GREEN:BAD);y+=78;if(y>710)break;}
    if(!installError.empty()){
        const size_t detailAt=installError.find(": ");
        if(detailAt!=std::string::npos){
            smartWrap(gScene,installError.substr(0,detailAt),1820,748,58,1,38,BAD);
            smartWrap(gScene,std::string("المسار: ")+installError.substr(detailAt+2),1820,795,58,2,38,WHITE);
        }else smartWrap(gScene,installError,1820,780,58,2,38,BAD);
    }else smart(gScene,resultReturnScreen==13?"تم فحص وتثبيت الملف المحفوظ بدون إنترنت":"تم حفظ سجل المود للحذف في /data/GTXMOD/installed.db",1750,770,BLUE);
    smart(gScene,resultReturnScreen==7?"O رجوع لقائمة المودات المثبتة":(resultReturnScreen==13?"O رجوع إلى قائمة الملفات المحفوظة":"O رجوع إلى شاشة الخيارات"),1750,900,WHITE);
}
static const int PDX[8]={0,1,1,1,0,-1,-1,-1}, PDY[8]={-1,-1,0,1,1,1,0,-1};
static void drawConnecting(){
    animatedBG();proHeader();
    int cx=W/2, cy=H/2-60, act=(gFrame/5)%8;
    for(int i=0;i<8;i++){
        Color c=(i==act)?PCYAN:Color{20,50,90};
        box(cx+PDX[i]*70-10, cy+PDY[i]*70-10, 20,20, c,c);
    }
    box(cx-160,cy+120,320,8,Color{13,37,71},Color{13,37,71});
    box(cx-160,cy+120,(int)((gFrame%60)*5.33f),8,PCYAN,PCYAN);
    smart(gScene,"يرجى انتظار تحميل الموقع",cx+320,cy+200,WHITE);
}
static void present(){if(screen==0)drawList();else if(screen==1)drawDetails();else if(screen==2){if(progTotal==0&&progNow==0&&progTitle.empty())drawConnecting();else drawStatus(progTitle.c_str(),"يرجى الانتظار، لا تغلق التطبيق",progTotal>0);}else if(screen==4)drawOffline();else if(screen==5)drawSearch();else if(screen==6)drawEntryChoice();else if(screen==7)drawInstalledList();else if(screen==8)drawDeleteDetails();else if(screen==9)drawOrbxConfirm();else if(screen==10)drawSiteName();else if(screen==11)drawSaveCompletedPrompt();else if(screen==12)drawCompletedMenu();else if(screen==13)drawCompletedList();else if(screen==14)drawCompletedDetails();else if(screen==15)drawDeleteCompletedConfirm();else if(screen==16)drawCompletedCallNames();else drawResult();gScene->SubmitFlip(gFrame);gScene->FrameWait(gFrame);gScene->FrameBufferSwap();++gFrame;gPresentedThisLoop=true;}
static void rebuildShown(){
    shown.clear();
    for(size_t i=0;i<mods.size();++i){
        bool include=searchQuery.empty()?(category<=1||mods[i].category==gtxcatalog::categories[category]):fuzzyMatch(mods[i]);
        if(include)shown.push_back(i);
    }
    if(sel>=(int)shown.size())sel=shown.empty()?0:(int)shown.size()-1;
}

static bool ensureDir(const char*p){if(mkdir(p,0777)==0||errno==EEXIST)return true;return false;}
static void cleanupDownloadCache(){DIR*d=opendir("/data/GTXMOD/downloads");if(!d)return;dirent*e;while((e=readdir(d))){if(e->d_name[0]=='.')continue;std::string p=std::string("/data/GTXMOD/downloads/")+e->d_name;unlink(p.c_str());}closedir(d);rmdir("/data/GTXMOD/downloads");}
static uint64_t nowMs(){struct timeval tv;gettimeofday(&tv,nullptr);return (uint64_t)tv.tv_sec*1000ULL+(uint64_t)tv.tv_usec/1000ULL;}
static bool progress(uint64_t got,uint64_t total,void*){
    progNow=got;progTotal=total;if(!progStartedMs)progStartedMs=nowMs();
    uint64_t elapsed=nowMs()-progStartedMs;if(elapsed>=250&&got>0){progSpeedBps=(got*1000ULL)/elapsed;if(total>got&&progSpeedBps)progEtaSec=(total-got)/progSpeedBps;else progEtaSec=0;}
    static uint64_t lastProgressPresent=0;uint64_t now=nowMs();uint64_t interval=(gWallpaper&&gWallpaper->valid())?33:125;if(now-lastProgressPresent>=interval){present();lastProgressPresent=now;}
    if(gPad>=0){OrbisPadData d;memset(&d,0,sizeof(d));if(scePadReadState(gPad,&d)>=0&&(d.buttons&ORBIS_PAD_BUTTON_CIRCLE)){if(confirmCancel()){downloadCancelled=true;return false;}}}return true;
}
static void installStatus(const char*message,void*){appMessage=message?message:"";progTitle="تثبيت المود";present();}
static void clearPreviewCache(){for(size_t i=0;i<previewCache.size();++i)delete previewCache[i];previewCache.clear();gPreview=nullptr;}
static std::string previewFile(const gtxcatalog::Mod&m){ensureDir("/data/GTXMOD");ensureDir("/data/GTXMOD/previews");return std::string("/data/GTXMOD/previews/")+m.id+".media";}
static std::string resolveImageUrl(const std::string&image){
    std::string url=gtxcatalog::resolveUrl(image);if(url.empty())return std::string();
    const std::string imageApi="https://gtxmod-ps4.pages.dev/api/img?";
    if(url.compare(0,imageApi.size(),imageApi)!=0)return url;
    std::string target,error;if(!gtxhttp::getText(url,target,&error))return std::string();
    while(!target.empty()&&(target[0]==' '||target[0]=='\t'||target[0]=='\r'||target[0]=='\n'))target.erase(0,1);
    while(!target.empty()&&(target[target.size()-1]==' '||target[target.size()-1]=='\t'||target[target.size()-1]=='\r'||target[target.size()-1]=='\n'))target.erase(target.size()-1);
    return gtxcatalog::resolveUrl(target);
}
static bool downloadImage(const std::string&image,const std::string&path,std::string*error){
    std::string url=resolveImageUrl(image);if(url.empty()){if(error)*error="تعذر تحويل رابط صورة المنشور إلى ملف صورة مباشر";return false;}
    return gtxhttp::download(url,path,nullptr,nullptr,error);
}
static bool preparePreview(size_t modIndex,bool allowDownload){
    if(modIndex>=mods.size())return false;
    if(previewCache.size()<mods.size())previewCache.resize(mods.size(),nullptr);
    if(previewCache[modIndex]&&previewCache[modIndex]->valid())return true;
    const gtxcatalog::Mod&m=mods[modIndex];if(m.image.empty())return false;
    std::string path=previewFile(m);
    if(access(path.c_str(),F_OK)==0){PreviewImage*cached=new PreviewImage(path.c_str());if(cached->valid()){previewCache[modIndex]=cached;return true;}delete cached;unlink(path.c_str());}
    if(!allowDownload)return false;std::string error;if(!downloadImage(m.image,path,&error)){unlink(path.c_str());return false;}
    PreviewImage *loaded=new PreviewImage(path.c_str());if(!loaded->valid()){delete loaded;unlink(path.c_str());return false;}previewCache[modIndex]=loaded;return true;
}
static bool ensureDir(const char*);
static void loadPreview(bool allowDownload){gPreview=nullptr;if(shown.empty()||sel<0||sel>=(int)shown.size()||media!=0)return;size_t modIndex=shown[(size_t)sel];if(preparePreview(modIndex,allowDownload))gPreview=previewCache[modIndex];}
static bool loadDetailsImage(bool allowDownload){
    delete gDetailsPreview;gDetailsPreview=nullptr;if(shown.empty()||sel<0||sel>=(int)shown.size())return false;
    const gtxcatalog::Mod&m=mods[shown[(size_t)sel]];if(m.images.empty())return false;
    if(detailsImage<0)detailsImage=(int)m.images.size()-1;if(detailsImage>=(int)m.images.size())detailsImage=0;
    std::string path=std::string("/data/GTXMOD/previews/")+m.id+"_detail_"+std::to_string(detailsImage)+".media";ensureDir("/data/GTXMOD");ensureDir("/data/GTXMOD/previews");
    if(access(path.c_str(),F_OK)==0){PreviewImage*p=new PreviewImage(path.c_str());if(p->valid()){gDetailsPreview=p;return true;}delete p;unlink(path.c_str());}
    if(!allowDownload)return false;std::string error;if(!downloadImage(m.images[(size_t)detailsImage],path,&error)){unlink(path.c_str());return false;}
    PreviewImage *p=new PreviewImage(path.c_str());if(!p->valid()){delete p;unlink(path.c_str());return false;}gDetailsPreview=p;return true;
}
static std::string installedPreviewFile(const std::string&id){std::string token;for(unsigned char c:id)token.push_back(((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')?(char)c:'_');if(token.empty())token="unknown";return std::string("/data/GTXMOD/previews/delete_")+token+".media";}
static bool loadInstalledPreviewUrl(const std::string&image,const std::string&path,bool allowDownload){
    if(image.empty())return false;
    if(access(path.c_str(),F_OK)==0){PreviewImage*p=new PreviewImage(path.c_str());if(p->valid()){gDeletePreview=p;return true;}delete p;unlink(path.c_str());}
    if(!allowDownload)return false;
    std::string error;unlink(path.c_str());if(!downloadImage(image,path,&error)){unlink(path.c_str());return false;}
    PreviewImage*p=new PreviewImage(path.c_str());if(!p->valid()){delete p;unlink(path.c_str());return false;}gDeletePreview=p;return true;
}
static bool loadInstalledPreview(bool allowDownload){
    delete gDeletePreview;gDeletePreview=nullptr;if(installedSel<0||installedSel>=(int)installed.size())return false;
    gtxinstall::InstalledMod&m=installed[(size_t)installedSel];ensureDir("/data/GTXMOD");ensureDir("/data/GTXMOD/previews");std::string path=installedPreviewFile(m.id);
    if(loadInstalledPreviewUrl(m.image,path,allowDownload))return true;
    if(!allowDownload)return false;
    std::vector<std::string> ids(1,m.id);std::vector<gtxcatalog::Mod> latest;
    if(!gtxcatalog::fetchModsByIds(ids,latest,nullptr)||latest.empty())return false;
    std::string freshImage=latest[0].image;if(freshImage.empty()&&!latest[0].images.empty())freshImage=latest[0].images[0];if(freshImage.empty())return false;
    if(freshImage!=m.image){m.image=freshImage;std::string freshName=m.name.empty()?latest[0].name:m.name;gtxinstall::setInstalledPostMetadata(m.id,freshName,m.image,nullptr);}
    return loadInstalledPreviewUrl(m.image,path,true);
}
static void preloadVisiblePreviews(){size_t limit=shown.size()<12?shown.size():12;for(size_t i=0;i<limit;++i)preparePreview(shown[i],true);loadPreview(false);}
static bool hasAnimatedPreview(){size_t limit=shown.size()<12?shown.size():12;for(size_t i=0;i<limit;++i){size_t idx=shown[i];if(idx<previewCache.size()&&previewCache[idx]&&previewCache[idx]->animated())return true;}return false;}
static void refresh(){
    clearPreviewCache();mods.clear();shown.clear();searchQuery.clear();screen=2;progTitle="الاتصال بموقع GTXMOD";progNow=progTotal=0;appMessage="جاري تهيئة الاتصال؛ المنشور سيُحمّل بعد إدخال كوده";present();
    if(httpReady){gtxhttp::shutdown();httpReady=false;}
    std::string err;trace("refresh: before HTTPS init");offline=false;
    if(!gtxhttp::initialize(&err)){listError=err;offline=true;trace("refresh: HTTPS init failed");}
    else{httpReady=true;listError.clear();trace("refresh: HTTPS ready; catalog is fetched only by code");}
    if(offline){screen=4;appMessage.clear();present();return;}
    media=0;screen=6;appMessage.clear();present();
}
static void loadCompletedMods();
static void openInstalledList(bool recoverMetadata=true,int returnScreen=6){
    gtxinstall::listInstalled(installed,nullptr);installedSel=0;installedListReturnScreen=returnScreen;
    std::vector<std::string> ids;for(const auto&m:installed)if(m.name.empty()||m.name==m.id||m.image.empty())ids.push_back(m.id);
    if(recoverMetadata&&httpReady&&!ids.empty()){
        screen=2;progTitle="استعادة أسماء وصور المنشورات";progNow=progTotal=0;appMessage.clear();present();
        std::vector<gtxcatalog::Mod> recovered;gtxcatalog::fetchModsByIds(ids,recovered,nullptr);
        for(gtxinstall::InstalledMod&m:installed)for(const gtxcatalog::Mod&r:recovered)if(m.id==r.id){bool changed=false;if((m.name.empty()||m.name==m.id)&&!r.name.empty()){m.name=r.name;changed=true;}if(m.image.empty()&&!r.image.empty()){m.image=r.image;changed=true;}if(changed)gtxinstall::setInstalledPostMetadata(m.id,m.name,m.image,nullptr,m.installedFromSaved);break;}
    }
    screen=7;progTitle.clear();appMessage.clear();present();
}
static void openCompletedInstalledList(){
    loadCompletedMods();gtxinstall::listInstalled(installed,nullptr);std::vector<gtxinstall::InstalledMod> offlineSaved;
    for(const auto&m:installed){if(!m.installedFromSaved)continue;for(const auto&saved:completedMods)if(saved.id==m.id){offlineSaved.push_back(m);break;}}
    installed.swap(offlineSaved);installedSel=0;installedAction=1;installedListReturnScreen=12;screen=7;appMessage.clear();present();
}
static std::string downloadedFileName(const std::string&url,const std::string&id){
    std::string clean=url.substr(0,url.find_first_of("?#")),raw;size_t marker=clean.find("/file/");
    if(marker!=std::string::npos){size_t keyEnd=clean.find('/',marker+6);if(keyEnd!=std::string::npos){size_t nameEnd=clean.find('/',keyEnd+1);raw=clean.substr(keyEnd+1,nameEnd==std::string::npos?std::string::npos:nameEnd-keyEnd-1);}}
    if(raw.empty()){size_t slash=clean.find_last_of('/');if(slash!=std::string::npos)raw=clean.substr(slash+1);}
    std::string decoded;for(size_t i=0;i<raw.size();++i){if(raw[i]=='%'&&i+2<raw.size()){
        auto hex=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;};
        int a=hex(raw[i+1]),b=hex(raw[i+2]);if(a>=0&&b>=0){decoded.push_back((char)(a*16+b));i+=2;continue;}}
        decoded.push_back(raw[i]=='+'?'_':raw[i]);}
    std::string name;for(size_t i=0;i<decoded.size()&&name.size()<120;++i){char c=decoded[i];if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_')name.push_back(c);else name.push_back('_');}
    if(name.empty()||name=="."||name==".."||name.find('.')==std::string::npos)name=id+".zip";return name;
}
static bool archiveFileName(const std::string&name){std::string n=lowerAscii(name);return (n.size()>=4&&(n.substr(n.size()-4)==".zip"||n.substr(n.size()-4)==".rar"))||(n.size()>=3&&n.substr(n.size()-3)==".7z");}
static bool archiveFileOnDisk(const std::string&path,const std::string&name){
    FILE*f=fopen(path.c_str(),"rb");unsigned char h[8]={0};size_t n=f?fread(h,1,sizeof(h),f):0;if(f)fclose(f);
    const bool zip=n>=4&&h[0]=='P'&&h[1]=='K'&&((h[2]==3&&h[3]==4)||(h[2]==5&&h[3]==6)||(h[2]==7&&h[3]==8));
    const bool rar=n>=7&&h[0]=='R'&&h[1]=='a'&&h[2]=='r'&&h[3]=='!'&&h[4]==0x1a&&h[5]==0x07;
    const bool seven=n>=6&&h[0]==0x37&&h[1]==0x7a&&h[2]==0xbc&&h[3]==0xaf&&h[4]==0x27&&h[5]==0x1c;
    return zip||rar||seven||archiveFileName(name);
}
static const char* completedDirectory(){return "/data/GTXMOD/download/المودات المكتملة";}
static bool safeCompletedToken(const std::string&s){if(s.empty()||s.size()>180||s.find("..")!=std::string::npos)return false;for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return false;return true;}
static std::string cleanCompletedField(std::string s){for(char&c:s)if(c=='\t'||c=='\r'||c=='\n')c=' ';return s;}
static std::string completedMetadataPath(const std::string&id){return std::string(completedDirectory())+"/"+id+".meta";}
static bool ensureCompletedDirectory(){ensureDir("/data/GTXMOD");ensureDir("/data/GTXMOD/download");return ensureDir(completedDirectory());}
static void loadCompletedMods();
static bool writeCompletedMetadata(const CompletedMod&m){
    const std::string path=completedMetadataPath(m.id),temp=path+".tmp";FILE*f=fopen(temp.c_str(),"wb");if(!f)return false;
    bool ok=fprintf(f,"ID\t%s\nNAME\t%s\nIMAGE\t%s\nFILE\t%s\n",cleanCompletedField(m.id).c_str(),cleanCompletedField(m.name).c_str(),cleanCompletedField(m.image).c_str(),cleanCompletedField(m.fileName).c_str())>0;
    for(const auto&call:m.callNames)if(ok&&!call.name.empty())ok=fprintf(f,"CALL\t%s\t%s\n",cleanCompletedField(call.name).c_str(),cleanCompletedField(call.completion).c_str())>0;
    if(ok)ok=fprintf(f,"END\n")>0;
    if(ok&&fflush(f)!=0)ok=false;if(ok&&fsync(fileno(f))<0)ok=false;if(fclose(f)!=0)ok=false;if(ok&&rename(temp.c_str(),path.c_str())<0)ok=false;if(!ok)unlink(temp.c_str());return ok;
}
static bool copyCompletedFile(const std::string&source,const std::string&destination){
    FILE*in=fopen(source.c_str(),"rb");if(!in)return false;std::string temp=destination+".tmp";unlink(temp.c_str());FILE*out=fopen(temp.c_str(),"wb");if(!out){fclose(in);return false;}
    char buffer[64*1024];bool ok=true;for(;;){size_t n=fread(buffer,1,sizeof(buffer),in);if(n&&fwrite(buffer,1,n,out)!=n){ok=false;break;}if(n<sizeof(buffer)){if(ferror(in))ok=false;break;}}
    if(ok&&fflush(out)!=0)ok=false;if(ok&&fsync(fileno(out))<0)ok=false;if(fclose(in)!=0)ok=false;if(fclose(out)!=0)ok=false;if(ok&&rename(temp.c_str(),destination.c_str())<0)ok=false;if(!ok)unlink(temp.c_str());return ok;
}
static bool saveCompletedDownload(const std::string&source,const std::string&id,const std::string&name,const std::string&image,const std::string&fileName,const std::vector<gtxcatalog::CallName>&callNames,std::string*error){
    if(!safeCompletedToken(id)||!safeCompletedToken(fileName)){if(error)*error="اسم ملف المود أو معرّفه غير صالح للحفظ";return false;}
    if(!ensureCompletedDirectory()){if(error)*error="تعذر إنشاء مجلد المودات المكتملة";return false;}
    loadCompletedMods();std::string previous;for(const CompletedMod&m:completedMods)if(m.id==id){previous=m.path;break;}
    const std::string storedName=id+"_"+std::to_string((unsigned long long)nowMs())+"_"+fileName,target=std::string(completedDirectory())+"/"+storedName;
    if(!copyCompletedFile(source,target)){if(error)*error="تعذر نسخ ملف المود إلى مجلد المودات المكتملة";return false;}
    CompletedMod m;m.id=id;m.name=name;m.image=image;m.fileName=storedName;m.path=target;m.callNames=callNames;
    if(!writeCompletedMetadata(m)){unlink(target.c_str());if(error)*error="تم تنزيل المود لكن تعذر حفظ بيانات الملف";return false;}
    if(!previous.empty()&&previous!=target)unlink(previous.c_str());unlink(source.c_str());loadCompletedMods();return true;
}
static void loadCompletedMods(){
    completedMods.clear();if(!ensureCompletedDirectory())return;DIR*d=opendir(completedDirectory());if(!d)return;dirent*entry;
    while((entry=readdir(d))){std::string metaName=entry->d_name;if(metaName.size()<=5||metaName.substr(metaName.size()-5)!=".meta")continue;std::string metaPath=std::string(completedDirectory())+"/"+metaName;FILE*f=fopen(metaPath.c_str(),"rb");if(!f)continue;
        CompletedMod m;char line[2048];while(fgets(line,sizeof(line),f)){size_t n=strlen(line);while(n&&(line[n-1]=='\n'||line[n-1]=='\r'))line[--n]=0;std::string s(line);if(s.compare(0,3,"ID\t")==0)m.id=s.substr(3);else if(s.compare(0,5,"NAME\t")==0)m.name=s.substr(5);else if(s.compare(0,6,"IMAGE\t")==0)m.image=s.substr(6);else if(s.compare(0,5,"FILE\t")==0)m.fileName=s.substr(5);else if(s.compare(0,5,"CALL\t")==0){size_t tab=s.find('\t',5);gtxcatalog::CallName call;call.name=s.substr(5,tab==std::string::npos?std::string::npos:tab-5);if(tab!=std::string::npos)call.completion=s.substr(tab+1);if(!call.name.empty())m.callNames.push_back(call);}}fclose(f);
        if(!safeCompletedToken(m.id)||!safeCompletedToken(m.fileName)||metaName!=m.id+".meta")continue;m.path=std::string(completedDirectory())+"/"+m.fileName;struct stat st;if(stat(m.path.c_str(),&st)!=0||!S_ISREG(st.st_mode))continue;completedMods.push_back(m);
    }
    closedir(d);std::sort(completedMods.begin(),completedMods.end(),[](const CompletedMod&a,const CompletedMod&b){return a.id<b.id;});if(completedSel>=(int)completedMods.size())completedSel=completedMods.empty()?0:(int)completedMods.size()-1;
}
static void deleteCompletedPreviewCache(const std::string&id){if(!safeCompletedToken(id))return;const std::string root="/data/GTXMOD/previews/";unlink((root+id+".media").c_str());unlink((root+"delete_"+id+".media").c_str());for(int i=0;i<12;++i)unlink((root+id+"_detail_"+std::to_string(i)+".media").c_str());}
static bool deleteCompletedPackage(const CompletedMod&m,std::string*error){
    if(unlink(m.path.c_str())!=0&&errno!=ENOENT){if(error)*error="تعذر حذف ملف المود المحفوظ";return false;}
    if(unlink(completedMetadataPath(m.id).c_str())!=0&&errno!=ENOENT){if(error)*error="حُذف ملف المود لكن تعذر حذف بياناته";return false;}
    unlink((completedMetadataPath(m.id)+".tmp").c_str());deleteCompletedPreviewCache(m.id);loadCompletedMods();return true;
}
static void beginInstall(){
    if(shown.empty()||sel<0||sel>=(int)shown.size()){screen=3;installError="لا يوجد مود محدد";return;}
    const gtxcatalog::Mod &m=mods[shown[sel]];cleanupDownloadCache();screen=2;progTitle="";appMessage="";progNow=progTotal=progStartedMs=progSpeedBps=progEtaSec=0;present();
    downloadCancelled=false;ensureDir("/data/GTXMOD");ensureDir("/data/GTXMOD/downloads");std::string err;std::string url=gtxcatalog::resolveUrl(m.download);std::string fileName=downloadedFileName(url,m.id);std::string localFile="/data/GTXMOD/downloads/"+m.id+"_"+fileName;
    bool ok=!url.empty()&&gtxhttp::download(url,localFile,progress,nullptr,&err);
    installResults.clear();installError.clear();if(!ok&&downloadCancelled){unlink(localFile.c_str());rmdir("/data/GTXMOD/downloads");screen=6;appMessage.clear();present();return;}if(!ok){unlink(localFile.c_str());rmdir("/data/GTXMOD/downloads");installError=err.empty()?"رابط التنزيل غير صالح":err;installResults.push_back({"تنزيل ملف المود",false});resultReturnScreen=6;resultIsDelete=false;screen=3;present();return;}
    appMessage="اكتمل التنزيل؛ جاري فحص المود";progTitle="فحص وتثبيت المود";progTotal=progNow=0;present();
    bool installedOk=archiveFileOnDisk(localFile,fileName)?gtxinstall::installZip(localFile,m.id,installStatus,nullptr,installResults,&err):gtxinstall::installDirectFile(localFile,fileName,m.id,installStatus,nullptr,installResults,&err);
    if(!installedOk){unlink(localFile.c_str());rmdir("/data/GTXMOD/downloads");installError=err;gtxinstall::listInstalled(installed,nullptr);resultReturnScreen=6;resultIsDelete=false;screen=3;appMessage.clear();present();return;}
    std::string metadataError;bool metadataSaved=gtxinstall::setInstalledPostMetadata(m.id,m.name,m.image,&metadataError);installResults.push_back({metadataSaved?"حفظ اسم وصورة المنشور":"تعذر حفظ بيانات المنشور",metadataSaved});if(!metadataSaved)installError="تم تثبيت المود، لكن لم يتم حفظ اسمه أو صورته: "+metadataError;
    pendingDownloadPath=localFile;pendingDownloadId=m.id;pendingDownloadName=m.name;pendingDownloadImage=m.image;pendingDownloadFileName=fileName;pendingDownloadCallNames=m.callNames;saveChoice=0;loadCompletedMods();resultReturnScreen=6;resultIsDelete=false;screen=11;appMessage.clear();present();
}
static void beginInstallCompleted(){
    loadCompletedMods();if(completedSel<0||completedSel>=(int)completedMods.size()){screen=13;present();return;}
    const CompletedMod selected=completedMods[(size_t)completedSel];struct stat st;if(stat(selected.path.c_str(),&st)!=0||!S_ISREG(st.st_mode)){installResults.clear();installError="ملف المود المحفوظ غير موجود";installResults.push_back({"العثور على الملف المحفوظ",false});resultReturnScreen=13;resultIsDelete=false;screen=3;present();return;}
    screen=2;progTitle="فحص الملف المحفوظ";appMessage="جاري التثبيت من التخزين المحلي بدون إنترنت";progNow=progTotal=progStartedMs=progSpeedBps=progEtaSec=0;installResults.clear();installError.clear();present();
    std::string err;if(!gtxinstall::orbxReady(&err)){installError=err;installResults.push_back({"فحص ORBX",false});resultReturnScreen=13;resultIsDelete=false;screen=3;appMessage.clear();present();return;}
    gtxinstall::listInstalled(installed,nullptr);for(size_t i=0;i<installed.size();++i)if(installed[i].id==selected.id){std::vector<gtxinstall::Result> oldResults;if(!gtxinstall::removeInstalled(installed[i],oldResults,&err)){installResults=oldResults;installError=err;resultReturnScreen=13;resultIsDelete=false;screen=3;appMessage.clear();present();return;}installResults.push_back({"إزالة النسخة السابقة لإعادة التثبيت",true});break;}
    const bool installedOk=archiveFileOnDisk(selected.path,selected.fileName)?gtxinstall::installZip(selected.path,selected.id,installStatus,nullptr,installResults,&err):gtxinstall::installDirectFile(selected.path,selected.fileName,selected.id,installStatus,nullptr,installResults,&err);
    if(!installedOk)installError=err;else{std::string metadataError;bool saved=gtxinstall::setInstalledPostMetadata(selected.id,selected.name,selected.image,&metadataError,true);installResults.push_back({saved?"حفظ اسم وصورة المنشور":"تعذر حفظ بيانات المنشور",saved});if(!saved)installError="تم التثبيت لكن تعذر حفظ بيانات المنشور: "+metadataError;}
    gtxinstall::listInstalled(installed,nullptr);resultReturnScreen=13;resultIsDelete=false;screen=3;appMessage.clear();present();
}
static void deleteCompletedSelection(){
    loadCompletedMods();if(completedSel<0||completedSel>=(int)completedMods.size()){screen=13;present();return;}
    const CompletedMod selected=completedMods[(size_t)completedSel];installResults.clear();installError.clear();gtxinstall::listInstalled(installed,nullptr);
    for(size_t i=0;i<installed.size();++i)if(installed[i].id==selected.id){if(!gtxinstall::removeInstalled(installed[i],installResults,&installError)){resultReturnScreen=13;resultIsDelete=true;screen=3;present();return;}installed.erase(installed.begin()+i);break;}
    if(!deleteCompletedPackage(selected,&installError)){if(installResults.empty())installResults.push_back({"حذف الملف المحفوظ",false});resultReturnScreen=13;resultIsDelete=true;screen=3;present();return;}
    installResults.push_back({"حذف المود من اللعبة ومجلد الملفات المكتملة",true});loadCompletedMods();screen=13;present();
}
static void beginOrbxInstall(){
    const char *asset="/app0/assets/orbx/orbx.zip";screen=2;progTitle="تثبيت محرك ORBX";appMessage="";progNow=progTotal=0;installResults.clear();installError.clear();present();
    bool ok=gtxinstall::installOrbx(asset,nullptr,progress,nullptr,installResults,&installError);
    if(!ok&&installError.empty())installError="تعذر تثبيت محرك ORBX";screen=3;present();
}
static bool beginInstallByCode(){
    std::string wanted=lowerAscii(searchQuery);while(!wanted.empty()&&wanted[wanted.size()-1]==' ')wanted.erase(wanted.size()-1);
    size_t start=0;while(start<wanted.size()&&wanted[start]==' ')++start;if(start)wanted=wanted.substr(start);
    if(wanted.empty()){appMessage="اكتب الكود الأحمر أولاً";return false;}
    screen=2;progTitle="البحث عن المنشور";appMessage="جاري البحث عن كود المنشور في الموقع";progNow=progTotal=0;present();
    gtxcatalog::Mod found;std::string err;
    if(!gtxcatalog::fetchModByCode(wanted,found,&err)){screen=5;progTitle.clear();appMessage=err.empty()?"لم يتم العثور على منشور بهذا الكود":err;return false;}
    clearPreviewCache();mods.clear();shown.clear();mods.push_back(found);shown.push_back(0);sel=0;focus=1;media=0;detailsImage=0;
    screen=1;appMessage.clear();beginInstall();return true;
}
int main(){
    setvbuf(stdout,0,_IONBF,0);trace("main entered");Scene2D scene(W,H,4);if(!scene.Init(0xC000000,2)){trace("Scene2D init failed");return 1;}scene.SetActiveFrameBuffer(0);gScene=&scene;trace("Scene2D init ok");
    {const char*fp[]={"/app0/assets/fonts/RussoOne-Regular.ttf","/app0/assets/fonts/Gontserrat-Regular.ttf","/app0/assets/fonts/GameStation-Regular.ttf"};for(const char*q:fp){if(scene.InitFont(&gEn,q,52)){trace(q);break;}}}trace("English font init ok");if(!scene.InitFont(&gAr,"/app0/assets/fonts/NotoSansArabic-Regular.ttf",43)){trace("arabic font warn");}trace("Arabic font init ok");
    PNG left("/app0/assets/images/GTX-side.png"),right("/app0/assets/images/GTX-side.png");gLeft=&left;gRight=&right;
    PNG heroImage("/app0/assets/images/GTXMOD-header.png");gHero=&heroImage;trace("images loaded");PreviewImage wallpaper("/app0/assets/images/ui/wallpaper.gif");if(wallpaper.valid()){gWallpaper=&wallpaper;trace("silent wallpaper GIF loaded");}else trace("wallpaper GIF unavailable; using animated fallback");if(scePadInit()<0){trace("scePadInit failed");return 4;}trace("scePadInit ok");OrbisUserServiceInitializeParams up;memset(&up,0,sizeof(up));up.priority=ORBIS_KERNEL_PRIO_FIFO_LOWEST;if(sceUserServiceInitialize(&up)<0){trace("user service init failed");return 5;}int uid=-1;if(sceUserServiceGetInitialUser(&uid)<0){trace("get initial user failed");return 6;}int pad=scePadOpen(uid,ORBIS_PAD_PORT_TYPE_STANDARD,0,0);if(pad<0){trace("scePadOpen failed");return 7;}gPad=pad;trace("pad opened");
    listError="جاري تحميل موقع GTXMOD";uint32_t prev=0;bool run=true;refresh();gtxinstall::listInstalled(installed,nullptr);screen=6;present();trace("first screen presented");while(run){gPresentedThisLoop=false;OrbisPadData d;memset(&d,0,sizeof(d));if(scePadReadState(pad,&d)>=0){uint32_t cur=d.buttons,pressed=cur&~prev;prev=cur;
        if(screen==6){
            if(pressed&ORBIS_PAD_BUTTON_UP){installedSel=(installedSel+3)%4;present();}
            else if(pressed&ORBIS_PAD_BUTTON_DOWN){installedSel=(installedSel+1)%4;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(installedSel==0){codeMode=true;searchQuery.clear();searchArabic=false;searchUpper=true;searchCursor=0;appMessage.clear();screen=5;present();}else if(installedSel==1){installedAction=0;openInstalledList();}else if(installedSel==2){orbxChoice=0;screen=9;present();}else{completedMenuSel=0;screen=12;present();}}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){present();}
        }
        else if(screen==7){
            if(pressed&ORBIS_PAD_BUTTON_UP){if(!installed.empty())installedSel=installedSel==0?(int)installed.size()-1:installedSel-1;present();}
            else if(pressed&ORBIS_PAD_BUTTON_DOWN){if(!installed.empty())installedSel=(installedSel+1)%(int)installed.size();present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(!installed.empty()){screen=8;present();loadInstalledPreview(true);present();}}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=installedListReturnScreen;installedSel=0;present();}
        }
        else if(screen==8){
            if(pressed&ORBIS_PAD_BUTTON_CIRCLE){delete gDeletePreview;gDeletePreview=nullptr;screen=7;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS&&installedSel>=0&&installedSel<(int)installed.size()){
                installResults.clear();installError.clear();bool removed=gtxinstall::removeInstalled(installed[(size_t)installedSel],installResults,&installError);delete gDeletePreview;gDeletePreview=nullptr;if(removed){installed.erase(installed.begin()+installedSel);if(installedSel>=(int)installed.size())installedSel=0;screen=7;}else{resultReturnScreen=7;resultIsDelete=true;screen=3;}present();
            }
        }
        else if(screen==11){
            if(pressed&ORBIS_PAD_BUTTON_LEFT||pressed&ORBIS_PAD_BUTTON_RIGHT||pressed&ORBIS_PAD_BUTTON_UP||pressed&ORBIS_PAD_BUTTON_DOWN){saveChoice=1-saveChoice;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE||(pressed&ORBIS_PAD_BUTTON_CROSS&&saveChoice==0)){
                if(!pendingDownloadPath.empty())unlink(pendingDownloadPath.c_str());installResults.push_back({"اختيار المستخدم: عدم حفظ الملف",true});
                rmdir("/data/GTXMOD/downloads");gtxinstall::listInstalled(installed,nullptr);pendingDownloadPath.clear();pendingDownloadCallNames.clear();resultReturnScreen=6;resultIsDelete=false;screen=3;present();
            }else if(pressed&ORBIS_PAD_BUTTON_CROSS&&saveChoice==1){
                std::string saveError;bool saved=saveCompletedDownload(pendingDownloadPath,pendingDownloadId,pendingDownloadName,pendingDownloadImage,pendingDownloadFileName,pendingDownloadCallNames,&saveError);
                installResults.push_back({saved?"حفظ الملف داخل المودات المكتملة":"تعذر حفظ نسخة الملف",saved});if(!saved&&installError.empty())installError=saveError;
                rmdir("/data/GTXMOD/downloads");gtxinstall::listInstalled(installed,nullptr);pendingDownloadPath.clear();pendingDownloadCallNames.clear();resultReturnScreen=6;resultIsDelete=false;screen=3;present();
            }
        }
        else if(screen==12){
            if(pressed&ORBIS_PAD_BUTTON_UP){completedMenuSel=(completedMenuSel+2)%3;present();}
            else if(pressed&ORBIS_PAD_BUTTON_DOWN){completedMenuSel=(completedMenuSel+1)%3;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=6;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(completedMenuSel==0){completedAction=0;completedSel=0;completedDetailChoice=0;loadCompletedMods();screen=13;present();}else if(completedMenuSel==1){openCompletedInstalledList();}else{completedAction=1;completedSel=0;loadCompletedMods();screen=13;present();}}
        }
        else if(screen==13){
            if(pressed&ORBIS_PAD_BUTTON_UP){if(!completedMods.empty())completedSel=completedSel==0?(int)completedMods.size()-1:completedSel-1;present();}
            else if(pressed&ORBIS_PAD_BUTTON_DOWN){if(!completedMods.empty())completedSel=(completedSel+1)%(int)completedMods.size();present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(!completedMods.empty()){completedDetailChoice=0;screen=14;present();}}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=12;present();}
        }
        else if(screen==14){
            if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=13;present();}
            else if(completedAction==0&&(pressed&(ORBIS_PAD_BUTTON_LEFT|ORBIS_PAD_BUTTON_RIGHT|ORBIS_PAD_BUTTON_UP|ORBIS_PAD_BUTTON_DOWN))){completedDetailChoice=1-completedDetailChoice;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(completedAction==0){if(completedDetailChoice==0)beginInstallCompleted();else{callNameSel=0;screen=16;present();}}else{deleteCompletedChoice=0;screen=15;present();}}
        }
        else if(screen==15){
            if(pressed&ORBIS_PAD_BUTTON_LEFT||pressed&ORBIS_PAD_BUTTON_RIGHT||pressed&ORBIS_PAD_BUTTON_UP||pressed&ORBIS_PAD_BUTTON_DOWN){deleteCompletedChoice=1-deleteCompletedChoice;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=14;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(deleteCompletedChoice==1)deleteCompletedSelection();else{screen=14;present();}}
        }
        else if(screen==16){
            if(pressed&ORBIS_PAD_BUTTON_UP){if(completedSel>=0&&completedSel<(int)completedMods.size()&&!completedMods[(size_t)completedSel].callNames.empty()){const int n=(int)completedMods[(size_t)completedSel].callNames.size();callNameSel=callNameSel==0?n-1:callNameSel-1;}present();}
            else if(pressed&ORBIS_PAD_BUTTON_DOWN){if(completedSel>=0&&completedSel<(int)completedMods.size()&&!completedMods[(size_t)completedSel].callNames.empty()){const int n=(int)completedMods[(size_t)completedSel].callNames.size();callNameSel=(callNameSel+1)%n;}present();}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=14;present();}
        }
        else if(screen==0){
            if(pressed&ORBIS_PAD_BUTTON_L1){searchQuery.clear();category=(category+(int)gtxcatalog::categoryCount-1)%(int)gtxcatalog::categoryCount;sel=0;focus=1;media=0;rebuildShown();preloadVisiblePreviews();present();}
            else if(pressed&ORBIS_PAD_BUTTON_R1){searchQuery.clear();category=(category+1)%(int)gtxcatalog::categoryCount;sel=0;focus=1;media=0;rebuildShown();preloadVisiblePreviews();present();}
            else if(focus==1&&(pressed&ORBIS_PAD_BUTTON_LEFT)){if(sel>0)--sel;media=0;loadPreview(false);present();}
            else if(focus==1&&(pressed&ORBIS_PAD_BUTTON_RIGHT)){if(sel+1<(int)shown.size())++sel;media=0;loadPreview(false);present();}
            else if(focus==1&&(pressed&ORBIS_PAD_BUTTON_L2)){media=0;loadPreview(false);present();}
            else if(focus==1&&(pressed&ORBIS_PAD_BUTTON_R2)){media=1;present();}
            else if(pressed&ORBIS_PAD_BUTTON_TRIANGLE){refresh();}
            else if(pressed&ORBIS_PAD_BUTTON_SQUARE){savedCategory=category;savedSel=sel;savedFocus=focus;savedSearchQuery=searchQuery;searchQuery.clear();searchArabic=true;screen=5;searchCursor=0;present();}
            else if(focus==1&&(pressed&ORBIS_PAD_BUTTON_CROSS)){if(!shown.empty()){screen=1;detailsImage=0;loadDetailsImage(true);appMessage.clear();present();}}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){present();}
        }
        else if(screen==1){if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=0;delete gDetailsPreview;gDetailsPreview=nullptr;present();}else if(pressed&ORBIS_PAD_BUTTON_LEFT){detailsImage--;loadDetailsImage(true);present();}else if(pressed&ORBIS_PAD_BUTTON_RIGHT){detailsImage++;loadDetailsImage(true);present();}else if(pressed&ORBIS_PAD_BUTTON_CROSS)beginInstall();}
        else if(screen==3&&(pressed&ORBIS_PAD_BUTTON_CIRCLE)){screen=resultReturnScreen;resultReturnScreen=6;present();}
        else if(screen==9){
            if(pressed&ORBIS_PAD_BUTTON_LEFT){orbxChoice=0;present();}
            else if(pressed&ORBIS_PAD_BUTTON_RIGHT){orbxChoice=1;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){screen=6;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){if(orbxChoice==0)beginOrbxInstall();else{screen=6;present();}}
        }
        else if(screen==4){if(pressed&ORBIS_PAD_BUTTON_TRIANGLE)refresh();else if(pressed&ORBIS_PAD_BUTTON_CIRCLE)run=false;}
        else if(screen==5){
            int cnt=searchKeyCount(),rows=(cnt+searchCols-1)/searchCols;
            int r=searchCursor/searchCols,c=searchCursor%searchCols,idx=searchCursor;
            if(pressed&ORBIS_PAD_BUTTON_DOWN){r=(r+1)%rows;idx=r*searchCols+c;if(idx>=cnt)idx=cnt-1;searchCursor=idx;present();}
            else if(pressed&ORBIS_PAD_BUTTON_UP){r=(r-1+rows)%rows;idx=r*searchCols+c;if(idx>=cnt)idx=cnt-1;searchCursor=idx;present();}
            else if(pressed&ORBIS_PAD_BUTTON_RIGHT){c=(c+1)%searchCols;idx=r*searchCols+c;if(idx>=cnt)idx=cnt-1;searchCursor=idx;present();}
            else if(pressed&ORBIS_PAD_BUTTON_LEFT){c=(c-1+searchCols)%searchCols;idx=r*searchCols+c;if(idx>=cnt)idx=cnt-1;searchCursor=idx;present();}
            else if(pressed&ORBIS_PAD_BUTTON_CROSS){searchQuery+=searchKey(searchCursor);appMessage.clear();present();}
            else if(pressed&ORBIS_PAD_BUTTON_TRIANGLE){if(!searchQuery.empty()){searchQuery.pop_back();appMessage.clear();present();}}
            else if(pressed&ORBIS_PAD_BUTTON_SQUARE){if(codeMode){beginInstallByCode();}else{savedSearchQuery=searchQuery;screen=0;category=savedCategory;sel=savedSel;focus=savedFocus;rebuildShown();if(shown.empty())listError="خطأ لم يتم العثور على المود";else listError.clear();loadPreview(false);}present();}
            else if(pressed&ORBIS_PAD_BUTTON_CIRCLE){searchQuery=savedSearchQuery;if(codeMode){screen=6;}else{screen=0;category=savedCategory;sel=savedSel;focus=savedFocus;rebuildShown();loadPreview(false);}present();}
        }
    }if(!gPresentedThisLoop){if(gWallpaper|| (screen==0&&hasAnimatedPreview()))present();else usleep(16000);}}
    scePadClose(pad);if(httpReady)gtxhttp::shutdown();trace("normal shutdown");if(bootLog){fclose(bootLog);bootLog=nullptr;}return 0;
}

void gtxUiKeepalive(){(void)&header;(void)&animatedBG;(void)&proHeader;(void)&proCard;}
