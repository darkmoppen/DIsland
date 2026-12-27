#pragma once
#include <array>
#include <string>

namespace di::launcher {
inline constexpr int slotCount=6;
struct Action{const wchar_t* id;const wchar_t* label;const wchar_t* glyph;};
inline constexpr Action actions[]={
 {L"focus",L"Focus timer",L"\uE916"},{L"screenshot",L"Screenshot",L"\uE722"},
 {L"lock",L"Lock",L"\uE72E"},{L"sleep",L"Sleep",L"\uE708"},
 {L"explorer",L"File Explorer",L"\uE8B7"},{L"calculator",L"Calculator",L"\uE8EF"}
};
inline constexpr int actionCount=static_cast<int>(std::size(actions));
inline const Action* lookup(const std::wstring& id){
 for(auto& a:actions)if(id==a.id)return &a;
 return nullptr;
}
inline std::wstring appValue(const std::wstring& path){return path.empty()?std::wstring{}:L"app:"+path;}
inline std::wstring appPath(const std::wstring& id){return id.compare(0,4,L"app:")==0?id.substr(4):L"";}
inline bool known(const std::wstring& id){return lookup(id)||!appPath(id).empty();}
template<class Pins>
inline bool pinned(const Pins& pins,const std::wstring& id){
 for(auto& pin:pins)if(pin==id)return true;
 return false;
}
template<class Pins>
inline int firstEmpty(const Pins& pins){
 for(int i=0;i<static_cast<int>(pins.size());++i)if(pins[i]==L"none")return i;
 return -1;
}
inline std::wstring defaultId(int slot){
 return slot>=0&&slot<actionCount?actions[slot].id:L"none";
}
inline std::wstring resolve(int slot,const std::wstring& saved,const std::wstring& legacy){
 if(!saved.empty())return known(saved)?saved:L"none";
 if(slot>=0&&slot<3&&!legacy.empty())return appValue(legacy);
 return defaultId(slot);
}
}
