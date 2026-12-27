#pragma once
#include <string>
#include <cstring>
namespace tora {
enum class Lang {en,tw,cn};
inline Lang language(const char* name){
    if(!name)return Lang::en;
    if(!std::strcmp(name,"tchinese")||!std::strcmp(name,"zh-TW")||!std::strcmp(name,"zh-Hant"))return Lang::tw;
    if(!std::strcmp(name,"schinese")||!std::strcmp(name,"zh-CN")||!std::strcmp(name,"zh-Hans"))return Lang::cn;
    return Lang::en;
}
inline std::string pick(Lang l,const std::string& en,const std::string& tw,const std::string& cn){
    return l==Lang::tw?tw:l==Lang::cn?cn:en;
}
}
