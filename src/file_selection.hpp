#pragma once
#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace di {
class FileSelection {
 std::set<std::wstring> paths_;
public:
 bool contains(const std::wstring& path) const{return paths_.contains(path);}
 bool empty() const{return paths_.empty();}
 size_t size() const{return paths_.size();}
 void clear(){paths_.clear();}
 void toggle(const std::wstring& path){if(!paths_.erase(path))paths_.insert(path);}
 void replace(const std::vector<std::wstring>& paths){paths_={paths.begin(),paths.end()};}
 void retain(const std::vector<std::wstring>& paths){
  std::set<std::wstring> eligible(paths.begin(),paths.end());
  std::erase_if(paths_,[&](const auto& p){return !eligible.contains(p);});
 }
 std::vector<std::wstring> dragPaths(const std::wstring& anchor,const std::vector<std::wstring>& ordered) const{
  if(std::find(ordered.begin(),ordered.end(),anchor)==ordered.end())return {};
  if(!contains(anchor))return {anchor};
  std::vector<std::wstring> result;std::set<std::wstring> seen;
  for(const auto& p:ordered)if(contains(p)&&seen.insert(p).second)result.push_back(p);
  return result;
 }
};
struct SelectionRect{float left,top,right,bottom;};
inline SelectionRect selectionRect(float x,float y,float dx,float dy){
 return {std::min(x,dx),std::min(y,dy),std::max(x,dx),std::max(y,dy)};
}
inline bool selectionIntersects(SelectionRect a,SelectionRect b){
 return a.left<b.right&&a.right>b.left&&a.top<b.bottom&&a.bottom>b.top;
}
inline bool keepTransferCollapsed(bool dropCompleted,bool copyEffect){return dropCompleted&&copyEffect;}
}
