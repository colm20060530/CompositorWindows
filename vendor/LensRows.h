#pragma once
#include "LensPixels.h"
// Windows row-range entry point; coordinates and sampling remain the original full image.
void lens_distort_rows(const uint8_t*,uint8_t*,size_t,size_t,size_t,double,size_t,size_t);
