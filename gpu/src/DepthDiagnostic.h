#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace depthDiagnostic {
constexpr float nearMm=500.f,farMm=8000.f;
enum class Kind {Valid,Near,Far,Missing};
inline Kind classify(float d){if(!std::isfinite(d)||d<=0)return Kind::Missing;if(d<nearMm)return Kind::Near;if(d>farMm)return Kind::Far;return Kind::Valid;}
inline std::array<unsigned char,3> color(float d,int x,int y,bool stripes){
 const auto kind=classify(d);
 if(kind==Kind::Valid){const auto g=static_cast<unsigned char>(255.f-(d-nearMm)/(farMm-nearMm)*230.f);return {g,g,g};}
 if(!stripes || (x+y)%8>=2)return {0,0,0};
 return {125,45,125}; // Out of display range or missing: do not infer a physical cause.
}
}
