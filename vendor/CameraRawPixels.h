#pragma once
#include <stdint.h>
#include <stddef.h>
void adjust_camera_raw(uint8_t*,size_t,size_t,size_t,double,double,double,double,double,double,double,double,double,double,double,int);
typedef int (*CameraRawCancel)(void*);
int camera_raw_effects_checked(uint8_t*,size_t,size_t,size_t,double,double,double,double,int,double,double,double,double,double,double,double,double,int,double,CameraRawCancel,void*);
