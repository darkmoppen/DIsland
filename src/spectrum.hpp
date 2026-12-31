#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>

namespace di {
inline constexpr size_t spectrumBins=60,spectrumWindow=4096;
using SpectrumFrame=std::array<float,spectrumWindow>;
using SpectrumBands=std::array<float,spectrumBins>;

// An independent, smooth nine-lobed silhouette; shared by the clip and stroke roots.
inline float cookieRadius(float angle,float rotation){
 return .949f+.051f*std::cos(9.f*(angle-rotation));
}

using StringBands=std::array<float,256>;
using StringFrame=std::array<float,8192>;
template<size_t n>
inline auto analyzeSpectrum(const std::array<float,n>& samples,unsigned sampleRate){
 std::conditional_t<n==8192,StringBands,SpectrumBands> output{};
 if(sampleRate<1000)return output;
 constexpr float tau=2*std::numbers::pi_v<float>;

 static const auto window=[]{
  std::array<float,n> weights{};
  for(size_t i=0;i<n;++i)weights[i]=.5f-.5f*std::cos(tau*static_cast<float>(i)/static_cast<float>(n-1));
  return weights;
 }();
 std::array<std::complex<float>,n> fft{};
 for(size_t i=0,j=0;i<n;++i){
  auto s=samples[i];fft[j]=std::isfinite(s)?s*window[i]:0.f;
  size_t bit=n/2;while(bit&&(j&bit)){j^=bit;bit>>=1;}j^=bit;
 }
 for(size_t step=2;step<=n;step*=2){
  auto increment=std::polar(1.f,-tau/static_cast<float>(step));
  for(size_t offset=0;offset<n;offset+=step){
   std::complex<float> ph=1.f;
   for(size_t k=0;k<step/2;++k){
    auto a=fft[offset+k],b=fft[offset+k+step/2]*ph;
    fft[offset+k]=a+b;fft[offset+k+step/2]=a-b;ph*=increment;
   }
  }
 }
 auto amplitude=[&](size_t k){return std::abs(fft[k])*(4.f/static_cast<float>(n));};
 auto nyquist=static_cast<float>(sampleRate)*.5f;
 auto top=std::min(n==8192?10000.f:16000.f,nyquist);
 for(size_t i=0;i<output.size();++i){
  auto edge=[&](size_t j){constexpr float low=n==8192?10.f:45.f;return low*std::pow(top/low,static_cast<float>(j)/static_cast<float>(output.size()))*
    static_cast<float>(n)/static_cast<float>(sampleRate);};
  float lo=edge(i),hi=edge(i+1),peak=0.f;
  auto first=std::max<size_t>(1,static_cast<size_t>(std::ceil(lo)));
  auto last=std::min(n/2,static_cast<size_t>(std::floor(hi)));
  for(size_t k=first;k<=last;++k)peak=std::max(peak,amplitude(k));
  if(first>last){
   float mid=(lo+hi)*.5f;auto k=std::clamp<size_t>(static_cast<size_t>(mid),1,n/2-1);
   peak=std::lerp(amplitude(k),amplitude(k+1),std::clamp(mid-static_cast<float>(k),0.f,1.f));
  }
  if constexpr(n==8192)output[i]=std::clamp(std::log1p(32.f*std::max(0.f,peak-.0003f))/2.7f,0.f,1.f);
  else output[i]=std::clamp(std::log1p(18.f*std::max(0.f,peak-.0003f))/2.45f,0.f,1.f);
 }
 return output;
}
}

namespace di {
// A standing wave. Each X coordinate always samples the same frequencies.
// Both the displacement and its slope vanish at the two supports.
inline float pinnedEnvelope(float t){
 if(t<=0||t>=1)return 0;
 const float a=4*t*(1-t);
 return a*a;
}
inline float spectrumAt(const SpectrumBands& b,float t){
 float x=std::clamp(t,0.f,1.f)*(b.size()-1);
 auto i=static_cast<size_t>(x);
 return std::lerp(b[i],b[std::min(i+1,b.size()-1)],x-i);
}
inline int visualStyleId(int id){return id==3?1:id;}
struct StringMotion {
 std::array<StringBands,3> current{},previous{};
 std::array<StringBands,4> history{};
 size_t frame=0;
 double elapsed=0;
 StringMotion(){std::fill_n(current[0].begin()+120,15,-3.f);}
 void advance(const StringBands& bands,double seconds){
  elapsed+=std::clamp(seconds,0.,.25);
  while(elapsed>=.015){
   elapsed-=.015;
   history[frame++%4]=bands;
   for(int i=0;i<256;++i){
    float mean=0;
    for(auto& h:history)mean+=h[i]*.25f;
    for(int k=0;k<3;++k){
     auto& a=current[k];auto& b=previous[k];
     float drive=k==0?mean:k==1?history[(frame+1)%4][i]*.8f:bands[255-i]*.65f;
     b[i]=(a[std::max(0,i-1)]+a[std::min(255,i+1)]-b[i]-std::pow(drive,1.8f))*.875f;
    }
   }
   current.swap(previous);
  }
 }
 float sample(int strand,float t)const{
  auto& a=current[strand];
  float x=std::clamp(t,0.f,1.f)*255;
  int i=int(x);float f=x-i;
  float l=a[std::max(0,i-1)],r=a[std::min(255,i+1)];
  return std::clamp(std::lerp(std::lerp((l+a[i])*.5f,a[i],f),std::lerp(a[i],(a[i]+r)*.5f,f),f)/8.f,-1.f,1.f);
 }
};
inline void smoothBands(SpectrumBands& levels,const SpectrumBands& input,double dt){
 for(size_t i=0;i<levels.size();++i){
  float wanted=std::clamp(input[i],0.f,1.f);
  float q=1.f-std::exp(-float(dt)*(wanted>levels[i]?28.f:9.f));
  levels[i]=std::lerp(levels[i],wanted,q);
  if(levels[i]<.002f)levels[i]=0;
 }
}
}
