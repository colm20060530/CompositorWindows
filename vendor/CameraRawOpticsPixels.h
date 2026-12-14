#pragma once
#include <stdint.h>
#include <stddef.h>
void adjust_camera_raw_optics(uint8_t*,size_t,size_t,size_t,int,int,double,double,double,double,double,double,double,double,double,double,double,double);
void camera_raw_optics_chromatic_rows(const uint8_t*,uint8_t*,size_t,size_t,size_t,size_t,size_t);
void camera_raw_optics_color_rows(uint8_t*,size_t,size_t,size_t,double,double,double,double,double,double,double,double,size_t,size_t);
