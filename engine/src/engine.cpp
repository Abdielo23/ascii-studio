#include "engine.hpp"
#include "choreography.hpp"
#include "particle_morph.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace ascii {
namespace {
constexpr float pi = 3.14159265359f;
float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
Vec3 cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
Vec3 norm(Vec3 a) { float l=std::sqrt(dot(a,a)); return l>0 ? a*(1/l) : Vec3{}; }
float smooth(float a, float b, float x) { float t=std::clamp((x-a)/(b-a),0.f,1.f); return t*t*(3-2*t); }
size_t glyphCount(const std::string& set) { size_t n=0; for(size_t p=0;p<set.size();n++){unsigned char c=set[p];p+=c<0x80?1:(c<0xE0?2:(c<0xF0?3:4));} return n; }
char asciiGlyph(const std::string& set, int index) { if(set.empty()) return ' '; size_t pos=0; for(int n=0;n<index&&pos<set.size();n++){unsigned char c=set[pos];pos+=c<0x80?1:(c<0xE0?2:(c<0xF0?3:4));} return pos<set.size()&&static_cast<unsigned char>(set[pos])<0x80?set[pos]:'?'; }
using Color = std::array<float,3>;
Color mix(Color a, Color b, float t) { return {a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,a[2]+(b[2]-a[2])*t}; }
Color spectrum(float phase) {
  const std::array<Color,6> colors{{{.06f,.62f,.96f},{.42f,.20f,.86f},{.94f,.20f,.63f},{1.f,.34f,.22f},{.06f,.78f,.78f},{.16f,.36f,1.f}}};
  phase=std::fmod(phase,6.f);if(phase<0)phase+=6.f;int a=(int)phase;return mix(colors[a],colors[(a+1)%6],phase-a);
}
void colorVertex(Vertex& v, Color c) { v.r=c[0];v.g=c[1];v.b=c[2]; }
std::string serialize(const Settings& s,const std::vector<char>& chars,const std::vector<float>& r,const std::vector<float>& g,const std::vector<float>& b) {
  std::string out;out.reserve(chars.size()*18);char hex[8];
  for(int y=0;y<s.height;y++) { for(int x=0;x<s.width;x++) { int i=y*s.width+x;
    if(chars[i]==' '){out+="<span> </span>";continue;}
    std::snprintf(hex,sizeof(hex),"#%02x%02x%02x",(int)(r[i]*255),(int)(g[i]*255),(int)(b[i]*255));out+="<i style=\"color:";out+=hex;out+="\">";out+=chars[i];out+="</i>";
  } if(y<s.height-1)out+="<br/>"; }
  return out;
}
std::string serializeCells(const Settings& s,const std::vector<uint32_t>& cells) {
  std::string out; out.reserve(cells.size()*14); char hex[8];
  for(int y=0;y<s.height;y++){for(int x=0;x<s.width;x++){uint32_t p=cells[y*s.width+x];char ch=static_cast<char>(p>>24);if(ch==' '||ch=='\0'){out+="<span> </span>";continue;}std::snprintf(hex,sizeof(hex),"#%06x",p&0xffffff);out+="<i style=\"color:";out+=hex;out+="\">";out+=ch;out+="</i>";}if(y<s.height-1)out+="<br/>";}
  return out;
}
}

Vec3 Vec3::operator+(Vec3 b)const{return{x+b.x,y+b.y,z+b.z};}
Vec3 Vec3::operator-(Vec3 b)const{return{x-b.x,y-b.y,z-b.z};}
Vec3 Vec3::operator*(float s)const{return{x*s,y*s,z*s};}

std::vector<Triangle> makeButterfly(float time,float cx,float cz,float scale) {
  std::vector<Triangle> out;
  const float flap=std::sin(time*choreography::butterfly_flap_rate)*.22f,depth=-.58f;
  const float colorAmount=smooth(choreography::butterfly_color_in,choreography::butterfly_color_full,time);
  auto curve=[](Vec3 a,Vec3 b,Vec3 c,Vec3 d,float t){float q=1-t;return a*(q*q*q)+b*(3*q*q*t)+c*(3*q*t*t)+d*(t*t*t);};
  auto add=[&](Vec3 a,Vec3 b,Vec3 c,Color ca,Color cb,Color cc){Vec3 n=norm(cross(b-a,c-a));Vertex va{a,n,ca[0],ca[1],ca[2]},vb{b,n,cb[0],cb[1],cb[2]},vc{c,n,cc[0],cc[1],cc[2]};out.push_back({va,vb,vc});};
  auto wing=[&](int side,const std::vector<Vec3>& outline,float paletteOffset){std::vector<Vec3> points;const size_t segments=outline.size()/4;
    for(size_t seg=0;seg<segments;seg++){Vec3 p0=outline[seg*4],p1=outline[seg*4+1],p2=outline[seg*4+2],p3=outline[seg*4+3];for(int i=0;i<8;i++){Vec3 p=curve(p0,p1,p2,p3,i/8.f);float localX=p.x;p.x=cx+side*localX*scale;p.y=depth+side*localX*flap*scale+std::sin(time*choreography::butterfly_flap_rate*.5f+paletteOffset)*localX*.035f*scale;p.z=cz+p.z*scale;points.push_back(p);}}
    Vec3 center{cx,depth,cz};for(size_t i=0;i<points.size();i++){const auto a=points[i],b=points[(i+1)%points.size()];float field=(a.x+b.x)*.72f+(a.z+b.z)*.46f+std::abs((a.x+b.x)*.5f-cx)*.42f+paletteOffset;Color irid=spectrum(time*choreography::butterfly_color_rate+field);Color gray{.76f,.75f,.73f};Color ca=mix(gray,irid,colorAmount);add(center,a,b,ca,ca,ca);}
  };
  const std::vector<Vec3> upper={{0,.10f,0},{.05f,.44f,.22f},{.60f,.68f,.66f},{.83f,.39f,.54f},{.83f,.39f,.54f},{.94f,.16f,.28f},{.55f,.04f,.10f},{0,.01f,.05f}};
  const std::vector<Vec3> lower={{0,.02f,.05f},{.25f,.07f,.14f},{.62f,-.12f,-.18f},{.64f,-.42f,-.34f},{.64f,-.42f,-.34f},{.48f,-.65f,-.57f},{.16f,-.52f,-.44f},{0,-.30f,-.25f}};
  for(int side:{-1,1}){wing(side,upper,side*.55f);wing(side,lower,1.2f+side*.42f);}
  auto stroke=[&](Vec3 a,Vec3 b,float width,Color c){Vec3 d=norm(b-a),perp=norm({-d.z,0,d.x})*width;add(a+perp,a-perp,b+perp,c,c,c);add(a-perp,b-perp,b+perp,c,c,c);};
  // Fine, radial veins follow each curved wing surface from the thorax.
  for(int side:{-1,1})for(int i=0;i<6;i++){float q=.20f+i*.125f;float z=.40f-.42f*q;Color vein=mix({.68f,.68f,.67f},spectrum(time*choreography::butterfly_color_rate+q+side*.4f),colorAmount*.62f);Vec3 root{cx+side*.045f*scale,depth-.008f,cz+.07f*scale};Vec3 tip{cx+side*(.48f+.29f*q)*scale,depth+side*(.48f+.29f*q)*flap*scale,cz+z*scale};stroke(root,tip,.0045f*scale,vein);}
  Color body=mix({.82f,.81f,.79f},spectrum(time*choreography::butterfly_color_rate+.8f),colorAmount);
  stroke({cx,depth-.035f,cz-.37f*scale},{cx,depth-.035f,cz+.33f*scale},.025f*scale,body);
  stroke({cx,depth-.02f,cz+.27f*scale},{cx-.13f*scale,depth-.04f,cz+.49f*scale},.012f*scale,body);
  stroke({cx,depth-.02f,cz+.27f*scale},{cx+.13f*scale,depth-.04f,cz+.49f*scale},.012f*scale,body);
  return out;
}

std::vector<Triangle> makeBetta(float time,float cx,float cz,float scale) {
  std::vector<Triangle> out;
  const float swim=time*choreography::fish_body_rate, yaw=.12f*std::sin(time*choreography::fish_heading_rate*.72f), heading=.30f*std::sin(time*choreography::fish_heading_rate), departure=0.f;
  auto pose=[&](Vec3 p){float q=std::clamp((p.x+.98f)/2.45f,0.f,1.f);float wave=std::sin(swim-q*5.2f);p.z+=wave*.085f*q;p.y+=wave*.035f*q;p.z+=.035f*std::sin(swim*choreography::fish_vertical_rate);float x=p.x*std::cos(yaw)-p.z*std::sin(yaw),z=p.x*std::sin(yaw)+p.z*std::cos(yaw);float hx=x*std::cos(heading)-p.y*std::sin(heading),hy=x*std::sin(heading)+p.y*std::cos(heading);p.x=cx+hx*scale;p.y=hy;p.z=cz+z*scale+departure*.22f;p.y+=departure*1.35f;return p;};
  auto pigment=[&](Vec3 p,float offset){return spectrum(time*choreography::fish_color_rate+p.x*1.7f+p.z*1.4f+offset);};
  auto add=[&](Vec3 aa,Vec3 bb,Vec3 cc,Color ca,Color cb,Color cd){Vec3 a=pose(aa),b=pose(bb),c=pose(cc),n=norm(cross(b-a,c-a));Vertex va{a,n,ca[0],ca[1],ca[2]},vb{b,n,cb[0],cb[1],cb[2]},vc{c,n,cd[0],cd[1],cd[2]};out.push_back({va,vb,vc});};
  auto skin=[&](Vec3 p,float offset=0){Color c=pigment(p,offset);float shimmer=.72f+.28f*(.5f+.5f*std::sin(time*choreography::fish_shimmer_rate+p.x*13+p.z*8));return Color{c[0]*shimmer,c[1]*shimmer,c[2]*shimmer};};
  auto line=[&](Vec3 a,Vec3 b,float width,Color c){Vec3 d=norm(b-a),v=norm({-d.z,0,d.x})*width;add(a+v,a-v,b+v,c,c,c);add(a-v,b-v,b+v,c,c,c);};
  auto bodyNormal=[&](Vec3 p){float q=std::clamp((p.x+.98f)/1.65f,0.f,1.f),bulge=std::pow(std::max(0.f,std::sin(pi*q)),.72f),ry=.075f+.245f*bulge,rz=.055f+.31f*bulge;float a=std::atan2(p.z/rz,p.y/ry);Vec3 n=norm({0,std::cos(a)/ry,std::sin(a)/rz});float nx=n.x*std::cos(yaw)-n.z*std::sin(yaw),nz=n.x*std::sin(yaw)+n.z*std::cos(yaw);return norm({nx*std::cos(heading)-n.y*std::sin(heading),nx*std::sin(heading)+n.y*std::cos(heading),nz});};
  auto addBody=[&](Vec3 a,Vec3 b,Vec3 c){Vec3 pa=pose(a),pb=pose(b),pc=pose(c);Color ca=skin(a),cb=skin(b),cc=skin(c);out.push_back({{pa,bodyNormal(a),ca[0],ca[1],ca[2]},{pb,bodyNormal(b),cb[0],cb[1],cb[2]},{pc,bodyNormal(c),cc[0],cc[1],cc[2]}});};

  // Elliptical tube lofted over a gently undulating spine, densely sampled to
  // preserve the tapered jaw, shoulder, belly and narrow peduncle.
  constexpr int along=34,rings=20;std::array<Vec3,(along+1)*(rings+1)> body{};
  for(int i=0;i<=along;i++){float q=float(i)/along,x=-.98f+1.65f*q;float bulge=std::pow(std::max(0.f,std::sin(pi*q)),.72f);float ry=.075f+.245f*bulge,rz=.055f+.31f*bulge;
    for(int j=0;j<=rings;j++){float a=2*pi*j/rings;body[i*(rings+1)+j]={x,ry*std::cos(a),rz*std::sin(a)};}}
  for(int i=0;i<along;i++)for(int j=0;j<rings;j++){Vec3 a=body[i*(rings+1)+j],b=body[i*(rings+1)+j+1],c=body[(i+1)*(rings+1)+j],d=body[(i+1)*(rings+1)+j+1];addBody(a,b,c);addBody(b,d,c);}

  // Broad, flowing caudal fan with animated membrane and articulated rays.
  constexpr int rays=40,steps=10;Vec3 tailRoot{.55f,0,0};
  for(int i=0;i<rays;i++){float a0=-1.555f+3.11f*i/rays,a1=-1.555f+3.11f*(i+1)/rays;for(int k=0;k<steps;k++){float u=float(k)/steps,v=float(k+1)/steps;auto point=[&](float a,float f){float flutter=std::sin(swim*choreography::fish_tail_rate-f*2.6f+a*1.8f)*.045f*f;return Vec3{tailRoot.x+.94f*f+flutter,tailRoot.y+.06f*std::sin(swim+a)*f,(.69f*std::sin(a))*f+(.07f*std::sin(swim*choreography::fish_tail_rate-f*3+a))*f};};Vec3 p00=point(a0,u),p01=point(a1,u),p10=point(a0,v),p11=point(a1,v);add(p00,p10,p01,skin(p00,1),skin(p10,1),skin(p01,1));add(p01,p10,p11,skin(p01,1),skin(p10,1),skin(p11,1));}}
  for(int i=0;i<=rays;i++){float a=-1.555f+3.11f*i/rays;Vec3 end{tailRoot.x+.94f,0,.69f*std::sin(a)};end.z+=.07f*std::sin(swim*choreography::fish_tail_rate-3+a);line(tailRoot,end,.009f,skin(end,1.2f));}

  // Long dorsal and anal veils; each rib lags behind the body beat.
  constexpr int finRays=20,finSteps=8;
  for(int side:{-1,1}){
    for(int i=0;i<finRays;i++){float q0=float(i)/finRays,q1=float(i+1)/finRays;for(int k=0;k<finSteps;k++){float u=float(k)/finSteps,v=float(k+1)/finSteps;auto dorsal=[&](float q,float f){float x=-.42f+1.02f*q;float base=.17f*std::sqrt(std::max(0.f,1-q*q));float crest=(.26f+.12f*std::sin(pi*q))*std::sin(pi*f*.82f);return Vec3{x+f*.09f,side*.02f,base+crest*f+.045f*std::sin(swim*choreography::fish_dorsal_rate-f*2+q*2)*f};};auto anal=[&](float q,float f){float x=-.02f+.67f*q;float base=-.16f*std::sqrt(std::max(0.f,1-q*q));float drop=(.31f+.12f*std::sin(pi*q))*std::sin(pi*f*.82f);return Vec3{x+f*.10f,side*.02f,base-drop*f+.04f*std::sin(swim*choreography::fish_anal_rate-f*2+q*2)*f};};Vec3 d0=dorsal(q0,u),d1=dorsal(q1,u),d2=dorsal(q0,v),d3=dorsal(q1,v),a0=anal(q0,u),a1=anal(q1,u),a2=anal(q0,v),a3=anal(q1,v);add(d0,d2,d1,skin(d0,2),skin(d2,2),skin(d1,2));add(d1,d2,d3,skin(d1,2),skin(d2,2),skin(d3,2));add(a0,a1,a2,skin(a0,3),skin(a1,3),skin(a2,3));add(a1,a3,a2,skin(a1,3),skin(a3,3),skin(a2,3));}}
    // Paired ventral streamers near the jaw and soft animated pectoral fan.
    float pectoral=std::sin(swim*choreography::fish_pectoral_rate+side*.4f);
    Vec3 root{-.62f,side*.10f,-.17f},tip{-.30f,side*.11f,-.50f-.04f*pectoral},outer{-.22f,side*.11f,-.17f};
    add(root,tip,outer,skin(root,4),skin(tip,4),skin(outer,4));line(root,tip,.012f,skin(tip,4));
    Vec3 pr{-.30f,side*.18f,.015f};for(int i=0;i<14;i++){float a0=-1.08f+2.16f*i/14,a1=-1.08f+2.16f*(i+1)/14;auto fin=[&](float a,float f){float flutter=.025f*std::sin(swim*2.1f-f*2.6f+a*2.f);return Vec3{pr.x+(.18f+flutter)*f*std::cos(a)+.05f*pectoral*f,pr.y+side*.10f*f,pr.z+.27f*f*std::sin(a)};};Vec3 p0=fin(a0,0),p1=fin(a0,1),p2=fin(a1,0),p3=fin(a1,1);add(p0,p1,p2,skin(p0,5),skin(p1,5),skin(p2,5));add(p2,p1,p3,skin(p2,5),skin(p1,5),skin(p3,5));line(p0,p1,.005f,skin(p1,5));}
  }

  // Small curved scale strokes catch the grazing light along the cheek and flank.
  for(int row=-3;row<=3;row++)for(int col=0;col<11;col++){float q=.19f+col*.061f,x=-.98f+1.65f*q;float bulge=std::pow(std::max(0.f,std::sin(pi*q)),.72f);float rz=.055f+.31f*bulge;float z=row*.057f*std::min(1.f,bulge*1.8f);float y=-.075f-.245f*bulge*std::sqrt(std::max(.12f,1.f-(z/rz)*(z/rz)))-.008f;Vec3 a{x,y,z-.018f},mid{x+.018f,y-.006f,z},b{x+.036f,y,z-.018f};Color scaleColor=skin({x,y,z},.22f);float glint=.07f+.15f*std::max(0.f,std::sin(swim*.6f+col*.7f+row*.8f));scaleColor={std::min(1.f,scaleColor[0]+glint),std::min(1.f,scaleColor[1]+glint),std::min(1.f,scaleColor[2]+glint)};line(a,mid,.0045f,scaleColor);line(mid,b,.0045f,scaleColor);}

  // Gill arc, small dark eye socket, bright eye, and mouth line clarify the
  // fish's front-facing anatomy at ASCII scale.
  Color dark{.035f,.04f,.075f}, eye{.94f,.88f,.72f};
  for(int i=0;i<10;i++){float a0=-.85f+1.7f*i/10,a1=-.85f+1.7f*(i+1)/10;Vec3 p0{-.64f,-.218f,.23f*std::sin(a0)},p1{-.64f,-.218f,.23f*std::sin(a1)};line(p0,p1,.012f,pigment(p0,3.7f));}
  Vec3 eyeCenter{-.79f,-.305f,.105f};
  for(int i=0;i<14;i++){float a0=2*pi*i/14,a1=2*pi*(i+1)/14;Vec3 p0{eyeCenter.x+.045f*std::cos(a0),eyeCenter.y,eyeCenter.z+.038f*std::sin(a0)},p1{eyeCenter.x+.045f*std::cos(a1),eyeCenter.y,eyeCenter.z+.038f*std::sin(a1)};add(eyeCenter,p0,p1,dark,dark,dark);}
  Vec3 iris{eyeCenter.x+.006f,eyeCenter.y-.003f,eyeCenter.z};
  for(int i=0;i<14;i++){float a0=2*pi*i/14,a1=2*pi*(i+1)/14;Vec3 p0{iris.x+.027f*std::cos(a0),iris.y,iris.z+.024f*std::sin(a0)},p1{iris.x+.027f*std::cos(a1),iris.y,iris.z+.024f*std::sin(a1)};add(iris,p0,p1,eye,eye,eye);}
  Vec3 pupil{eyeCenter.x+.012f,eyeCenter.y-.007f,eyeCenter.z};
  for(int i=0;i<12;i++){float a0=2*pi*i/12,a1=2*pi*(i+1)/12;Vec3 p0{pupil.x+.014f*std::cos(a0),pupil.y,pupil.z+.014f*std::sin(a0)},p1{pupil.x+.014f*std::cos(a1),pupil.y,pupil.z+.014f*std::sin(a1)};add(pupil,p0,p1,dark,dark,dark);}
  Vec3 glint{eyeCenter.x+.004f,eyeCenter.y-.011f,eyeCenter.z+.012f};line(glint,glint+Vec3{.006f,0,.004f},.005f,eye);
  line({-.985f,-.285f,-.018f},{-.88f,-.285f,-.045f},.012f,dark);
  return out;
}

namespace {
std::vector<Triangle> makeFishForm(float time,int kind,float cx,float cz,float scale) {
  std::vector<Triangle> out;
  const float beat=time*1.7f,heading=.30f*std::sin(time*.31f+kind*.35f),bob=.10f*std::sin(time*.42f+kind*.55f),travel=.40f*std::sin(time*.18f+kind*.32f);
  auto pose=[&](Vec3 p){float q=std::clamp((p.x+.82f)/1.95f,0.f,1.f);p.z+=.09f*std::sin(beat-q*4.7f)*q;p.x+=.055f*std::sin(beat-q*4.7f)*q;float x=p.x*std::cos(heading)-p.z*std::sin(heading),z=p.x*std::sin(heading)+p.z*std::cos(heading);return Vec3{cx+travel+x*scale,p.y+.045f*std::sin(time*.27f+kind),cz+z*scale+bob};};
  const std::array<Color,6> palette{{{.02f,.73f,.98f},{.49f,.25f,.97f},{.88f,.09f,.19f},{1.f,.63f,.08f},{.03f,.78f,.67f},{.91f,.91f,.86f}}};Color base=palette[std::clamp(kind,0,5)];
  auto pigment=[&](Vec3 p,float o=0){float w=.5f+.5f*std::sin(time*.22f+p.x*1.6f+p.z*3.1f+o);float k=.72f+.28f*w;return Color{std::min(1.f,base[0]*k+.08f*w),std::min(1.f,base[1]*k+.09f*w),std::min(1.f,base[2]*k+.12f*w)};};
  auto tri=[&](Vec3 aa,Vec3 bb,Vec3 cc,Color ca,Color cb,Color cd){Vec3 a=pose(aa),b=pose(bb),c=pose(cc),n=norm(cross(b-a,c-a));out.push_back({{a,n,ca[0],ca[1],ca[2]},{b,n,cb[0],cb[1],cb[2]},{c,n,cd[0],cd[1],cd[2]}});};
  auto line=[&](Vec3 a,Vec3 b,float width,Color c){Vec3 d=norm(b-a),v=norm({-d.z,0,d.x})*width;tri(a+v,a-v,b+v,c,c,c);tri(a-v,b-v,b+v,c,c,c);};
  const float deep=kind==2?.64f:(kind==3?.48f:(kind==5?.42f:.34f)),length=kind==1?1.52f:(kind==2?1.28f:1.62f);
  constexpr int along=36,rings=20;
  for(int i=0;i<along;i++)for(int j=0;j<rings;j++){auto bp=[&](float q,float a){float x=-.82f+length*q,bulge=std::pow(std::max(0.f,std::sin(pi*q)),kind==3?.52f:((kind==1||kind==4)?1.f:.72f));float ry=.045f+(kind==1?.15f:.19f)*bulge,rz=.04f+deep*bulge;return Vec3{x,ry*std::cos(a),rz*std::sin(a)};};float q0=float(i)/along,q1=float(i+1)/along,a0=2*pi*j/rings,a1=2*pi*(j+1)/rings;Vec3 a=bp(q0,a0),b=bp(q0,a1),c=bp(q1,a0),d=bp(q1,a1);tri(a,b,c,pigment(a),pigment(b),pigment(c));tri(b,d,c,pigment(b),pigment(d),pigment(c));}
  const float tail=-.82f+length;const int rays=kind==5?34:30;
  for(int i=0;i<rays;i++){float a0=-1.55f+3.10f*i/rays,a1=-1.55f+3.10f*(i+1)/rays;auto fp=[&](float a){float fan=kind==3?.64f:(kind==5?.68f:(kind==2?.38f:.56f));float height=kind==3?.56f:(kind==5?.66f:(kind==2?.48f:.58f));float scallop=kind==2?.10f*(.5f+.5f*std::cos(a*12.f)):0.f;float breadth=fan*(kind==3?.78f+.22f*std::abs(std::sin(a)):1.f);float flutter=.028f*std::sin(beat*.72f+kind+a*2.2f);return Vec3{tail+breadth*std::cos(a)+flutter,.018f*std::sin(beat+a),height*std::sin(a)*(1.f-scallop)};};Vec3 root{tail,0,0},a=fp(a0),b=fp(a1);tri(root,a,b,pigment(root,1),pigment(a,1.4f),pigment(b,1.4f));line(root,a,.006f,pigment(a,1.2f));}
  // Species-specific swept dorsal and anal sails.
  const int fins=kind==5?18:12;for(int i=0;i<fins;i++){float q0=float(i)/fins,q1=float(i+1)/fins;for(float side:{-1.f,1.f}){auto fp=[&](float q,float f){float height=(kind==2?.58f:(kind==5?.45f:.25f))*(.45f+.55f*std::sin(pi*q));return Vec3{-.48f+q*(kind==2?1.05f:1.f)+.09f*f,.02f*side,side*(.18f+height*f)+.035f*std::sin(beat-f*3+q*4)*f};};Vec3 a=fp(q0,0),b=fp(q1,0),c=fp(q0,1),d=fp(q1,1);tri(a,c,b,pigment(c,side),pigment(c,side),pigment(d,side));tri(b,c,d,pigment(d,side),pigment(c,side),pigment(d,side));line(a,c,kind==5?.007f:.004f,pigment(c,side));}}
  for(int side:{-1,1}){float flutter=std::sin(beat*1.4f+side);Vec3 root{-.38f,side*.12f,.02f},tip{-.19f,side*.18f,-.29f-.035f*flutter},outer{-.10f,side*.18f,-.05f};tri(root,tip,outer,pigment(root,2),pigment(tip,2),pigment(root,2));}
  Color dark{.02f,.025f,.04f},eye{.96f,.94f,.85f};Vec3 e{-.66f,-.225f,.105f};for(int i=0;i<12;i++){float a=2*pi*i/12,b=2*pi*(i+1)/12;Vec3 p{e.x+.036f*std::cos(a),e.y,e.z+.033f*std::sin(a)},q{e.x+.036f*std::cos(b),e.y,e.z+.033f*std::sin(b)};tri(e,p,q,dark,dark,dark);}line(e+Vec3{.014f,-.01f,.014f},e+Vec3{.02f,-.01f,.02f},.009f,eye);
  for(int row=-2;row<=2;row++)for(int col=0;col<10;col++){float q=.16f+col*.067f,x=-.82f+length*q,bulge=std::pow(std::max(0.f,std::sin(pi*q)),kind==3?.52f:((kind==1||kind==4)?1.f:.72f)),rz=.04f+deep*bulge,z=row*.052f*std::min(1.f,bulge*2.f),ry=.045f+(kind==1?.15f:.19f)*bulge,y=-ry*std::sqrt(std::max(.1f,1.f-(z/rz)*(z/rz)))-.006f;Color sc=pigment({x,y,z},.5f);Vec3 a{x,y,z-.014f},m{x+.014f,y-.006f,z},b{x+.028f,y,z-.014f};line(a,m,.0038f,sc);line(m,b,.0038f,sc);}
  return out;
}
void appendMesh(std::vector<Triangle>& to,const std::vector<Triangle>& from){to.insert(to.end(),from.begin(),from.end());}
std::vector<Triangle> makeSchool(float time){std::vector<Triangle> m;appendMesh(m,makeFishForm(time,5,-.48f,.12f,.49f));appendMesh(m,makeFishForm(time,4,.52f,-.16f,.43f));return m;}
std::vector<Triangle> makeCloud(float time){std::vector<Triangle> m;m.reserve(5200);for(int i=0;i<2600;i++){float u=(i+.5f)/2600.f,a=i*2.399963f+time*.16f,r=.035f+.43f*std::sqrt(u);Vec3 p{r*std::cos(a),-.18f+.30f*std::sin(a*1.7f),.20f+r*std::sin(a)};float s=.008f+.003f*(.5f+.5f*std::sin(i*1.37f));Color c=spectrum(float(i)*.0014f+time*.04f);Vertex v0{{p.x-s,p.y,p.z},{0,-1,0},c[0],c[1],c[2]},v1{{p.x,p.y,p.z+s},{0,-1,0},c[0],c[1],c[2]},v2{{p.x+s,p.y,p.z},{0,-1,0},c[0],c[1],c[2]},v3{{p.x,p.y,p.z-s},{0,-1,0},c[0],c[1],c[2]};m.push_back({v0,v1,v2});m.push_back({v0,v2,v3});}return m;}
std::vector<Triangle> makeRosePlant(float time,float bloom,bool head) {
  std::vector<Triangle> out;const Color green{.08f,.43f,.15f},greenHi{.32f,.67f,.25f},dark{.025f,.20f,.065f};
  const float stemElevation=.62f+.02f*std::sin(time*.14f);
  const float roseAge=std::max(0.f,time-choreography::bloom_start),yaw=.7f+.10f*std::min(roseAge,31.f)+.025f*std::max(0.f,roseAge-31.f),cy=std::cos(yaw),sy=std::sin(yaw);
  bool petalLayer=false;
  auto camera=[&](Vec3 p){float elevation=petalLayer?1.02f:stemElevation,ce=std::cos(elevation),se=std::sin(elevation);float x=p.x*cy-p.y*sy,y=p.x*sy+p.y*cy;return Vec3{x,y*ce-p.z*se,y*se+p.z*ce};};
  auto fit=[&](Vec3 p){if(petalLayer)p.z=.18f+(p.z-.18f)*1.22f;p.x*=1.30f;p.y*=1.30f;p.z=p.z*1.26f+.035f;return camera(p);};
  auto add=[&](Vec3 a,Vec3 b,Vec3 c,Color ca,Color cb,Color cc){a=fit(a);b=fit(b);c=fit(c);Vec3 n=norm(cross(b-a,c-a));out.push_back({{a,n,ca[0],ca[1],ca[2]},{b,n,cb[0],cb[1],cb[2]},{c,n,cc[0],cc[1],cc[2]}});};
  auto line=[&](Vec3 a,Vec3 b,float width,Color color){Vec3 d=norm(b-a),v=norm({-d.z,0,d.x})*width;add(a+v,a-v,b+v,color,color,color);add(a-v,b-v,b+v,color,color,color);};
  auto stem=[&](float q){return Vec3{.025f*std::sin(time*.42f+q*2)+.05f*std::sin(q*pi),.02f*std::sin(q*2*pi),-.98f+q*1.04f};};
  constexpr int sn=34,ss=8;for(int i=0;i<sn;i++)for(int j=0;j<ss;j++){float q0=i/float(sn),q1=(i+1.f)/sn,a0=2*pi*j/ss,a1=2*pi*(j+1)/ss;auto pt=[&](float q,float a){Vec3 p=stem(q);float r=.023f+.011f*q;return Vec3{p.x+r*std::cos(a),p.y+r*std::sin(a),p.z};};Vec3 a=pt(q0,a0),b=pt(q0,a1),c=pt(q1,a0),d=pt(q1,a1);add(a,b,c,green,green,green);add(b,d,c,green,green,green);}
  for(int i=0;i<3;i++){float q=.22f+i*.30f,ang=2.4f-i*.55f;Vec3 root=stem(q),outward{std::cos(ang),std::sin(ang),0},base=root+outward*.025f,tip=root+outward*.13f+Vec3{0,0,-.055f},side=norm(cross(tip-base,{0,0,1}))*0.025f;add(base+side,base-side,tip,dark,green,greenHi);}
  for(int side:{-1,1}){float at=side<0?.48f:.70f,ang=side<0?.10f:pi+.30f,len=side<0?.62f:.55f,width=side<0?.20f:.17f;Vec3 root=stem(at);auto lp=[&](float u,float v){float along=u*len,lateral=(v-.5f)*2*width*std::sin(pi*u);return Vec3{root.x+std::sin(ang)*along+std::cos(ang)*lateral,root.y+.04f*std::sin(pi*u),root.z+.10f*u-.16f*u*u};};constexpr int nx=18,ny=7;for(int i=0;i<nx;i++)for(int j=0;j<ny;j++){float u=i/float(nx),v=j/float(ny);Vec3 a=lp(u,v),b=lp(u+1.f/nx,v),c=lp(u,v+1.f/ny),d=lp(u+1.f/nx,v+1.f/ny);Color m=mix(dark,greenHi,.25f+.55f*(1-2*std::abs(v-.5f)));add(a,b,c,m,green,m);add(c,b,d,m,green,m);}for(int k=1;k<6;k++){float u=k/7.f;line(lp(0,.5f),lp(u,.5f),.003f,greenHi);line(lp(u,.5f),lp(std::min(1.f,u+.15f),.93f),.002f,greenHi);}}
  if(!head)return out;
  petalLayer=true;
  const float bud=std::clamp(bloom,0.f,1.f),headZ=.18f;const Color shadow{.35f,.018f,.035f},red{.88f,.065f,.13f},pink{1.f,.36f,.39f};
  auto petal=[&](float theta,float x){float S=(theta+2*pi)/(17*pi),mod=std::fmod(3.6f*theta,2*pi);if(mod<0)mod+=2*pi;float m=mod/pi;float outline=1.f-.5f*std::pow(1.25f*std::pow(1-m,2)-.25f,2.f);float po=.88f*pi*.5f*std::exp(-theta/(8*pi)),pb=.12f+.32f*std::pow(1-S,2);float k=smooth(0.f,1.f,bud*1.4f-S*.4f);float phi=pb+(po-pb)*k+.022f*std::sin(time*.5f+theta*.6f)*k;float curl=1.95653f*x*x*std::pow(1.27689f*x-1,2.f)*std::sin(phi);float br=(.11f+.24f*std::pow(1-S,.8f))*std::sin(pi*std::pow(x,.62f))+.05f*std::pow(1-S,3.f)*std::pow(x,4.f),bz=1.05f*x*(.88f+.12f*outline);float r=outline*(x*std::sin(phi)+curl*std::cos(phi)),z=outline*(x*std::cos(phi)-curl*std::sin(phi));r=br+(r-br)*k;z=bz+(z-bz)*k;return Vec3{.52f*r*std::sin(theta),.52f*r*std::cos(theta),headZ+.52f*z};};
  constexpr int an=160,rad=14;for(int i=0;i<an;i++)for(int j=0;j<rad;j++){float t0=-2*pi+17*pi*i/an,t1=-2*pi+17*pi*(i+1)/an,x0=j/float(rad),x1=(j+1.f)/rad;Vec3 a=petal(t0,x0),b=petal(t1,x0),c=petal(t0,x1),d=petal(t1,x1);float shade=.34f+.52f*(.5f+.5f*std::sin(t0*.55f+i*.02f));Color c0=mix(shadow,red,shade),c1=mix(red,pink,std::clamp((x1-.72f)*2.4f,0.f,.55f));add(a,c,b,c0,c1,c0);add(b,c,d,c0,c1,c1);}
  // Fine midribs and rolled tips expose the individual spiral petals in the
  // ASCII shading instead of letting the overlapping surface read as a disk.
  const float petalStep=2*pi/3.6f;for(int k=-3;k<31;k++){float center=(pi+2*pi*k)/3.6f;if(center< -2*pi||center>15*pi)continue;Vec3 prev=petal(center,.20f);for(int j=1;j<=9;j++){float x=.20f+.76f*j/9.f;Vec3 p=petal(center,x);line(prev,p,.0032f,mix(red,pink,.72f));prev=p;}for(int j=-4;j<=4;j++){float theta=center+petalStep*.45f*j/4.f;Vec3 a=petal(theta,.98f-(std::abs(j)*.012f)),b=petal(theta+petalStep*.45f/4.f,.98f-(std::abs(j+1)*.012f));line(a,b,.0023f,mix(red,pink,.55f));}}
  // The reference's spiral shell supplies the overlapping base. Individual
  // sculpted outer, middle and inner petals clarify the lobes while opening
  // progressively from the same closed bud.
  const float spread=smooth(.04f,.92f,bud);
  auto petalPoint=[&](float angle,float length,float width,float layer,float u,float v){float radial=.035f+u*(.13f+length*spread),half=width*(.16f+.84f*spread)*std::sin(pi*std::pow(std::max(0.f,u),.72f));float side=v*half;float x=radial*std::cos(angle)-side*std::sin(angle),y=radial*std::sin(angle)+side*std::cos(angle);float fold=.06f+.045f*(1-v*v)+.19f*(1-spread)*std::sin(pi*u)-.18f*spread*u*u+.016f*std::sin(time*.32f+angle+u*3)*spread;return Vec3{x,y,headZ+layer+fold};};
  auto petalLayerMesh=[&](int count,float length,float width,float layer,float phase,int rows,int cols){for(int k=0;k<count;k++){float angle=phase+2*pi*k/count;for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){float u=i/float(rows),v=-1.f+2.f*j/cols;Vec3 a=petalPoint(angle,length,width,layer,u,v),b=petalPoint(angle,length,width,layer,(i+1.f)/rows,v),c=petalPoint(angle,length,width,layer,u,v+2.f/cols),d=petalPoint(angle,length,width,layer,(i+1.f)/rows,v+2.f/cols);float edge=std::abs(v),crease=std::exp(-edge*edge*9.f);Color base=mix(shadow,red,.5f+.28f*std::sin(angle*2+k)),center=mix(base,pink,.20f*crease);add(a,b,c,base,center,base);add(c,b,d,base,center,base);}}};
  petalLayerMesh(9,.62f,.28f,.00f,.12f,14,8);petalLayerMesh(7,.48f,.24f,.045f,.47f,12,7);petalLayerMesh(5,.34f,.19f,.085f,.20f,10,6);
  float opening=smooth(0.f,1.f,bud*1.55f);for(int k=0;k<5;k++){float ang=2*pi*k/5;for(int i=0;i<12;i++)for(int j=0;j<5;j++){float u=i/12.f,v=j/5.f;auto sep=[&](float q,float w){float r=.10f+.34f*q,lateral=(w-.5f)*.15f*std::sin(pi*q),drop=opening*q*.27f;return Vec3{r*std::cos(ang)-lateral*std::sin(ang),r*std::sin(ang)+lateral*std::cos(ang),headZ-.02f+q*.12f-drop};};Vec3 a=sep(u,v),b=sep(u+1.f/12,v),c=sep(u,v+1.f/5),d=sep(u+1.f/12,v+1.f/5);add(a,b,c,green,greenHi,green);add(c,b,d,green,greenHi,greenHi);}}
  return out;
}
}

void Renderer::rasterize(const Triangle& t,const Settings& s,std::vector<float>& depth,std::vector<float>& rr,std::vector<float>& gg,std::vector<float>& bb,std::vector<char>& chars)const{
  auto project=[&](Vec3 p){float x=p.x*std::cos(s.angle)-p.y*std::sin(s.angle),z=p.x*std::sin(s.angle)+p.y*std::cos(s.angle)+3.5f;float f=1.9f/z;return Vec3{(x*f*.5f+.5f)*s.width,(.55f-p.z*f*.5f)*s.height,z};};
  Vec3 a=project(t.a.position),b=project(t.b.position),c=project(t.c.position);
  int xmin=std::max(0,(int)std::floor(std::min({a.x,b.x,c.x}))),xmax=std::min(s.width-1,(int)std::ceil(std::max({a.x,b.x,c.x})));int ymin=std::max(0,(int)std::floor(std::min({a.y,b.y,c.y}))),ymax=std::min(s.height-1,(int)std::ceil(std::max({a.y,b.y,c.y})));float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);if(std::abs(area)<.0001f)return;
  Vec3 n=norm(t.a.normal+t.b.normal+t.c.normal);n={n.x*std::cos(s.angle)-n.y*std::sin(s.angle),n.x*std::sin(s.angle)+n.y*std::cos(s.angle),n.z};Vec3 light=norm({-.4f,-.7f,.9f}),view=norm({0,-1.f,0}),half=norm(light+view);float diffuse=std::abs(dot(n,light));float specular=std::pow(std::max(0.f,dot(n,half)),20.f);float rim=std::pow(1.f-std::abs(dot(n,view)),2.f);float illumination=std::clamp((.40f+.86f*diffuse+.26f*specular+.12f*rim)*s.light,0.f,1.45f);int glyphs=std::max(1,(int)glyphCount(s.charset));
  for(int y=ymin;y<=ymax;y++)for(int x=xmin;x<=xmax;x++){float px=x+.5f,py=y+.5f,w1=((b.x-px)*(c.y-py)-(b.y-py)*(c.x-px))/area,w2=((c.x-px)*(a.y-py)-(c.y-py)*(a.x-px))/area,w3=1-w1-w2;if(w1<0||w2<0||w3<0)continue;float inverseDepth=w1/a.z+w2/b.z+w3/c.z;int idx=y*s.width+x;if(inverseDepth<=depth[idx])continue;
    float opacity=s.opacity*(w1*t.a.opacity+w2*t.b.opacity+w3*t.c.opacity),density=s.density*(w1*t.a.density+w2*t.b.density+w3*t.c.density);uint32_t hash=(uint32_t(x)*73856093u)^(uint32_t(y)*19349663u);float threshold=float(hash)*(1.f/4294967295.f);if(threshold<s.dissolve*.72f)continue;
    float tr=w1*t.a.r+w2*t.b.r+w3*t.c.r,tg=w1*t.a.g+w2*t.b.g+w3*t.c.g,tb=w1*t.a.b+w2*t.b.b+w3*t.c.b;float materialLuma=tr*.2126f+tg*.7152f+tb*.0722f;float brightness=std::clamp((.035f+.965f*materialLuma)*illumination*density*opacity,0.f,1.f);if(brightness<.025f)continue;depth[idx]=inverseDepth;
    rr[idx]=std::clamp(tr*illumination*opacity,0.f,1.f);gg[idx]=std::clamp(tg*illumination*opacity,0.f,1.f);bb[idx]=std::clamp(tb*illumination*opacity,0.f,1.f);int ci=std::clamp((int)(brightness*(glyphs-1)),0,glyphs-1);chars[idx]=asciiGlyph(s.charset,ci);
  }
}

std::string Renderer::renderMesh(Settings s,const std::vector<Triangle>& mesh)const {
  s.width=std::clamp(s.width,24,240);s.height=std::clamp(s.height,16,150);
  std::vector<float>d(s.width*s.height,0),r(s.width*s.height),g(s.width*s.height),b(s.width*s.height);
  std::vector<char>c(s.width*s.height,' ');
  for(const auto& triangle:mesh)rasterize(triangle,s,d,r,g,b,c);
  return serialize(s,c,r,g,b);
}

std::vector<uint32_t> Renderer::renderShowcaseCells(Settings s,float time)const {
  using namespace choreography;
  const int w=std::clamp(s.width,24,320),h=std::clamp(s.height,16,180);s.width=w*2;s.height=h*2;s.time=time;s.angle=.025f*std::sin(time*camera_drift_rate);
  const int sw=s.width,sh=s.height;std::vector<float>d(sw*sh,0),r(sw*sh),g(sw*sh),b(sw*sh);std::vector<char>c(sw*sh,' ');
  const float butterflyIn=smooth(butterfly_in,butterfly_in+2.f,time);
  const float butterflyOut=1.f-smooth(butterfly_fade,butterfly_gone,time);
  // Keep the opening butterfly fully in frame; its former off-screen entry
  // took most of the first scene to become recognizable on a fresh start.
  const float bx=time<butterfly_fade?(-.08f+.42f*smooth(butterfly_in,butterfly_fade,time)+.035f*std::sin(time*.58f)):.34f+smooth(butterfly_fade,butterfly_gone,time)*1.8f;
  const float bz=.70f+.18f*std::sin(time*butterfly_x_drift_rate);
  s.opacity=butterflyIn*butterflyOut;s.dissolve=smooth(butterfly_fade,butterfly_gone,time);
  if(s.opacity>.005f)for(const auto& t:makeButterfly(time,bx,bz,.82f))rasterize(t,s,d,r,g,b,c);

  const float finalFade=1.f-smooth(music_end,darkness,time);
  auto renderMesh=[&](const std::vector<Triangle>& mesh,float opacity=1.f){s.opacity=opacity*finalFade;s.dissolve=0;if(s.opacity>.002f)for(const auto& t:mesh)rasterize(t,s,d,r,g,b,c);};
  auto renderMorph=[&](const std::vector<Triangle>& from,const std::vector<Triangle>& to,float p,int count,float spread,float opacity=1.f){s.opacity=opacity*finalFade;s.dissolve=0;for(const auto& t:morphParticles(from,to,p,time,count,spread))rasterize(t,s,d,r,g,b,c);};
  if(time>fish_in&&time<fish_cloud){
    float fishIn=smooth(fish_in,fish_visible,time);float fx=.38f*std::sin(time*fish_drift_rate),fz=.49f+.11f*std::sin(time*fish_bob_rate);
    const std::array<float,6> starts{{morph_1,morph_2,morph_3,morph_4,morph_5,morph_multi}};
    const std::array<float,6> ends{{morph_1_end,morph_2_end,morph_3_end,morph_4_end,morph_5_end,morph_multi_end}};
    if(time<morph_1)renderMesh(makeBetta(time,fx,fz,.82f),fishIn);
    else {
      int stage=0;while(stage<5&&time>=starts[stage+1])stage++;
      std::vector<Triangle> from,to;
      if(stage==0)from=makeBetta(time,fx,fz,.82f);else from=makeFishForm(time,stage-1,fx,fz,.82f);
      if(stage<5)to=makeFishForm(time,stage,fx,fz,.82f);else to=makeSchool(time);
      if(time>=ends[stage])renderMesh(to,fishIn);
      else renderMorph(from,to,smooth(starts[stage],ends[stage],time),1800,.095f,fishIn);
    }
  }
  if(time>=fish_cloud&&time<stem_form){auto source=makeSchool(time),cloud=makeCloud(time);renderMorph(source,cloud,smooth(fish_cloud,stem_form,time),2100,.14f);}
  if(time>=stem_form&&time<bud_form){auto cloud=makeCloud(time),stem=makeRosePlant(time,0.f,false);renderMorph(cloud,stem,smooth(stem_form,bud_form,time),2400,.075f);}
  if(time>=bud_form){
    float bloom=smooth(bloom_start,bloom_full,time);auto rose=makeRosePlant(time,bloom,true);s.density=2.2f;renderMesh(rose);
  }

  // Resolve a 2x2 supersampled raster into stable character cells. Coverage
  // controls glyph weight; the local luminance gradient selects edge glyphs.
  std::vector<uint32_t> cells(w*h,0);
  const auto lum=[&](int x,int y){int i=y*sw+x;return c[i]==' '?0.f:(r[i]*.2126f+g[i]*.7152f+b[i]*.0722f);};
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    float rr=0,gg=0,bb=0,cover=0;int n=0;
    for(int oy=0;oy<2;oy++)for(int ox=0;ox<2;ox++){int si=(y*2+oy)*sw+x*2+ox;if(c[si]!=' '){cover+=1;rr+=r[si];gg+=g[si];bb+=b[si];}n++;}
    if(cover==0)continue;float occupancy=cover/4.f;rr/=cover;gg/=cover;bb/=cover;
    float brightness=std::clamp((rr*.2126f+gg*.7152f+bb*.0722f)*(.55f+.45f*occupancy),0.f,1.f);
    float gx=lum(std::min(sw-1,x*2+2),y*2)-lum(std::max(0,x*2-1),y*2);
    float gy=lum(x*2,std::min(sh-1,y*2+2))-lum(x*2,std::max(0,y*2-1));
    char ch;
    if(std::abs(gx)+std::abs(gy)>.42f){if(std::abs(gx)>std::abs(gy))ch='-';else if(gx*gy>0)ch='\\';else ch='/';}
    else {int gi=std::clamp((int)(brightness*float(std::max(1,(int)glyphCount(s.charset)-1))),0,std::max(0,(int)glyphCount(s.charset)-1));ch=asciiGlyph(s.charset,gi);}
    uint32_t R=(uint32_t)(std::clamp(rr,0.f,1.f)*255),G=(uint32_t)(std::clamp(gg,0.f,1.f)*255),B=(uint32_t)(std::clamp(bb,0.f,1.f)*255);
    cells[y*w+x]=(uint32_t(uint8_t(ch))<<24)|(R<<16)|(G<<8)|B;
  }
  const std::string message="For someone very special";
  if(time>message_in){float elapsed=time-message_in;int visible=std::min((int)message.size(),(int)(elapsed/(message_full-message_in)*message.size())+1);int start=std::max(0,(w-(int)message.size())/2);int row=std::clamp((int)(h*.91f),0,h-1);for(int i=0;i<visible&&start+i<w;i++){float charT=elapsed-(message_full-message_in)*i/message.size();float alpha=smooth(0.f,message_letter_fade,charT)*finalFade;uint32_t shade=uint32_t((.38f+.48f*alpha)*255.f);uint32_t v=(uint32_t(uint8_t(message[i]))<<24)|(shade<<16)|(shade<<8)|shade;cells[row*w+start+i]=v;}}
  return cells;
}

std::string Renderer::renderShowcase(Settings s,float time)const {
  s.width=std::clamp(s.width,24,320);s.height=std::clamp(s.height,16,180);
  auto cells=renderShowcaseCells(s,time);return serializeCells(s,cells);
}
}
