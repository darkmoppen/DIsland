#pragma once
#include <string>
#include <algorithm>
#include <cstddef>
namespace di {
inline std::wstring ssidHex(const unsigned char* p,size_t n){const wchar_t* digits=L"0123456789ABCDEF";std::wstring r;for(size_t i=0;i<std::min<size_t>(n,32);++i){r+=digits[p[i]>>4];r+=digits[p[i]&15];}return r;}
inline bool validWpaPass(const std::wstring& s){if(s.size()==64)return std::all_of(s.begin(),s.end(),[](wchar_t c){return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F');});return s.size()>=8&&s.size()<=63&&std::all_of(s.begin(),s.end(),[](wchar_t c){return c>=32&&c<=126;});}
inline std::wstring xmlEscape(const std::wstring& s){std::wstring r;for(auto c:s)switch(c){case L'&':r+=L"&amp;";break;case L'<':r+=L"&lt;";break;case L'>':r+=L"&gt;";break;case L'\"':r+=L"&quot;";break;case L'\'':r+=L"&apos;";break;default:r+=c;}return r;}
inline std::wstring wpaProfile(const unsigned char* p,size_t n,const std::wstring& pass){auto hex=ssidHex(p,n);return L"<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\"><name>"+hex+L"</name><SSIDConfig><SSID><hex>"+hex+L"</hex></SSID></SSIDConfig><connectionType>ESS</connectionType><connectionMode>manual</connectionMode><MSM><security><authEncryption><authentication>WPA2PSK</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption><sharedKey><keyType>"+(pass.size()==64?std::wstring(L"networkKey"):std::wstring(L"passPhrase"))+L"</keyType><protected>false</protected><keyMaterial>"+xmlEscape(pass)+L"</keyMaterial></sharedKey></security></MSM></WLANProfile>";}
}
