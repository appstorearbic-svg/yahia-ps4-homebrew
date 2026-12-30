#include <dirent.h>
static std::string decName(std::string n){size_t p;while((p=n.find("%20"))!=std::string::npos)n.replace(p,3," ");return n;}
static bool copyTree(const std::string&src,const std::string&dst){DIR*d=opendir(src.c_str());if(!d)return false;struct dirent*e;bool ok=true;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=src+"/"+n,t=dst+"/"+decName(n);struct stat st;
if(stat(s.c_str(),&st)!=0){ok=false;continue;}
if(S_ISDIR(st.st_mode)){if(!mkdirs(t)||!copyTree(s,t))ok=false;}else if(!copyFile(s,t))ok=false;}
closedir(d);return ok;}
static void installData(int reg,std::string&info){std::string base=std::string("/app0/assets/data/")+REG_ID[reg];DIR*d=opendir(base.c_str());if(!d)return;struct dirent*e;
while((e=readdir(d))!=NULL){std::string n=e->d_name;if(n=="."||n=="..")continue;std::string s=base+"/"+n;struct stat st;
if(stat(s.c_str(),&st)!=0||!S_ISDIR(st.st_mode))continue;std::string t="/data/"+decName(n);
if(mkdirs(t)&&copyTree(s,t))info+="\nDATA: "+t+" (COPIED)";else info+="\nDATA: "+t+" (FAILED)";}
closedir(d);}
