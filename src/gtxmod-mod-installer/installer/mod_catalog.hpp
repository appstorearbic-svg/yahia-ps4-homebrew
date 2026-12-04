#pragma once
#include <string>
#include <vector>
namespace gtxcatalog {
struct CallName { std::string name,completion; };
struct Mod { std::string id,name,category,description,image,video,download,size,sortKey,code; std::vector<std::string> images; std::vector<CallName> callNames; };
extern const char *const categories[];
extern const size_t categoryCount;
std::string resolveUrl(const std::string &path);
bool fetchModByCode(const std::string &code,Mod &mod,std::string *error=nullptr);
bool fetchModsByIds(const std::vector<std::string> &ids,std::vector<Mod> &mods,std::string *error=nullptr);
}
