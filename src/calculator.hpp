#pragma once
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>

namespace di::calc {
struct Result {bool ok=false;double value=0;std::wstring display;};
struct Unit {std::wstring_view names;int group;double scale;double offset=0;};
inline constexpr Unit units[]={
 {L"m meter meters metre metres",1,1},{L"km kilometer kilometers kilometre kilometres",1,1000},
 {L"cm centimeter centimeters centimetre centimetres",1,.01},{L"mm millimeter millimeters",1,.001},
 {L"in inch inches \"",1,.0254},{L"ft foot feet '",1,.3048},{L"yd yard yards",1,.9144},{L"mi mile miles",1,1609.344},
 {L"kg kilogram kilograms",2,1},{L"g gram grams",2,.001},{L"mg milligram milligrams",2,1e-6},
 {L"lb lbs pound pounds",2,.45359237},{L"oz ounce ounces",2,.028349523125},{L"t tonne tonnes",2,1000},
 {L"s sec second seconds",3,1},{L"ms millisecond milliseconds",3,.001},{L"min mins minute minutes",3,60},
 {L"h hr hrs hour hours",3,3600},{L"d day days",3,86400},{L"wk week weeks",3,604800},
 {L"c °c celsius",4,1,273.15},{L"f °f fahrenheit",4,5./9.,459.67*5./9.},{L"k kelvin",4,1},
 {L"m/s mps",5,1},{L"km/h kmh kph kmph",5,1/3.6},{L"mph",5,.44704},{L"ft/s fps",5,.3048},
 {L"m2 m² sqm",6,1},{L"ft2 ft² sqft",6,.09290304},{L"acre acres",6,4046.8564224},
 {L"ha hectare hectares",6,10000},{L"km2 km²",6,1e6},{L"cm2 cm²",6,.0001},{L"in2 in²",6,.00064516},
 {L"l liter liters litre litres",7,1},{L"ml milliliter milliliters",7,.001},{L"m3 m³",7,1000},
 {L"gal gallon gallons",7,3.785411784},{L"ft3 ft³",7,28.316846592},
 {L"b byte bytes",8,1},{L"kb",8,1e3},{L"mb",8,1e6},{L"gb",8,1e9},{L"tb",8,1e12},
 {L"kib",8,1024},{L"mib",8,1048576},{L"gib",8,1073741824},{L"bit bits",8,.125},
 {L"pa",9,1},{L"kpa",9,1e3},{L"mpa n/mm² n/mm2",9,1e6},{L"gpa",9,1e9},{L"bar",9,100000},{L"psi",9,6894.757293},
 {L"deg degree degrees °",10,std::numbers::pi/180},{L"rad radian radians",10,1},
 {L"n newton newtons",11,1},{L"kn",11,1e3},{L"lbf",11,4.4482216152605}
};
inline const Unit* lookup(std::wstring_view name){
 if(name.empty())return nullptr;
 for(const auto& unit:units){
  auto rest=unit.names;
  while(!rest.empty()){
   auto stop=rest.find(L' ');
   if(rest.substr(0,stop)==name)return &unit;
   if(stop==rest.npos)break;
   rest.remove_prefix(stop+1);
  }
 }
 return nullptr;
}
class Parser {
 std::wstring s;
 size_t p=0;unsigned depth=0;
 double ans;
 void space(){while(p<s.size()&&iswspace(s[p]))++p;}
 bool eat(wchar_t c){space();if(p==s.size()||s[p]!=c)return false;++p;return true;}
 bool word(std::wstring_view token){
  space();if(s.compare(p,token.size(),token)!=0||iswalpha(s[p+token.size()]))return false;
  p+=token.size();return true;
 }
 std::wstring token(){
  space();auto a=p;while(p<s.size()&&!iswspace(s[p]))++p;
  return s.substr(a,p-a);
 }
 double expression(){
  double v=product();
  for(;;){
   if(eat(L'+'))v+=product();
   else if(eat(L'-'))v-=product();
   else return v;
  }
 }
 double product(){
  double v=unary();
  for(;;){
   if(eat(L'*')||word(L"of")||word(L"x")||s[p]==L'(')v*=unary();
   else if(eat(L'/')){double d=unary();if(!d)throw L"Cannot divide by zero";v/=d;}
   else return v;
  }
 }
 double unary(){
  if(++depth>32)throw L"Expression is too deeply nested";
  double v;
  if(eat(L'-'))v=-unary();
  else if(eat(L'+'))v=unary();
  else{
   v=primary();
   if(eat(L'%'))v/=100.;
   if(eat(L'^'))v=std::pow(v,unary());
  }
  --depth;
  if(!std::isfinite(v))throw L"Outside the real number range";
  return v;
 }
 double primary(){
  space();
  if(eat(L'(')){double v=expression();if(!eat(L')'))throw L"Missing closing parenthesis";return v;}
  if(word(L"pi")||eat(L'π'))return std::numbers::pi;
  if(word(L"e"))return std::numbers::e;
  if(word(L"ans"))return ans;
  if(iswalpha(s[p])){
   auto a=p;while(iswalpha(s[p]))++p;auto fn=s.substr(a,p-a);
   if(!eat(L'('))throw L"Enter a value or function";
   double v=expression();
   if(fn==L"pow"){
    if(!eat(L','))throw L"Use pow(base, exponent)";
    const double exponent=expression();
    if(!eat(L')'))throw L"Use pow(base, exponent)";
    return std::pow(v,exponent);
   }
   if(!eat(L')'))throw L"Missing closing parenthesis";
   if(fn==L"sqrt")return std::sqrt(v);
   if(fn==L"abs")return std::abs(v);
   if(fn==L"round")return std::round(v);
   if(fn==L"sin")return std::sin(v);
   if(fn==L"cos")return std::cos(v);
   if(fn==L"tan")return std::tan(v);
   if(fn==L"log")return std::log10(v);
   if(fn==L"ln")return std::log(v);
   throw L"Unknown function";
  }
  if(!iswdigit(s[p])&&s[p]!=L'.')throw L"Enter a number";
  size_t used=0;double v=std::stod(s.substr(p),&used);p+=used;return v;
 }
public:
 Parser(std::wstring input,double last):s(std::move(input)),ans(last){
  for(auto& c:s){
   c=wchar_t(towlower(c));
   if(c==L'×')c=L'*';
   if(c==L'÷')c=L'/';
   if(c==L'−')c=L'-';
  }
 }
 Result run(){
  space();if(p==s.size())return {false,0,L"Try  5 ft in inches    or    18% of 1250"};
  double value=expression();space();
  std::wstring suffix;
  if(p!=s.size()){
   auto from=lookup(token());
   if(!from)throw L"Check the expression or source unit";
   // A compound measure such as "1 h 30 min" or "5 ft 8 in".
   double base=value*from->scale+from->offset;
   while(!word(L"in")&&!word(L"to")){
    if(from->group==4||(!iswdigit(s[p])&&s[p]!=L'.'))
     throw L"Add a destination, e.g. 5 ft in inches";
    double part=primary();
    auto other=lookup(token());
    if(!other||other->group!=from->group)throw L"Check the additional unit";
    base+=std::copysign(part*other->scale,value);
   }
   auto target=token();auto to=lookup(target);space();
   if(!to||p!=s.size())throw L"Check the destination unit";
   if(from->group!=to->group)throw L"Units measure different quantities";
   value=(base-to->offset)/to->scale;
   if(from->group==4&&std::abs(value)<1e-12)value=0;
   if(from->group==4||from->group==8||from->group==9||from->group==11){
    if(target==L"c"||target==L"f"||target==L"k"||target==L"n")target[0]=wchar_t(towupper(target[0]));
    if(target==L"°c"||target==L"°f")target[1]=wchar_t(towupper(target[1]));
    if(from->group==8&&target.back()==L'b'){
     target.back()=L'B';if(target.size()>1)target.front()=wchar_t(towupper(target.front()));
    }
    if(target==L"mpa")target=L"MPa";
    if(target==L"gpa")target=L"GPa";
    if(target==L"kpa")target=L"kPa";
    if(target==L"pa")target=L"Pa";
    if(target==L"kn")target=L"kN";
   }
   suffix=L" "+target;
  }
  if(!std::isfinite(value))throw L"Result is too large";
  std::wostringstream output;output<<std::setprecision(12)<<(value==0?0:value)<<suffix;
  return {true,value,output.str()};
 }
};
inline Result evaluate(const std::wstring& s,double ans=0){
 if(s.size()>256)return {false,0,L"Expression too long"};
 try{return Parser(s,ans).run();}
 catch(const wchar_t* reason){return {false,0,reason};}
 catch(const std::exception&){return {false,0,L"Check the number or exponent"};}
}
}
