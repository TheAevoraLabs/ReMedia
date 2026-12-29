#pragma once
#include "Pixels.hpp"
namespace remedia {
bool decodePng(const uint8_t*,size_t,bool,std::vector<uint8_t>&,int&,int&);
}
