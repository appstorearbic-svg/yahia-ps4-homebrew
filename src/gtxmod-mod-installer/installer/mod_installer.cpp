#include "mod_installer.hpp"
#include "rar_extract.hpp"
#include "../third_party/miniz/miniz.h"
#include <algorithm>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <un7zip.h>

#ifndef GTX_ORBX_ROOT
#define GTX_ORBX_ROOT "/data/orbx"
#endif
#ifndef GTX_DATA_ROOT
#define GTX_DATA_ROOT "/data/GTXMOD"
#endif

namespace gtxinstall {
struct Rule { std::string name, source, destination, mode, xmlLine; };
struct Planned { mz_uint index; std::string destination, stage, backup; bool existed; };
static void say(StatusCallback cb, void *ctx, const char *s) { if(cb)cb(s,ctx); }
static void result(std::vector<Result> &r,const char *s,bool ok) { r.push_back({s,ok}); }
static bool dirExists(const char *p){struct stat st;return stat(p,&st)==0&&S_ISDIR(st.st_mode);}
static bool fileExists(const std::string &p){struct stat st;return stat(p.c_str(),&st)==0&&S_ISREG(st.st_mode);}
static bool mkdirs(const std::string &path){
    if(path.empty()||path.size()>1024||path.find("..")!=std::string::npos)return false;
    std::string p; p.reserve(path.size());
    for(size_t i=0;i<path.size();++i){p.push_back(path[i]);if(path[i]=='/'&&p.size()>1){if(mkdir(p.c_str(),0777)<0&&errno!=EEXIST)return false;}}
    if(mkdir(p.c_str(),0777)<0&&errno!=EEXIST)return false;return true;
}
static bool copyFile(const std::string &src,const std::string &dst){
    FILE *in=fopen(src.c_str(),"rb");if(!in)return false;
    std::string tmp=dst+".gtxmod-copy.tmp";unlink(tmp.c_str());FILE *out=fopen(tmp.c_str(),"wb");if(!out){fclose(in);return false;}
    char b[64*1024];bool ok=true;for(;;){size_t n=fread(b,1,sizeof(b),in);if(n&&fwrite(b,1,n,out)!=n){ok=false;break;}if(n<sizeof(b)){if(ferror(in))ok=false;break;}}
    if(ok&&fflush(out)!=0)ok=false;if(ok&&fsync(fileno(out))<0)ok=false;
    if(fclose(in)!=0)ok=false;if(fclose(out)!=0)ok=false;
    if(ok&&rename(tmp.c_str(),dst.c_str())<0)ok=false;if(!ok)unlink(tmp.c_str());return ok;
}
static bool readFile(const std::string &path,std::string &out,size_t max){
    FILE *f=fopen(path.c_str(),"rb");if(!f)return false;out.clear();char b[8192];bool ok=true;
    for(;;){size_t n=fread(b,1,sizeof(b),f);if(n){if(out.size()+n>max){ok=false;break;}out.append(b,n);}if(n<sizeof(b)){if(ferror(f))ok=false;break;}}
    fclose(f);return ok;
}
static bool safeParent(const std::string &s){
    if(s.empty()||s.size()>80||s=="."||s=="..")return false;
    for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;
    return true;
}
static std::string actualPath(const std::string &relative){
    const std::string prefix="data/orbx";
    if(relative.compare(0,prefix.size(),prefix)!=0)return std::string();
    return std::string(GTX_ORBX_ROOT)+relative.substr(prefix.size());
}
static bool safeZipName(const std::string &n){
    if(n.empty()||n.size()>512||n[0]=='/'||n.find('\\')!=std::string::npos||n.find(':')!=std::string::npos)return false;
    size_t pos=0;while(pos<n.size()){size_t slash=n.find('/',pos);std::string part=n.substr(pos,slash==std::string::npos?n.size()-pos:slash-pos);if(part==".."||part==".")return false;if(slash==std::string::npos)break;pos=slash+1;}return true;
}
static bool endsWith(const std::string &s,const char *suffix){size_t n=strlen(suffix);return s.size()>=n&&s.compare(s.size()-n,n,suffix)==0;}
static std::string stamp(){time_t now=time(nullptr);struct tm t;localtime_r(&now,&t);char b[40];strftime(b,sizeof(b),"%Y%m%d_%H%M%S",&t);return b;}
static bool uniqueBackupDirectory(std::string &out){
    std::string root=std::string(GTX_DATA_ROOT)+"/backups";if(!mkdirs(root))return false;
    for(int i=0;i<100;i++){
        std::string candidate=root+"/"+stamp()+"_"+std::to_string((long)getpid())+"_"+std::to_string(i);
        if(mkdir(candidate.c_str(),0777)==0){out=candidate;return true;}
        if(errno!=EEXIST)return false;
    }
    return false;
}
static bool hasXmlLine(const std::string &xml,const std::string &line){
    size_t p=0;while(p<xml.size()){size_t e=xml.find('\n',p);std::string s=xml.substr(p,e==std::string::npos?xml.size()-p:e-p);if(!s.empty()&&s[s.size()-1]=='\r')s.pop_back();size_t a=s.find_first_not_of(" \t");if(a!=std::string::npos&&s.substr(a)==line)return true;if(e==std::string::npos)break;p=e+1;}return false;
}
static bool atomicWrite(const std::string &path,const std::string &data){
    std::string tmp=path+".gtxmod.tmp";unlink(tmp.c_str());int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);if(fd<0)return false;size_t off=0;bool ok=true;
    while(off<data.size()){ssize_t n=write(fd,data.data()+off,data.size()-off);if(n<0&&errno==EINTR)continue;if(n<=0){ok=false;break;}off+=(size_t)n;}
    if(ok&&fsync(fd)<0)ok=false;if(close(fd)<0)ok=false;if(ok&&rename(tmp.c_str(),path.c_str())<0)ok=false;if(!ok)unlink(tmp.c_str());return ok;
}
static std::string trimLine(std::string s){while(!s.empty()&&(s.back()=='\r'||s.back()==' '||s.back()=='\t'))s.pop_back();size_t p=s.find_first_not_of(" \t");return p==std::string::npos?std::string():s.substr(p);}
static bool installOrbxPlugin(const std::string &asset,std::vector<Result> &results,std::string *error){
    const std::string pluginDir="/data/GoldHEN/plugins",pluginPath=pluginDir+"/orbx.prx",iniPath="/data/GoldHEN/plugins.ini",pluginLine="/data/GoldHEN/plugins/orbx.prx",section="[CUSA00419]";
    if(!mkdirs(pluginDir)){if(error)*error="تعذر إنشاء مجلد GoldHEN/plugins";result(results,"إنشاء مجلد GoldHEN/plugins",false);return false;}
    mz_zip_archive zip;memset(&zip,0,sizeof(zip));if(!mz_zip_reader_init_file(&zip,asset.c_str(),0)){if(error)*error="تعذر فتح prx.zip";result(results,"فتح prx.zip",false);return false;}
    int index=mz_zip_reader_locate_file(&zip,"orbx.prx",nullptr,0);mz_zip_archive_file_stat st;bool extracted=false;
    if(index>=0&&mz_zip_reader_file_stat(&zip,(mz_uint)index,&st)&&!st.m_is_directory&&st.m_uncomp_size<=64ULL*1024*1024){std::string temp=pluginPath+".gtxmod.tmp";unlink(temp.c_str());if(mz_zip_reader_extract_to_file(&zip,(mz_uint)index,temp.c_str(),0)&&rename(temp.c_str(),pluginPath.c_str())==0)extracted=true;else unlink(temp.c_str());}
    mz_zip_reader_end(&zip);if(!extracted){if(error)*error="تعذر استخراج orbx.prx";result(results,"تثبيت orbx.prx",false);return false;}result(results,"تثبيت orbx.prx داخل GoldHEN/plugins",true);
    std::string raw;if(!readFile(iniPath,raw,4*1024*1024))raw.clear();const bool crlf=raw.find("\r\n")!=std::string::npos;const std::string nl=crlf?"\r\n":"\n";std::vector<std::string> lines;size_t p=0;while(p<=raw.size()){size_t e=raw.find('\n',p);lines.push_back(trimLine(raw.substr(p,e==std::string::npos?raw.size()-p:e-p)));if(e==std::string::npos)break;p=e+1;}
    size_t sectionAt=lines.size(),sectionEnd=lines.size();for(size_t i=0;i<lines.size();++i){if(lines[i]==section){sectionAt=i;sectionEnd=lines.size();for(size_t j=i+1;j<lines.size();++j)if(!lines[j].empty()&&lines[j][0]=='['){sectionEnd=j;break;}break;}}
    bool hasPlugin=false;if(sectionAt<lines.size())for(size_t i=sectionAt+1;i<sectionEnd;++i)if(lines[i]==pluginLine){hasPlugin=true;break;}
    if(sectionAt==lines.size()){if(!raw.empty()&&raw[raw.size()-1]!='\n')raw+=nl;if(!raw.empty())raw+=nl;raw+=section+nl+pluginLine+nl;}
    else if(!hasPlugin){size_t insertAt=sectionAt+1;while(insertAt<sectionEnd&&lines[insertAt].empty())++insertAt;lines.insert(lines.begin()+insertAt,pluginLine);raw.clear();for(size_t i=0;i<lines.size();++i){raw+=lines[i];raw+=nl;}}
    if(!atomicWrite(iniPath,raw)){if(error)*error="تم تثبيت orbx.prx لكن تعذر تحديث plugins.ini";result(results,"تحديث plugins.ini",false);return false;}result(results,"إضافة orbx.prx إلى CUSA00419",true);return true;
}
static std::string registryPath(){return std::string(GTX_DATA_ROOT)+"/installed.db";}
static std::string cleanField(std::string s){for(char &c:s)if(c=='\t'||c=='\r'||c=='\n')c=' ';return s;}
static bool appendInstalled(const std::string&id,const std::vector<Planned>&planned,const std::vector<std::string>&xmlLines){
    if(!mkdirs(GTX_DATA_ROOT))return false;FILE*f=fopen(registryPath().c_str(),"ab");if(!f)return false;
    fprintf(f,"MOD\t%s\n",cleanField(id).c_str());for(const Planned&p:planned){fprintf(f,"PATH\t%s\n",cleanField(p.destination).c_str());if(!p.backup.empty())fprintf(f,"BACKUP\t%s\t%s\n",cleanField(p.destination).c_str(),cleanField(p.backup).c_str());}for(const std::string&l:xmlLines)fprintf(f,"XML\t%s\n",cleanField(l).c_str());fprintf(f,"END\n");bool ok=fflush(f)==0;fclose(f);return ok;
}
bool orbxReady(std::string *reason){
    std::string root=GTX_ORBX_ROOT;std::string gta=root+"/gta";std::string dlc=gta+"/dlclist.xml";std::string rpf=gta+"/rpf";
    if(!dirExists(root.c_str())||!dirExists(gta.c_str())||!dirExists(rpf.c_str())||!fileExists(dlc)){if(reason)*reason="لم يتم العثور على ORBX أو مسارات GTA المطلوبة: /data/orbx/gta";return false;}return true;
}
bool installOrbx(const std::string &zipPath,StatusCallback status,ProgressCallback progress,void *context,std::vector<Result> &results,std::string *error){
    results.clear();if(error)error->clear();say(status,context,"فتح ملف محرك ORBX");
    mz_zip_archive zip;memset(&zip,0,sizeof(zip));if(!mz_zip_reader_init_file(&zip,zipPath.c_str(),0)){if(error)*error="تعذر فتح ملف ORBX أو أن الملف تالف";result(results,"فتح ملف ORBX",false);return false;}
    const mz_uint count=mz_zip_reader_get_num_files(&zip);mz_uint extracted=0;uint64_t totalBytes=0,currentBytes=0;
    for(mz_uint i=0;i<count;i++){mz_zip_archive_file_stat st;std::string n;if(mz_zip_reader_file_stat(&zip,i,&st)){n=st.m_filename;if(!st.m_is_directory&&safeZipName(n)&&n.compare(0,5,"orbx/")==0)totalBytes+=(uint64_t)st.m_uncomp_size;}}
    if(progress&&!progress(0,totalBytes,context)){mz_zip_reader_end(&zip);if(error)*error="تم إلغاء تثبيت ORBX";return false;}
    for(mz_uint i=0;i<count;i++){
        mz_zip_archive_file_stat st;if(!mz_zip_reader_file_stat(&zip,i,&st)||st.m_is_directory)continue;
        std::string name=st.m_filename;if(!safeZipName(name)||name.compare(0,5,"orbx/")!=0)continue;
        std::string relative=name.substr(5);if(relative.empty())continue;
        std::string dest=std::string(GTX_ORBX_ROOT)+"/"+relative;
        if(dest.find("/../")!=std::string::npos||dest.compare(dest.size()>3?dest.size()-3:0,3,"/..") == 0){mz_zip_reader_end(&zip);if(error)*error="مسار غير آمن داخل ملف ORBX";result(results,"فحص مسارات ORBX",false);return false;}
        std::string parent=dest.substr(0,dest.find_last_of('/'));if(!mkdirs(parent)){mz_zip_reader_end(&zip);if(error)*error="تعذر إنشاء مجلدات ORBX";result(results,"إنشاء مجلدات ORBX",false);return false;}
        std::string temp=dest+".gtxorbx.tmp";unlink(temp.c_str());
        if(st.m_uncomp_size>1024ULL*1024*1024||!mz_zip_reader_extract_to_file(&zip,i,temp.c_str(),0)){unlink(temp.c_str());mz_zip_reader_end(&zip);if(error)*error="فشل استخراج ملف من ORBX";result(results,"استخراج ملفات ORBX",false);return false;}
        unlink(dest.c_str());if(rename(temp.c_str(),dest.c_str())<0){unlink(temp.c_str());mz_zip_reader_end(&zip);if(error)*error="فشل نقل ملف ORBX إلى وجهته";result(results,"نقل ملفات ORBX",false);return false;}
        currentBytes+=(uint64_t)st.m_uncomp_size;++extracted;if((extracted%100)==0)say(status,context,"جاري استخراج ملفات محرك ORBX");
        if(progress&&!progress(currentBytes,totalBytes,context)){mz_zip_reader_end(&zip);if(error)*error="تم إلغاء تثبيت ORBX";return false;}
    }
    mz_zip_reader_end(&zip);if(!extracted){if(error)*error="ملف ORBX لا يحتوي مجلد orbx صالحاً";result(results,"العثور على ملفات ORBX",false);return false;}
    const std::string replacement="/app0/assets/orbx/dlclist.xml";
    const std::string installedXml=std::string(GTX_ORBX_ROOT)+"/gta/dlclist.xml";
    say(status,context,"استبدال ملف dlclist.xml القديم");
    if(!fileExists(replacement)||!copyFile(replacement,installedXml)){if(error)*error="تعذر استبدال ملف dlclist.xml بالنسخة الجديدة";result(results,"استبدال dlclist.xml",false);return false;}
    result(results,"استبدال dlclist.xml",true);
    say(status,context,"تثبيت إضافة ORBX داخل GoldHEN");
    if(!installOrbxPlugin("/app0/assets/orbx/prx.zip",results,error))return false;
    result(results,"تثبيت محرك ORBX",true);return true;
}
static bool removeTree(const std::string&root){DIR*d=opendir(root.c_str());if(!d)return true;struct dirent*e;bool ok=true;while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;std::string p=root+"/"+e->d_name;struct stat st;if(stat(p.c_str(),&st)!=0)continue;if(S_ISDIR(st.st_mode)){if(!removeTree(p)||rmdir(p.c_str())!=0)ok=false;}else if(unlink(p.c_str())!=0)ok=false;}closedir(d);return ok&&rmdir(root.c_str())==0;}
static std::string lowerAscii(std::string s){for(char&c:s)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');return s;}
static bool knownPayload(const std::string&name){const std::string lower=lowerAscii(name);static const char*exts[]={".rpf",".meta",".omt",".dat",".xml",".ytd",".ydr",".yft",".ymap",".ybn",".ymt",".awc",".rel",".bik",".img",".gfx"};for(const char*e:exts)if(endsWith(lower,e))return true;return false;}
static void collectTree(const std::string&root,const std::string&rel,std::vector<std::string>&files){std::string dir=rel.empty()?root:root+"/"+rel;DIR*d=opendir(dir.c_str());if(!d)return;struct dirent*e;while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;std::string child=rel.empty()?e->d_name:rel+"/"+e->d_name;std::string p=root+"/"+child;struct stat st;if(stat(p.c_str(),&st)!=0)continue;if(S_ISDIR(st.st_mode))collectTree(root,child,files);else if(S_ISREG(st.st_mode))files.push_back(child);}closedir(d);}
static std::string cleanArchiveRelative(std::string p){for(char&c:p)if(c=='\\')c='/';while(!p.empty()&&p[0]=='/')p.erase(0,1);size_t z=p.find("zip/");if(z==0)p=p.substr(4);if(p.compare(0,5,"orbx/")==0)p=p.substr(5);return p;}
static std::string smartNormalizePath(std::string p){for(char&c:p)if(c=='\\')c='/';while(!p.empty()&&p[0]=='/')p.erase(0,1);p=lowerAscii(p);bool stripped=true;while(stripped){stripped=false;static const char*prefixes[]={"zip/","data/orbx/","orbx/","data/"};for(const char*prefix:prefixes){const size_t n=strlen(prefix);if(p.compare(0,n,prefix)==0){p.erase(0,n);stripped=true;break;}}}return p;}
static bool smartHasExplicitGtaPath(const std::string&path){return path.compare(0,4,"gta/")==0||path.find("/gta/")!=std::string::npos;}
static bool smartAux(const std::string&lower){static const char*x[]={".txt",".jpg",".jpeg",".png",".gif",".bmp",".ini",".md",".nfo",".html",".htm",".url",".pdf",".json",".cfg",".log",".zip",".rar",".7z",".exe"};for(const char*e:x)if(endsWith(lower,e))return true;return false;}
static bool smartSpecial(const std::string&lower){static const char*n[]={"dlc.rpf","vehicles.rpf","scaleform_platform_ps4.rpf","font_lib_efigs_ps4.gfx","rockstar_logos.bik","dlclist.xml"};for(const char*v:n)if(lower==v)return true;return false;}
static bool smartRelocateTree(const std::string&root,std::vector<Result>&results,std::string*error,StatusCallback status,void*context){
    std::vector<std::string> orbxFiles;collectTree(GTX_ORBX_ROOT,"",orbxFiles);
    if(orbxFiles.empty()){if(error)*error="تعذر فحص الملفات داخل ORBX لإيجاد المسارات المطابقة";result(results,"فحص ملفات ORBX للتوجيه الذكي",false);return false;}
    std::map<std::string,std::vector<std::string>> byBase;
    for(const std::string&rel:orbxFiles){size_t slash=rel.find_last_of('/');std::string base=rel.substr(slash==std::string::npos?0:slash+1);byBase[lowerAscii(base)].push_back(rel);}
    for(auto&entry:byBase)std::sort(entry.second.begin(),entry.second.end());
    std::vector<std::string> files;collectTree(root,"",files);
    std::vector<std::pair<std::string,std::string>> moves;
    std::map<std::string,std::string> plannedTargets;
    std::vector<std::string> unknown;
    for(const std::string&raw:files){
        const std::string lower=lowerAscii(raw);if(smartAux(lower))continue;
        size_t slash=raw.find_last_of('/');const std::string base=raw.substr(slash==std::string::npos?0:slash+1);const std::string baseLower=lowerAscii(base);
        if(baseLower.find('.')==std::string::npos||smartSpecial(baseLower))continue;
        const std::string source=root+"/"+raw;const std::string normalized=smartNormalizePath(raw);
        auto match=byBase.find(baseLower);
        if(match!=byBase.end()){
            std::vector<std::string> hinted;
            for(const std::string&candidate:match->second){
                const std::string candidatePath=smartNormalizePath(candidate);
                const bool exact=normalized==candidatePath;
                const bool suffix=normalized.size()>candidatePath.size()&&normalized.compare(normalized.size()-candidatePath.size(),candidatePath.size(),candidatePath)==0&&normalized[normalized.size()-candidatePath.size()-1]=='/';
                if(exact||suffix)hinted.push_back(candidate);
            }
            std::string selected;
            if(hinted.size()==1)selected=hinted[0];
            else if(hinted.size()>1){
                size_t longest=0;std::vector<std::string> best;
                for(const std::string&candidate:hinted){const size_t n=smartNormalizePath(candidate).size();if(n>longest){longest=n;best.clear();}if(n==longest)best.push_back(candidate);}
                if(best.size()==1)selected=best[0];
            }
            if(selected.empty()&&!smartHasExplicitGtaPath(normalized)){
                size_t shallowest=static_cast<size_t>(-1);std::vector<std::string> best;
                for(const std::string&candidate:match->second){const std::string path=smartNormalizePath(candidate);const size_t depth=static_cast<size_t>(std::count(path.begin(),path.end(),'/'));if(depth<shallowest){shallowest=depth;best.clear();}if(depth==shallowest)best.push_back(candidate);}
                if(best.size()==1)selected=best[0];
            }
            if(selected.empty()){
                if(smartHasExplicitGtaPath(normalized))continue;
                std::string options;for(const std::string&candidate:match->second){if(!options.empty())options+=" | ";options+=candidate;}
                unknown.push_back(base+" (اختيارات متعددة: "+options+")");continue;
            }
            if(smartNormalizePath(selected)==normalized)continue;
            const std::string target=root+"/"+selected;
            if(target==source)continue;
            auto prior=plannedTargets.find(target);
            if(prior!=plannedTargets.end()||fileExists(target)||dirExists(target.c_str())){unknown.push_back(base+" (تعارض مسار)");continue;}
            plannedTargets[target]=source;moves.push_back(std::make_pair(source,target));continue;
        }
        if(knownPayload(baseLower)&&smartHasExplicitGtaPath(normalized))continue;
        unknown.push_back(base);
    }
    if(!unknown.empty()){
        std::string list;for(size_t i=0;i<unknown.size();++i){if(i)list+=", ";list+=unknown[i];}
        if(error)*error="لم يتم العثور على مسار آمن لهذه الملفات داخل ORBX: "+list;
        for(const std::string&name:unknown){const std::string message="ملف غير معروف أو مساره ملتبس: "+name;result(results,message.c_str(),false);}
        return false;
    }
    for(const auto&move:moves){
        const std::string&source=move.first;const std::string&target=move.second;const size_t slash=target.find_last_of('/');
        if(slash==std::string::npos||!mkdirs(target.substr(0,slash))||fileExists(target)||dirExists(target.c_str())||!copyFile(source,target)){
            if(error)*error="تعذر توجيه ملف إلى مساره داخل ORBX؛ لم يُحذف الملف الأصلي";result(results,"تنفيذ التوجيه الذكي",false);return false;
        }
        if(unlink(source.c_str())!=0){unlink(target.c_str());if(error)*error="تعذر تنظيف نسخة الملف بعد التوجيه؛ لم يكتمل التثبيت";result(results,"تنظيف الملف بعد التوجيه الذكي",false);return false;}
        const size_t sourceSlash=source.find_last_of('/');const std::string base=source.substr(sourceSlash==std::string::npos?0:sourceSlash+1);const std::string targetRel=target.substr(root.size()+1);const std::string message="توجيه ذكي: "+base+" -> /data/orbx/"+targetRel;
        result(results,message.c_str(),true);say(status,context,message.c_str());
    }
    return true;
}
static size_t enableOrbxLoadFlags(std::string &text,bool &changed){
    static const char*keys[]={"Allow_load_gxt2_files","Allow_load_dlc_gxt2_files","Allow_load_gfx_files"};bool found[3]={false,false,false};std::string out;size_t p=0;
    while(p<text.size()){size_t e=text.find('\n',p);std::string line=text.substr(p,e==std::string::npos?text.size()-p:e-p);size_t eq=line.find('=');
        if(eq!=std::string::npos){std::string key=trimLine(line.substr(0,eq));for(size_t i=0;i<3;++i)if(key==keys[i]){found[i]=true;size_t start=eq+1;while(start<line.size()&&(line[start]==' '||line[start]=='\t'))++start;size_t end=start;while(end<line.size()&&line[end]!=' '&&line[end]!='\t'&&line[end]!='\r'&&line[end]!='#'&&line[end]!=';')++end;if(lowerAscii(line.substr(start,end-start))=="false"){line.replace(start,end-start,"true");changed=true;}break;}}
        out+=line;if(e==std::string::npos)break;out.push_back('\n');p=e+1;
    }
    text.swap(out);size_t count=0;for(size_t i=0;i<3;++i)if(found[i])++count;return count;
}
static bool genericInstallTree(const std::string&root,const std::string&modId,StatusCallback status,void*context,std::vector<Result>&results,std::string*error){
    std::vector<std::string> files;collectTree(root,"",files);std::vector<Planned> planned;std::vector<std::string> xmlLines;
    for(const std::string&raw:files){if(endsWith(lowerAscii(raw),".txt"))continue;std::string rel=cleanArchiveRelative(raw),base=rel.substr(rel.find_last_of('/')==std::string::npos?0:rel.find_last_of('/')+1),lowerBase=lowerAscii(base);if(!knownPayload(base))continue;std::string destination;
        if(lowerBase=="dlc.rpf"){size_t slash=rel.find_last_of('/');if(slash==std::string::npos)continue;size_t previous=slash==0?std::string::npos:rel.find_last_of('/',slash-1);size_t parentStart=previous==std::string::npos?0:previous+1;std::string parent=rel.substr(parentStart,slash-parentStart);if(!safeParent(parent))continue;destination=std::string(GTX_ORBX_ROOT)+"/gta/rpf/dlc_addon/"+parent+"/dlc.rpf";xmlLines.push_back("<Item>/data/orbx/gta/rpf/dlc_addon/"+parent+"/</Item>");}
        else if(lowerBase=="font_lib_efigs_ps4.gfx")destination=std::string(GTX_ORBX_ROOT)+"/gta/gfx/font_lib_efigs_ps4.gfx";
        else if(lowerBase=="scaleform_platform_ps4.rpf")destination=std::string(GTX_ORBX_ROOT)+"/gta/rpf/data/cdimages/scaleform_platform_ps4.rpf";
        else if(lowerBase=="vehicles.rpf")destination=std::string(GTX_ORBX_ROOT)+"/gta/rpf/levels/gta5/vehicles.rpf";
        else if(lowerBase=="rockstar_logos.bik")destination=std::string(GTX_ORBX_ROOT)+"/gta/rockstar_logos.bik";
        else {size_t gta=rel.find("gta/");std::string inside=gta==std::string::npos?rel:rel.substr(gta);destination=std::string(GTX_ORBX_ROOT)+"/"+inside;}
        bool duplicate=false;for(const Planned&p:planned)if(p.destination==destination)duplicate=true;if(duplicate)continue;Planned p;p.destination=destination;p.existed=fileExists(destination);p.stage=root+"/"+raw;planned.push_back(p);
    }
    if(planned.empty()){if(error){*error="لم يتم العثور على ملفات مود معروفة في الملفات التي تم تجهيزها";size_t shown=0;for(const std::string&f:files){if(shown>=4)break;if(shown==0)*error+="؛ الملفات التي تم تجهيزها: ";if(shown)*error+=" | ";*error+=f.substr(0,100);++shown;}if(shown==0)*error+="؛ لم تصل ملفات إلى مجلد التجهيز";}result(results,"فحص ملفات المود",false);return false;}
    const std::string fontPath=std::string(GTX_ORBX_ROOT)+"/gta/gfx/font_lib_efigs_ps4.gfx",scaleformPath=std::string(GTX_ORBX_ROOT)+"/gta/rpf/data/cdimages/scaleform_platform_ps4.rpf";bool needsGraphicsFlags=false;for(const Planned&p:planned)if(p.destination==fontPath||p.destination==scaleformPath)needsGraphicsFlags=true;
    std::string xmlPath=std::string(GTX_ORBX_ROOT)+"/gta/dlclist.xml",oldXml,newXml;if(!xmlLines.empty()&&!readFile(xmlPath,oldXml,16*1024*1024)){if(error)*error="تعذر قراءة dlclist.xml";return false;}newXml=oldXml;if(!xmlLines.empty()){size_t close=newXml.rfind("</Paths>");if(close==std::string::npos){if(error)*error="لم يتم العثور على </Paths> في dlclist.xml";return false;}std::string add;for(const std::string&l:xmlLines)if(!hasXmlLine(newXml,l))add+="\t\t"+l+"\n";newXml.insert(close,add);}
    std::string backupDir;for(const Planned&p:planned)if(p.existed){if(!uniqueBackupDirectory(backupDir)){if(error)*error="تعذر إنشاء مجلد النسخ الاحتياطية";return false;}break;}
    for(size_t i=0;i<planned.size();++i)if(planned[i].existed){planned[i].backup=backupDir+"/"+std::to_string(i)+".bak";if(!copyFile(planned[i].destination,planned[i].backup)){removeTree(backupDir);if(error)*error="تعذر حفظ النسخة الأصلية قبل الاستبدال";result(results,"حفظ النسخة الاحتياطية",false);return false;}}
    size_t installedCount=0;auto rollback=[&](){bool restored=true;for(size_t i=0;i<installedCount;++i){if(planned[i].existed){if(planned[i].backup.empty()||!copyFile(planned[i].backup,planned[i].destination))restored=false;}else if(unlink(planned[i].destination.c_str())!=0&&errno!=ENOENT)restored=false;}if(!backupDir.empty()&&restored)removeTree(backupDir);return restored;};
    for(Planned&p:planned){std::string parent=p.destination.substr(0,p.destination.find_last_of('/'));if(!mkdirs(parent)||!copyFile(p.stage,p.destination)){rollback();if(error)*error="فشل نقل ملف المود إلى مساره؛ تمت إعادة الملفات الأصلية";result(results,"نقل ملفات المود",false);return false;}++installedCount;std::string message="استبدال "+p.destination;result(results,message.c_str(),true);}
    const std::string orbxIniPath=std::string(GTX_ORBX_ROOT)+"/orbx.ini";std::string oldOrbxIni;bool orbxIniChanged=false;
    if(needsGraphicsFlags){std::string newOrbxIni;if(!readFile(orbxIniPath,oldOrbxIni,4*1024*1024)){rollback();if(error)*error="تعذر قراءة /data/orbx/orbx.ini لتفعيل تحميل ملفات GFX";result(results,"قراءة إعدادات ORBX",false);return false;}newOrbxIni=oldOrbxIni;bool changed=false;size_t found=enableOrbxLoadFlags(newOrbxIni,changed);if(found!=3){rollback();if(error)*error="لم يتم العثور على أسطر Allow_load_gxt2_files وAllow_load_dlc_gxt2_files وAllow_load_gfx_files كاملة داخل orbx.ini";result(results,"فحص إعدادات تحميل GXT2 وGFX",false);return false;}if(changed){if(!atomicWrite(orbxIniPath,newOrbxIni)){rollback();if(error)*error="تعذر تحديث قيم التحميل داخل orbx.ini";result(results,"تحديث إعدادات ORBX",false);return false;}orbxIniChanged=true;}result(results,changed?"تفعيل إعدادات تحميل GXT2 وGFX":"إعدادات تحميل GXT2 وGFX مفعّلة مسبقًا",true);}
    if(!xmlLines.empty()&&!atomicWrite(xmlPath,newXml)){if(orbxIniChanged)atomicWrite(orbxIniPath,oldOrbxIni);rollback();if(error)*error="تعذر تحديث dlclist.xml؛ تمت إعادة الملفات الأصلية";return false;}if(!xmlLines.empty())result(results,"تحديث dlclist.xml",true);if(!appendInstalled(modId,planned,xmlLines)){if(orbxIniChanged)atomicWrite(orbxIniPath,oldOrbxIni);rollback();if(!xmlLines.empty())atomicWrite(xmlPath,oldXml);if(error)*error="تم التثبيت لكن تعذر حفظ السجل؛ تمت إعادة الملفات الأصلية";return false;}result(results,"تثبيت ملفات المود",true);return true;
}
static bool extractZipTree(mz_zip_archive&zip,const std::string&root){const mz_uint n=mz_zip_reader_get_num_files(&zip);for(mz_uint i=0;i<n;++i){mz_zip_archive_file_stat st;if(!mz_zip_reader_file_stat(&zip,i,&st)||st.m_is_directory||!safeZipName(st.m_filename))continue;std::string out=root+"/"+st.m_filename,parent=out.substr(0,out.find_last_of('/'));if(!mkdirs(parent)||!mz_zip_reader_extract_to_file(&zip,i,out.c_str(),0))return false;}return true;}

static bool looksRar(const std::string&path){FILE*f=fopen(path.c_str(),"rb");if(!f)return false;unsigned char sig[7]={0};size_t n=fread(sig,1,7,f);fclose(f);return n>=4&&sig[0]==0x52&&sig[1]==0x61&&sig[2]==0x72&&sig[3]==0x21;}
static bool extractRarTree(const std::string&path,const std::string&root,std::string*error){return extractRarArchive(path,root,error);}
static bool looks7z(const std::string&path){FILE*f=fopen(path.c_str(),"rb");if(!f)return false;unsigned char sig[6]={0};size_t n=fread(sig,1,6,f);fclose(f);return n==6&&sig[0]==0x37&&sig[1]==0x7A&&sig[2]==0xBC&&sig[3]==0xAF&&sig[4]==0x27&&sig[5]==0x1C;}
bool installDirectFile(const std::string&filePath,const std::string&fileName,const std::string&modId,StatusCallback status,void*context,std::vector<Result>&results,std::string*error){
    results.clear();if(error)error->clear();std::string why;
    say(status,context,"فحص الملف المباشر");if(!orbxReady(&why)){if(error)*error=why;result(results,"العثور على ORBX",false);return false;}result(results,"العثور على ORBX",true);
    struct stat st;if(stat(filePath.c_str(),&st)!=0||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>1024LL*1024*1024){if(error)*error="الملف المباشر غير صالح أو حجمه أكبر من الحد المسموح";result(results,"فحص الملف المباشر",false);return false;}
    bool simpleName=!fileName.empty();for(unsigned char c:fileName)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'))simpleName=false;
    if(!safeZipName(fileName)||fileName.find('/')!=std::string::npos||!simpleName||!knownPayload(fileName)){if(error)*error="اسم الملف أو امتداده غير مدعوم";result(results,"فحص امتداد الملف",false);return false;}
    if(!safeParent(modId)){if(error)*error="معرّف المود غير صالح لإنشاء مسار التثبيت";result(results,"فحص معرّف المود",false);return false;}
    const std::string expanded=std::string(GTX_DATA_ROOT)+"/staging/direct_"+modId;
    removeTree(expanded);if(!mkdirs(expanded)){if(error)*error="تعذر إنشاء مجلد تجهيز الملف المباشر";return false;}
    const std::string lowerName=lowerAscii(fileName);
    std::string relative;
    if(lowerName=="dlc.rpf")relative=modId+"/dlc.rpf";
    else if(lowerName=="vehicles.rpf"||lowerName=="rockstar_logos.bik")relative=fileName;
    else relative="gta/"+fileName;
    const std::string staged=expanded+"/"+relative;
    const std::string parent=staged.substr(0,staged.find_last_of('/'));
    if(!mkdirs(parent)||!copyFile(filePath,staged)){removeTree(expanded);if(error)*error="تعذر تجهيز الملف المباشر للتثبيت";result(results,"تجهيز الملف المباشر",false);return false;}
    say(status,context,"نقل الملف المباشر إلى مساره داخل ORBX");
    const bool ok=genericInstallTree(expanded,modId,status,context,results,error);
    removeTree(expanded);return ok;
}
bool installZip(const std::string &zipPath,const std::string &modId,StatusCallback status,void *context,std::vector<Result> &results,std::string *error){
    results.clear();if(error)error->clear();std::string why;
    say(status,context,"فحص مسارات ORBX");if(!orbxReady(&why)){if(error)*error=why;result(results,"العثور على ORBX",false);return false;}result(results,"العثور على ORBX",true);
    const bool is7z=endsWith(zipPath,".7z")||endsWith(zipPath,".7Z")||looks7z(zipPath);
    const bool isRar=endsWith(zipPath,".rar")||endsWith(zipPath,".RAR")||looksRar(zipPath);
    const std::string expanded=std::string(GTX_DATA_ROOT)+"/staging/archive_"+((modId.empty()||modId.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos)?"mod":modId);
    removeTree(expanded);if(!mkdirs(expanded)){if(error)*error="تعذر إنشاء مجلد فك الأرشيف";return false;}
    bool unpacked=false;
    if(isRar){say(status,context,"فك ملف RAR");unpacked=extractRarTree(zipPath,expanded,&why);}
    else if(is7z){say(status,context,"فك ملف 7z");unpacked=un7z_ExtractArchive(zipPath.c_str(),expanded.c_str(),nullptr,0x80000)==SZ_OK;}
    else {say(status,context,"فك ملف ZIP وفحص المجلدات الداخلية");mz_zip_archive scan;memset(&scan,0,sizeof(scan));if(mz_zip_reader_init_file(&scan,zipPath.c_str(),0)){unpacked=extractZipTree(scan,expanded);mz_zip_reader_end(&scan);}}
    if(!unpacked){removeTree(expanded);if(error)*error=isRar&&!why.empty()?why:(is7z?"تعذر فك ملف 7z أو أن الملف تالف":"تعذر فك ملف ZIP أو أن الملف تالف");result(results,"فك الأرشيف",false);return false;}
    say(status,context,"فحص ذكي للملفات الغريبة داخل ORBX");
    if(!smartRelocateTree(expanded,results,error,status,context)){removeTree(expanded);return false;}
    bool genericOk=genericInstallTree(expanded,modId,status,context,results,error);removeTree(expanded);return genericOk;
}
bool listInstalled(std::vector<InstalledMod>&out,std::string*){
    out.clear();FILE*f=fopen(registryPath().c_str(),"rb");char line[2048];InstalledMod cur;bool open=false;
    if(f){
    while(fgets(line,sizeof(line),f)){size_t n=strlen(line);while(n&&(line[n-1]=='\n'||line[n-1]=='\r'))line[--n]=0;std::string s(line);if(s.compare(0,4,"MOD\t")==0){if(open)out.push_back(cur);cur=InstalledMod();cur.id=s.substr(4);open=true;}else if(open&&s.compare(0,5,"NAME\t")==0)cur.name=s.substr(5);else if(open&&s.compare(0,6,"IMAGE\t")==0)cur.image=s.substr(6);else if(open&&s=="OFFLINE\t1")cur.installedFromSaved=true;else if(open&&s.compare(0,5,"PATH\t")==0)cur.paths.push_back(s.substr(5));else if(open&&s.compare(0,7,"BACKUP\t")==0){size_t tab=s.find('\t',7);if(tab!=std::string::npos){Backup b;b.destination=s.substr(7,tab-7);b.backupPath=s.substr(tab+1);cur.backups.push_back(b);}}else if(open&&s.compare(0,4,"XML\t")==0)cur.xmlLines.push_back(s.substr(4));else if(open&&s=="END"){out.push_back(cur);cur=InstalledMod();open=false;}}
    if(open)out.push_back(cur);fclose(f);}
    std::string xml;const std::string xmlPath=std::string(GTX_ORBX_ROOT)+"/gta/dlclist.xml";const std::string prefix="<Item>/data/orbx/gta/rpf/dlc_addon/";
    if(readFile(xmlPath,xml,16*1024*1024)){
        size_t p=0;while((p=xml.find(prefix,p))!=std::string::npos){size_t a=p+prefix.size(),b=xml.find("/</Item>",a);if(b==std::string::npos)break;std::string parent=xml.substr(a,b-a);if(safeParent(parent)){std::string path=std::string(GTX_ORBX_ROOT)+"/gta/rpf/dlc_addon/"+parent+"/dlc.rpf";bool known=false;for(const auto&m:out)for(const auto&x:m.paths)if(x==path)known=true;if(!known){InstalledMod m;m.id=parent;m.name=parent;m.paths.push_back(path);m.xmlLines.push_back(xml.substr(p,b+8-p));out.push_back(m);}}p=b+8;}
    }
    std::vector<InstalledMod> newest;std::vector<std::string> seenPaths;for(size_t ri=out.size();ri>0;--ri){const InstalledMod&m=out[ri-1];bool duplicate=false;for(const std::string&p:m.paths)for(const std::string&s:seenPaths)if(p==s)duplicate=true;if(!duplicate){newest.push_back(m);for(const std::string&p:m.paths)seenPaths.push_back(p);}}std::reverse(newest.begin(),newest.end());out.swap(newest);return true;
}
bool setInstalledPostMetadata(const std::string&id,const std::string&name,const std::string&image,std::string*error,bool installedFromSaved){
    if(id.empty()||id.find_first_of("\t\r\n")!=std::string::npos){if(error)*error="معرّف المنشور غير صالح لحفظ بياناته";return false;}
    std::string raw;if(!readFile(registryPath(),raw,16*1024*1024)){if(error)*error="تعذر قراءة سجل المودات المثبتة";return false;}
    std::string out;out.reserve(raw.size()+name.size()+image.size()+64);size_t p=0;bool target=false,updated=false;
    while(p<=raw.size()){
        size_t e=raw.find('\n',p);std::string line=raw.substr(p,e==std::string::npos?raw.size()-p:e-p);
        if(line.compare(0,4,"MOD\t")==0)target=line.substr(4)==id;
        if(target&&(line.compare(0,5,"NAME\t")==0||line.compare(0,6,"IMAGE\t")==0||line.compare(0,8,"OFFLINE\t")==0)){}
        else if(target&&line=="END"){out+="NAME\t"+cleanField(name)+"\n";out+="IMAGE\t"+cleanField(image)+"\n";out+=std::string("OFFLINE\t")+(installedFromSaved?"1\n":"0\n");out+=line;updated=true;}
        else out+=line;
        if(e==std::string::npos)break;out+='\n';p=e+1;
    }
    if(!updated){if(error)*error="لم يتم العثور على سجل المنشور بعد التثبيت";return false;}
    if(!atomicWrite(registryPath(),out)){if(error)*error="تعذر حفظ اسم وصورة المنشور في السجل";return false;}
    return true;
}
static std::string trimXmlLine(std::string s){while(!s.empty()&&(s.back()=='\r'||s.back()==' '||s.back()=='\t'))s.pop_back();size_t p=s.find_first_not_of(" \t");return p==std::string::npos?std::string():s.substr(p);}
static bool removeXmlLines(const std::string&path,const std::vector<std::string>&lines){
    std::vector<std::string> targets;for(const std::string&l:lines){std::string t=trimXmlLine(l);if(!t.empty())targets.push_back(t);}if(targets.empty())return false;
    std::string raw;if(!readFile(path,raw,16*1024*1024))return false;std::string out;size_t p=0;while(p<=raw.size()){size_t e=raw.find('\n',p);std::string line=raw.substr(p,e==std::string::npos?raw.size()-p:e-p);std::string cmp=trimXmlLine(line);bool drop=false;for(const std::string&t:targets){if(cmp==t||(cmp.find("<Item>")!=std::string::npos&&cmp.find("</Item>")!=std::string::npos&&cmp.find(t)!=std::string::npos)){drop=true;break;}}if(!drop){out+=line;if(e!=std::string::npos)out+='\n';}if(e==std::string::npos)break;p=e+1;}return atomicWrite(path,out);
}
static bool xmlLineForDlcPath(const std::string&path,std::string&line){
    const std::string prefix=std::string(GTX_ORBX_ROOT)+"/gta/rpf/dlc_addon/",suffix="/dlc.rpf";
    if(path.compare(0,prefix.size(),prefix)!=0||path.size()<=prefix.size()+suffix.size()||path.compare(path.size()-suffix.size(),suffix.size(),suffix)!=0)return false;
    std::string parent=path.substr(prefix.size(),path.size()-prefix.size()-suffix.size());if(!safeParent(parent))return false;
    line="<Item>/data/orbx/gta/rpf/dlc_addon/"+parent+"/</Item>";return true;
}
static bool removeRegistryRecord(const InstalledMod&mod,std::string*error){
    std::string raw;if(!readFile(registryPath(),raw,16*1024*1024)){if(error)*error="تعذر قراءة سجل المودات بعد الحذف";return false;}
    std::string out,block;bool skip=false,found=false;size_t p=0;
    while(p<=raw.size()){
        size_t e=raw.find('\n',p);std::string line=raw.substr(p,e==std::string::npos?raw.size()-p:e-p);
        if(line.compare(0,4,"MOD\t")==0){if(!block.empty()&&!skip)out+=block;block=line+"\n";skip=line.substr(4)==mod.id;}
        else if(!block.empty()){
            block+=line;if(e!=std::string::npos)block+='\n';
            if(line=="END"){if(skip)found=true;else out+=block;block.clear();skip=false;}
        }else if(e!=std::string::npos){out+=line;out+='\n';}
        if(e==std::string::npos)break;p=e+1;
    }
    if(!block.empty()){if(skip)found=true;else out+=block;}
    if(!found)return true;
    if(!atomicWrite(registryPath(),out)){if(error)*error="تعذر تحديث سجل المودات بعد إزالة المنشور";return false;}
    return true;
}
bool removeInstalled(const InstalledMod&mod,std::vector<Result>&results,std::string*error){
    results.clear();if(error)error->clear();if(mod.paths.empty()&&mod.xmlLines.empty()){if(error)*error="لا توجد مسارات محفوظة لهذا المود؛ لم يتم تنفيذ حذف وهمي";result(results,"العثور على مسارات المود المسجلة",false);return false;}bool ok=true;std::vector<std::string> xmlLines=mod.xmlLines;
    const std::string backupPrefix=std::string(GTX_DATA_ROOT)+"/backups/";
    std::vector<std::string> paths;for(const std::string&p:mod.paths){bool duplicate=false;for(const std::string&seen:paths)if(seen==p)duplicate=true;if(!duplicate)paths.push_back(p);}
    for(const std::string&p:paths){std::string derived;if(xmlLineForDlcPath(p,derived))xmlLines.push_back(derived);const std::string root=std::string(GTX_ORBX_ROOT)+"/";if(p.compare(0,root.size(),root)!=0||p.find("..")!=std::string::npos||p.find('\\')!=std::string::npos){ok=false;result(results,"مسار غير مسموح",false);continue;}
        std::string backupPath;for(const Backup&b:mod.backups)if(b.destination==p){backupPath=b.backupPath;break;}
        if(!backupPath.empty()){
            if(backupPath.compare(0,backupPrefix.size(),backupPrefix)!=0||backupPath.find("..")!=std::string::npos||backupPath.find('\\')!=std::string::npos||!fileExists(backupPath)){ok=false;result(results,"تعذر العثور على النسخة الاحتياطية",false);continue;}
            if(!copyFile(backupPath,p)){ok=false;result(results,"استعادة النسخة الأصلية",false);continue;}
            if(unlink(backupPath.c_str())!=0){ok=false;result(results,"حذف النسخة الاحتياطية المستعادة",false);continue;}
            std::string backupDir=backupPath.substr(0,backupPath.find_last_of('/'));rmdir(backupDir.c_str());result(results,"استعادة النسخة الأصلية",true);
        }else if(unlink(p.c_str())==0||errno==ENOENT){std::string parent=p.substr(0,p.find_last_of('/'));rmdir(parent.c_str());result(results,"حذف ملف المود أو أنه محذوف مسبقاً",true);}else{ok=false;result(results,"حذف ملف المود",false);}
    }
    if(ok&&!xmlLines.empty()){std::string xml=std::string(GTX_ORBX_ROOT)+"/gta/dlclist.xml";if(removeXmlLines(xml,xmlLines))result(results,"حذف أسطر DLC",true);else{ok=false;result(results,"حذف أسطر DLC",false);}}
    if(ok&&!removeRegistryRecord(mod,error)){ok=false;result(results,"إزالة سجل المنشور",false);}else if(ok)result(results,"إزالة سجل المنشور",true);
    if(!ok&&error&&error->empty())*error="تعذر حذف بعض ملفات المود؛ راجع نتيجة كل مسار قبل إعادة المحاولة";return ok;
}
}
