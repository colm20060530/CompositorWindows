#pragma once
#include <stddef.h>
#include <stdint.h>
void adjust_camera_raw_curve_color(uint8_t*,size_t,size_t,size_t,const float*,const float*,const float*,const float*,double,const float*,int,const float*,const float*,double,double,int);
void adjust_camera_raw_calibration(uint8_t*,size_t,size_t,size_t,double,double,double,double,double,double,double,int);
