#include "engine.hpp"
#include <cstdlib>
#include <iostream>
int main(int argc,char** argv){ascii::Renderer renderer;ascii::Settings settings;settings.width=argc>2?std::atoi(argv[2]):120;settings.height=argc>3?std::atoi(argv[3]):68;float time=argc>1?std::strtof(argv[1],nullptr):60.f;std::cout<<renderer.renderShowcase(settings,time)<<'\n';}
