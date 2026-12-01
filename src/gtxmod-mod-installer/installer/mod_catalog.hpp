#pragma once
#include <string>
#include <vector>
namespace gtxcatalog {
struct Mod { std::string id,name,category,description,image,video,download,size,sortKey,code; std::vector<std::string> images; };
extern const char *const categories[];
extern const size_t categoryCount;
std::string resolveUrl(const std::string &path);
bool fetchModByCode(const std::string &code,Mod &mod,std::string *error=nullptr);
bool fetchModsByIds(const std::vector<std::string> &ids,std::vector<Mod> &mods,std::string *error=nullptr);
}
