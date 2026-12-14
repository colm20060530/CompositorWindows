#pragma once
#include "core.h"
namespace comp {
bool hasDownsampleAvx2();
// Isolated AVX2 translation unit; call only after CPU and OS state checks.
void downsampleImageRowsAvx2(const Image&,Image&,PixelRect,const double*);
}
