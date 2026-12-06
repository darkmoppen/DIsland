struct TimedWord{double sec;size_t offset;};
struct Line{double sec;std::wstring text;std::vector<TimedWord> words{};};
inline std::optional<double> lyricTimestamp(const std::wstring& stamp){
 auto colon=stamp.find(L':');if(colon==stamp.npos||colon==0)return {};
 try{size_t a=0,b=0;double m=std::stod(stamp.substr(0,colon),&a),s=std::stod(stamp.substr(colon+1),&b);
  if(a==colon&&b==stamp.size()-colon-1&&std::isfinite(m)&&std::isfinite(s)&&m>=0&&s>=0&&s<60)return 60*m+s;
 }catch(...){}return {};
}
inline std::vector<Line> parseLrc(const std::wstring& source){
 std::vector<Line> out;std::wistringstream input(source);std::wstring row;double offset=0;
 while(std::getline(input,row)){if(!row.empty()&&row.back()==L'\r')row.pop_back();
  if(row.starts_with(L"[offset:")){try{auto n=std::stod(row.substr(8));if(std::isfinite(n))offset=n/1000.;}catch(...){}continue;}
  size_t p=0;std::vector<double> times;
  while(p<row.size()&&row[p]==L'['){auto e=row.find(L']',p);if(e==row.npos)break;auto t=lyricTimestamp(row.substr(p+1,e-p-1));if(!t)break;times.push_back(*t);p=e+1;}
  if(times.empty())continue;
  Line line{times.front(),L""};while(p<row.size()){
   if(row[p]==L'<'){auto e=row.find(L'>',p);if(e!=row.npos){auto t=lyricTimestamp(row.substr(p+1,e-p-1));if(t){if(line.words.empty()||*t>=line.words.back().sec)line.words.push_back({*t,line.text.size()});p=e+1;continue;}}}
   line.text+=row[p++];
  }
  for(double t:times){auto copy=line;copy.sec=t;for(auto& word:copy.words)word.sec+=t-times.front();out.push_back(std::move(copy));}
 }
 for(auto& l:out){l.sec=std::max(0.,l.sec+offset);for(auto& w:l.words)w.sec=std::max(0.,w.sec+offset);}
 std::stable_sort(out.begin(),out.end(),[](auto& a,auto& b){return a.sec<b.sec;});return out;
}
