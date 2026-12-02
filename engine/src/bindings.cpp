#include "engine.hpp"
#include <emscripten.h>

static ascii::Renderer renderer;
extern "C" EMSCRIPTEN_KEEPALIVE const char* render_showcase(int width,int height,float time,const char* charset){
  static std::string frame;
  ascii::Settings settings;
  settings.width=width;settings.height=height;
  if(charset)settings.charset=charset;
  frame=renderer.renderShowcase(settings,time);
  return frame.c_str();
}
extern "C" EMSCRIPTEN_KEEPALIVE int render_showcase_cells(int width,int height,float time,const char* charset,uint32_t* output){
  ascii::Settings settings;
  settings.width=width;settings.height=height;
  if(charset)settings.charset=charset;
  auto cells=renderer.renderShowcaseCells(settings,time);
  std::copy(cells.begin(),cells.end(),output);
  return static_cast<int>(cells.size());
}
