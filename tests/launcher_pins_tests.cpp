#include "../src/launcher_pins.hpp"
#include <array>
#include <cassert>

int main(){
 using namespace di::launcher;
 const std::wstring path=L"C:\\Program Files\\Café\\Editor.lnk";
 assert(resolve(0,L"",path)==appValue(path));
 assert(resolve(0,L"none",path)==L"none");
 assert(resolve(0,L"sleep",path)==L"sleep");
 assert(resolve(0,L"unknown",path)==L"none");
 assert(resolve(0,L"app:",path)==L"none");
 assert(resolve(0,L"",L"")==L"focus");
 assert(resolve(1,L"",L"")==L"screenshot");
 assert(resolve(2,L"",L"")==L"lock");
 assert(resolve(3,L"",L"")==L"sleep");
 assert(resolve(4,L"",L"")==L"explorer");
 assert(resolve(4,L"none",L"")==L"none");
 assert(resolve(5,L"",L"")==L"calculator");
 assert(resolve(5,L"none",L"")==L"none");
 assert(resolve(5,appValue(path),L"")==appValue(path));
 assert(resolve(-1,L"",L"")==L"none");
 assert(resolve(slotCount,L"",L"")==L"none");
 for(int i=0;i<actionCount;++i)assert(known(resolve(i,L"",L"")));
 assert(appPath(resolve(2,appValue(path),L""))==path);
 assert(appPath(L"lock").empty());
 assert(known(L"focus")&&known(appValue(path)));
 assert(!known(L"none")&&!known(L"app:")&&!known(L"missing"));
 assert(appValue(path).starts_with(L"app:"));
 assert(appValue(L"").empty());
 assert(!actions[0].label||actions[0].label[0]!=0);
 std::array<std::wstring,slotCount> pins{L"focus",L"none",appValue(path),L"sleep",L"none",L"lock"};
 assert(pinned(pins,L"focus")&&pinned(pins,appValue(path)));
 assert(!pinned(pins,L"screenshot"));
 assert(firstEmpty(pins)==1);
 pins[1]=L"screenshot";pins[4]=L"lock";
 assert(firstEmpty(pins)==-1);
}
