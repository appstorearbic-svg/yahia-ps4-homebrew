#include "mod_catalog.hpp"
#include "http_client.hpp"
#include "json.hpp"
#include <algorithm>

namespace gtxcatalog {
const char *const categories[]={"الكل","الأحدث","سيارات","طيارات","موطورات","قوارب","شخصيات","مابات","سكربتات"};
const size_t categoryCount=sizeof(categories)/sizeof(categories[0]);
static const char *BASE="https://gtxmod-ps4.pages.dev/";

static std::string firstText(const gtxjson::Value &value,const char *const *keys,size_t count){
    for(size_t i=0;i<count;++i){const gtxjson::Value*v=value.get(keys[i]);if(v){std::string s=v->string();if(!s.empty())return s;}}
    return std::string();
}
static std::vector<std::string> completionValues(const gtxjson::Value &item){
    static const char*keys[]={"completion","completions","spawnCompletion","spawnCompletions","spawnText"};
    const gtxjson::Value*v=nullptr;for(const char*k:keys)if((v=item.get(k)))break;
    std::vector<std::string> out;if(!v)return out;
    if(v->type==gtxjson::Value::Array){for(const auto&x:v->array)out.push_back(x.string());}
    else if(v->type==gtxjson::Value::String)out.push_back(v->string());
    return out;
}
static void readCallNames(const gtxjson::Value &item,std::vector<CallName>&out){
    static const char*keys[]={"spawn","spawnNames","callNames","callName"};
    static const char*nameKeys[]={"name","spawn","model","callName","value"};
    static const char*completionKeys[]={"completion","complete","suffix","text","path"};
    const gtxjson::Value*source=nullptr;for(const char*k:keys)if((source=item.get(k)))break;
    if(!source)return;
    auto append=[&](const std::string&name,const std::string&completion){if(name.empty())return;for(const CallName&x:out)if(x.name==name)return;out.push_back({name,completion});};
    if(source->type==gtxjson::Value::Array){
        for(const gtxjson::Value&v:source->array){
            if(v.type==gtxjson::Value::String)append(v.string(),std::string());
            else if(v.type==gtxjson::Value::Object)append(firstText(v,nameKeys,sizeof(nameKeys)/sizeof(nameKeys[0])),firstText(v,completionKeys,sizeof(completionKeys)/sizeof(completionKeys[0])));
        }
    }else if(source->type==gtxjson::Value::String){
        std::string raw=source->string();size_t p=0;while(p<=raw.size()){size_t e=raw.find_first_of(",;\r\n",p);std::string name=raw.substr(p,e==std::string::npos?raw.size()-p:e-p);size_t a=name.find_first_not_of(" \t"),b=name.find_last_not_of(" \t");if(a!=std::string::npos)append(name.substr(a,b-a+1),std::string());if(e==std::string::npos)break;p=e+1;}
    }else if(source->type==gtxjson::Value::Object){
        for(const auto&entry:source->object)append(entry.first,entry.second.string());
    }
    std::vector<std::string> completions=completionValues(item);for(size_t i=0;i<out.size()&&i<completions.size();++i)if(out[i].completion.empty())out[i].completion=completions[i];
}

std::string resolveUrl(const std::string &path){
    std::string candidate=path;
    if(candidate.compare(0,2,"//")==0)candidate="https:"+candidate;
    if(candidate.compare(0,7,"http://")==0||candidate.compare(0,8,"https://")==0){
        const std::string trusted="https://gtxmod-ps4.pages.dev/";
        if(candidate.compare(0,trusted.size(),trusted)==0 && candidate.find_first_of("\r\n") == std::string::npos)return candidate;
        const std::string primaryAssets="https://raw.githubusercontent.com/appstorearbic-svg/gtxmod-ps4/main/assets/mods/community/";
        const std::string secondaryAssets="https://raw.githubusercontent.com/ALAM3ABOAT/GTXMOD-MODS/main/assets/mods/community/";
        if((candidate.compare(0,primaryAssets.size(),primaryAssets)==0||candidate.compare(0,secondaryAssets.size(),secondaryAssets)==0)&&candidate.find_first_of("\r\n")==std::string::npos)return candidate;
        const std::string mediafire="https://www.mediafire.com/file/";
        if(candidate.compare(0,mediafire.size(),mediafire)==0 && candidate.find_first_of("\r\n") == std::string::npos)return candidate;
        return std::string();
    }
    while(!candidate.empty()&&candidate[0]=='/')candidate.erase(0,1);
    if(candidate.empty()||candidate.find("..")!=std::string::npos||candidate.find_first_of("\\\r\n")!=std::string::npos)return std::string();
    return std::string(BASE)+candidate;
}

bool fetchModByCode(const std::string &input,Mod &mod,std::string *error){
    std::string code;
    for(size_t i=0;i<input.size();++i){
        unsigned char c=(unsigned char)input[i];
        if(c==' '||c=='\t'||c=='\r'||c=='\n')continue;
        if(c>='a'&&c<='z')c=(unsigned char)(c-'a'+'A');
        code.push_back((char)c);
    }
    if(code.size()<2||code.size()>15){if(error)*error="الكود لازم يكون من حرفين إلى 15 حرفاً أو رقماً";return false;}
    for(size_t i=0;i<code.size();++i){
        const char c=code[i];
        if(!((c>='A'&&c<='H')||(c>='J'&&c<='N')||(c>='P'&&c<='Z')||(c>='2'&&c<='9'))){
            if(error)*error="الكود يحتوي على حرف أو رقم غير صالح";
            return false;
        }
    }

    std::string body,requestError;
    if(!gtxhttp::getText(std::string(BASE)+"api/mod-codes",body,&requestError)){if(error)*error=requestError;return false;}
    gtxjson::Value codeRoot;std::string parseError;
    if(!gtxjson::parse(body,codeRoot,&parseError)||codeRoot.type!=gtxjson::Value::Object){if(error)*error="تعذر تحليل فهرس الأكواد: "+parseError;return false;}
    const gtxjson::Value *ok=codeRoot.get("success"),*all=codeRoot.get("codes");
    if(!ok||!ok->boolean(false)||!all||all->type!=gtxjson::Value::Object){const gtxjson::Value *message=codeRoot.get("message");if(error)*error=message?message->string("تعذر تحميل فهرس أكواد المنشورات"):"تعذر تحميل فهرس أكواد المنشورات";return false;}
    std::string postId,source;const char *sources[]={"static","community"};
    for(const char *candidate:sources){const gtxjson::Value *entries=all->get(candidate);if(!entries||entries->type!=gtxjson::Value::Object)continue;for(const auto &entry:entries->object){if(entry.second.string()==code){postId=entry.first;source=candidate;break;}}if(!postId.empty())break;}
    if(postId.empty()){if(error)*error="لم يتم العثور على منشور بهذا الكود";return false;}
    const std::string dataPath=source=="community"?"api/community":"mods.json";
    if(!gtxhttp::getText(std::string(BASE)+dataPath,body,&requestError)){if(error)*error=requestError;return false;}
    gtxjson::Value dataRoot;parseError.clear();
    if(!gtxjson::parse(body,dataRoot,&parseError)){if(error)*error="تعذر تحليل بيانات المنشور: "+parseError;return false;}
    const gtxjson::Value *items=&dataRoot;if(source=="community")items=dataRoot.get("mods");
    if(!items||items->type!=gtxjson::Value::Array){if(error)*error="رد الموقع لا يحتوي على قائمة المنشورات المتوقعة";return false;}
    for(const gtxjson::Value &item:items->array){
        if(item.type!=gtxjson::Value::Object)continue;
        auto field=[&](const char *key){const gtxjson::Value *v=item.get(key);return v?v->string():std::string();};
        if(field("id")!=postId)continue;
        Mod found;found.id=postId;found.name=field("name");found.category=field("category");found.description=field("description");
        found.image=field("cover");if(found.image.empty())found.image=field("image");found.video=field("video");found.download=field("download");found.size=field("size");
        found.sortKey=field("createdAt");if(found.sortKey.empty())found.sortKey=field("created");if(found.sortKey.empty())found.sortKey=field("date");found.code=code;
        readCallNames(item,found.callNames);
        const gtxjson::Value *images=item.get("images");if(!images)images=item.get("gallery");
        if(images&&images->type==gtxjson::Value::Array)for(const gtxjson::Value &value:images->array){std::string url=value.string();if(!url.empty())found.images.push_back(url);}
        if(found.images.empty()&&!found.image.empty())found.images.push_back(found.image);
        if(found.image.empty()&&!found.images.empty())found.image=found.images[0];
        if(found.id.empty()||found.name.empty()||found.download.empty()){if(error)*error="بيانات المنشور ناقصة ولا يمكن تنزيله";return false;}
        if(found.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos||resolveUrl(found.download).empty()){if(error)*error="بيانات المنشور تحتوي على معرّف أو رابط تنزيل غير آمن";return false;}
        mod=found;return true;
    }
    if(error)*error="الكود موجود لكن بيانات المنشور لم تعد متاحة";
    return false;
}

bool fetchModsByIds(const std::vector<std::string> &ids,std::vector<Mod> &mods,std::string *error){
    mods.clear();if(ids.empty())return true;
    const char *paths[]={"api/community","mods.json"};std::string lastError;
    for(const char *path:paths){
        std::vector<std::string> missing;
        for(const std::string &id:ids){bool found=false;for(const Mod &m:mods)if(m.id==id)found=true;if(!found)missing.push_back(id);}
        if(missing.empty())break;
        std::string body,requestError;
        if(!gtxhttp::getText(std::string(BASE)+path,body,&requestError)){lastError=requestError;continue;}
        gtxjson::Value root;std::string parseError;
        if(!gtxjson::parse(body,root,&parseError)){lastError="تعذر تحليل بيانات المنشورات المثبتة: "+parseError;continue;}
        const gtxjson::Value *items=&root;if(std::string(path)=="api/community")items=root.get("mods");
        if(!items||items->type!=gtxjson::Value::Array){lastError="رد الموقع لا يحتوي على قائمة المنشورات المتوقعة";continue;}
        for(const gtxjson::Value &item:items->array){
            if(item.type!=gtxjson::Value::Object)continue;
            auto field=[&](const char *key){const gtxjson::Value *v=item.get(key);return v?v->string():std::string();};
            const std::string id=field("id");bool wanted=false;for(const std::string &candidate:missing)if(candidate==id){wanted=true;break;}
            if(!wanted)continue;
            Mod m;m.id=id;m.name=field("name");m.category=field("category");m.description=field("description");m.image=field("cover");if(m.image.empty())m.image=field("image");m.video=field("video");m.download=field("download");m.size=field("size");m.sortKey=field("createdAt");if(m.sortKey.empty())m.sortKey=field("created");if(m.sortKey.empty())m.sortKey=field("date");readCallNames(item,m.callNames);
            const gtxjson::Value *images=item.get("images");if(!images)images=item.get("gallery");if(images&&images->type==gtxjson::Value::Array)for(const gtxjson::Value &v:images->array){std::string u=v.string();if(!u.empty())m.images.push_back(u);}if(m.images.empty()&&!m.image.empty())m.images.push_back(m.image);
            if(!m.name.empty())mods.push_back(m);
        }
    }
    if(mods.empty()&&!lastError.empty()){if(error)*error=lastError;return false;}
    return true;
}
}
