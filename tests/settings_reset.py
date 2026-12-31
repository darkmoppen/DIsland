"""Run from a VS x64 tools prompt in the repository root."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

src = Path("src/win.hpp").read_text(encoding="utf8")
config = src[src.index("struct Config {"):src.index("inline bool fullscreen()")]
main = Path("src/main.cpp").read_text(encoding="utf8")
assert 'cfg.num(L"lyrics",1,0,1)' in main
assert 'cfg.num(L"centeredPanels",0,0,1)' in main
with TemporaryDirectory() as folder:
    test = Path(folder, "reset.cpp")
    test.write_text(r"""
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <algorithm>
#include <map>
#include <optional>
#include <filesystem>
#include <fstream>
#include <vector>
std::wstring configdir(){return std::filesystem::current_path().wstring();}
""" + config + r"""
int main(){
 Config c;
 assert(c.put(L"lyrics",0)&&c.put(L"centeredPanels",1));
 assert(c.num(L"lyrics",1,0,1)==0);
 assert(c.reset(L"lyrics")&&c.num(L"lyrics",1,0,1)==1);
 Config reopened;
 assert(reopened.num(L"lyrics",1,0,1)==1);
 assert(reopened.num(L"centeredPanels",0,0,1)==1);
 assert(reopened.reset(L"centeredPanels"));
 assert(Config{}.num(L"centeredPanels",0,0,1)==0);
}
""",encoding="utf8")
    subprocess.run(["cl","/nologo","/std:c++20","/utf-8","/EHsc","reset.cpp"],cwd=folder,check=True)
    subprocess.run([str(test.with_suffix(".exe"))],cwd=folder,check=True)
