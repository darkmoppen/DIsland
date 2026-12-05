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

inline SpectrumBands analyzeSpectrum(const SpectrumFrame& samples,unsigned sampleRate){
 SpectrumBands output{};
 if(sampleRate<1000)return output;
 constexpr float tau=2*std::numbers::pi_v<float>;
 constexpr size_t n=spectrumWindow;
 static const auto window=[]{
  SpectrumFrame weights{};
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
 auto top=std::min(16000.f,nyquist);
 for(size_t i=0;i<output.size();++i){
  auto edge=[&](size_t j){return 45.f*std::pow(top/45.f,static_cast<float>(j)/static_cast<float>(output.size()))*
    static_cast<float>(n)/static_cast<float>(sampleRate);};
  float lo=edge(i),hi=edge(i+1),peak=0.f;
  auto first=std::max<size_t>(1,static_cast<size_t>(std::ceil(lo)));
  auto last=std::min(n/2,static_cast<size_t>(std::floor(hi)));
  for(size_t k=first;k<=last;++k)peak=std::max(peak,amplitude(k));
  if(first>last){
   float mid=(lo+hi)*.5f;auto k=std::clamp<size_t>(static_cast<size_t>(mid),1,n/2-1);
   peak=std::lerp(amplitude(k),amplitude(k+1),std::clamp(mid-static_cast<float>(k),0.f,1.f));
  }
  output[i]=std::clamp(std::log1p(18.f*std::max(0.f,peak-.0003f))/2.45f,0.f,1.f);
 }
 return output;
}
}
