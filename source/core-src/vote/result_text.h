#pragma once
#include <string>
namespace tora {
inline std::string result(const std::string& label,int votes){
    return label+" \xC2\xB7 "+std::to_string(votes)+(votes==1?" vote":" votes");
}
inline std::string extended(int minutes,int votes){
    return result("Map extended by "+std::to_string(minutes)+(minutes==1?" minute":" minutes"),votes);
}
}
