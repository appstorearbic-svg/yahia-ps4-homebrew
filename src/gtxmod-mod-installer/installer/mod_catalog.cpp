#include "mod_catalog.hpp"
#include "http_client.hpp"
#include "json.hpp"
#include <algorithm>

namespace gtxcatalog {
const char *const categories[]={"الكل","الأحدث","سيارات","طيارات","موطورات","قوارب","شخصيات","مابات","سكربتات"};
const size_t categoryCount=sizeof(categories)/sizeof(categories[0]);
static const char *BASE="https://gtxmod-ps4.pages.dev/";

std::string resolveUrl(const std::string &path){
    if(path.compare(0,7,"http://")==0||path.compare(0,8,"https://")==0){
        const std::string trusted="https://gtxmod-ps4.pages.dev/";
        if(path.compare(0,trusted.size(),trusted)==0 && path.find_first_of("\r\n") == std::string::npos)return path;
        const std::string primaryAssets="https://raw.githubusercontent.com/appstorearbic-svg/gtxmod-ps4/main/assets/mods/community/";
        const std::string secondaryAssets="https://raw.githubusercontent.com/ALAM3ABOAT/GTXMOD-MODS/main/assets/mods/community/";
        if((path.compare(0,primaryAssets.size(),primaryAssets)==0||path.compare(0,secondaryAssets.size(),secondaryAssets)==0)&&path.find_first_of("\r\n")==std::string::npos)return path;
        const std::string mediafire="https://www.mediafire.com/file/";
        if(path.compare(0,mediafire.size(),mediafire)==0 && path.find_first_of("\r\n") == std::string::npos)return path;
        return std::string();
    }
    if(path.empty()||path[0]=='/'||path.find("..")!=std::string::npos||path.find_first_of("\\\r\n")!=std::string::npos)return std::string();
    return std::string(BASE)+path;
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
    if(!gtxhttp::getText(std::string(BASE)+"api/mod-by-code?code="+code,body,&requestError)){
        if(error)*error=requestError.find("HTTP 404")!=std::string::npos?"لم يتم العثور على منشور بهذا الكود":requestError;
        return false;
    }
    gtxjson::Value root;std::string parseError;
    if(!gtxjson::parse(body,root,&parseError)||root.type!=gtxjson::Value::Object){
        if(error)*error="تعذر تحليل رد البحث عن الكود: "+parseError;
        return false;
    }
    const gtxjson::Value *ok=root.get("success");
    if(!ok||!ok->boolean(false)){
        const gtxjson::Value *message=root.get("message");
        if(error)*error=message?message->string("تعذر العثور على المنشور"):"تعذر العثور على المنشور";
        return false;
    }
    const gtxjson::Value *item=root.get("mod");
    if(!item||item->type!=gtxjson::Value::Object){if(error)*error="رد الموقع لا يحتوي على بيانات المنشور";return false;}
    auto field=[&](const char *key){const gtxjson::Value *v=item->get(key);return v?v->string():std::string();};
    Mod found;
    found.id=field("id");found.name=field("name");found.category=field("category");found.description=field("description");
    found.image=field("image");found.video=field("video");found.download=field("download");found.size=field("size");found.sortKey=field("createdAt");found.code=code;
    const gtxjson::Value *images=item->get("images");if(!images)images=item->get("gallery");
    if(images&&images->type==gtxjson::Value::Array)for(const gtxjson::Value &value:images->array){std::string url=value.string();if(!url.empty())found.images.push_back(url);}
    if(found.images.empty()&&!found.image.empty())found.images.push_back(found.image);
    if(found.image.empty()&&!found.images.empty())found.image=found.images[0];
    if(found.id.empty()||found.name.empty()||found.download.empty()){
        if(error)*error="بيانات المنشور ناقصة ولا يمكن تنزيله";
        return false;
    }
    if(found.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos||resolveUrl(found.download).empty()){
        if(error)*error="بيانات المنشور تحتوي على معرّف أو رابط تنزيل غير آمن";
        return false;
    }
    mod=found;
    return true;
}
}
