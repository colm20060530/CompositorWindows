#pragma once
#include <stdint.h>
#include <stddef.h>
void adjust_tonal_contrast(uint8_t*,const uint8_t*,size_t,size_t,size_t,size_t,double,double,double,double);
void adjust_colored_vignette(uint8_t*,size_t,size_t,size_t,double,double,double,double,int,double,double,double,double,double,double,double,double);
void adjust_grain(uint8_t*,size_t,size_t,size_t,double,double,double,uint32_t,double,double,double);
void adjust_gradient_map(uint8_t*,size_t,size_t,size_t,const uint8_t*);
void adjust_black_white(uint8_t*,size_t,size_t,size_t,const float*,int,double,double);
void adjust_color_balance(uint8_t*,size_t,size_t,size_t,const float*,const float*,const float*,int);
