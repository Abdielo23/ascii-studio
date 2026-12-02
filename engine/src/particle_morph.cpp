#include "particle_morph.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace ascii {
namespace {
struct Sample { Vec3 p, n; float r{},g{},b{},opacity{1.f},density{1.f}; };
float area(const Triangle& t) {
  Vec3 a=t.b.position-t.a.position,b=t.c.position-t.a.position;
  Vec3 c{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
  return .5f*std::sqrt(c.x*c.x+c.y*c.y+c.z*c.z);
}
float fract(float x){return x-std::floor(x);}
float ease(float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);}
std::vector<Sample> sample(const std::vector<Triangle>& mesh,int count) {
  std::vector<Sample> out;out.reserve(count);if(mesh.empty())return out;
  std::vector<float> cumulative(mesh.size());float total=0;
  for(size_t i=0;i<mesh.size();++i){total+=std::max(area(mesh[i]),1e-7f);cumulative[i]=total;}
  // Low-discrepancy stratification avoids clumps and keeps identities stable.
  constexpr float golden=.61803398875f, silver=.75487766625f;
  for(int i=0;i<count;++i){float pick=(i+.5f)/count*total;size_t ti=std::lower_bound(cumulative.begin(),cumulative.end(),pick)-cumulative.begin();ti=std::min(ti,mesh.size()-1);const auto& t=mesh[ti];
    float u=fract((i+.5f)*golden),v=fract((i+.5f)*silver);if(u+v>1){u=1-u;v=1-v;}float w=1-u-v;
    auto blend=[&](Vec3 a,Vec3 b,Vec3 c){return a*w+b*u+c*v;};
    Vec3 n=blend(t.a.normal,t.b.normal,t.c.normal);float nl=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);if(nl>1e-6f)n=n*(1.f/nl);
    out.push_back({blend(t.a.position,t.b.position,t.c.position),n,w*t.a.r+u*t.b.r+v*t.c.r,w*t.a.g+u*t.b.g+v*t.c.g,w*t.a.b+u*t.b.b+v*t.c.b,w*t.a.opacity+u*t.b.opacity+v*t.c.opacity,w*t.a.density+u*t.b.density+v*t.c.density});
  }return out;
}
}

std::vector<Triangle> morphParticles(const std::vector<Triangle>& source,
                                     const std::vector<Triangle>& destination,
                                     float progress,float time,int count,float spread) {
  auto from=sample(source,count),to=sample(destination,count);std::vector<Triangle> out;out.reserve(count*2);
  if(from.empty()||to.empty())return out;
  const float t=ease(progress),curlEnvelope=std::sin(3.14159265f*t);
  for(int i=0;i<count;++i){const auto& a=from[i];const auto& b=to[i];float seed=float(i);
    Vec3 p=a.p*(1-t)+b.p*t;
    // Deterministic curl-like trajectories: neighboring particles curve
    // together, and the displacement vanishes exactly at both endpoints.
    float phase=seed*.037f;
    Vec3 curl{std::sin(time*.67f+phase+p.z*2.2f),
              std::sin(time*.51f+phase*1.31f+p.x*1.8f),
              std::cos(time*.59f+phase*.83f+p.x*2.4f)};
    p=p+curl*(spread*curlEnvelope);
    float cr=a.r+(b.r-a.r)*t,cg=a.g+(b.g-a.g)*t,cb=a.b+(b.b-a.b)*t,opacity=a.opacity+(b.opacity-a.opacity)*t,density=a.density+(b.density-a.density)*t;
    float size=.0105f+.004f*(.5f+.5f*std::sin(seed*1.71f));
    // Small camera-facing diamonds retain a crisp monospaced pointillist look.
    Vec3 left{p.x-size,p.y,p.z},top{p.x,p.y,p.z+size*1.35f},right{p.x+size,p.y,p.z},bottom{p.x,p.y,p.z-size*1.35f};
    Vertex vl{left,{0,-1,0},cr,cg,cb,opacity,density},vt{top,{0,-1,0},cr,cg,cb,opacity,density},vr{right,{0,-1,0},cr,cg,cb,opacity,density},vb{bottom,{0,-1,0},cr,cg,cb,opacity,density};
    out.push_back({vl,vt,vr});out.push_back({vl,vr,vb});
  }return out;
}
}
