#pragma once
#include "wasmcart.h"

extern wc_pad_t pads[4];
extern wc_pointer_t pointers[10];
extern wc_wheel_t wheel;
extern wc_time_t clockInfo;
extern unsigned char keys[32];
extern wc_info_t info;
extern int cart_initializing;
extern unsigned char saveData[];
void cart_files_init(void);
int cart_size(const char *path);
void cart_wait(double seconds);
void cart_present(double target);
void cart_mix(float *samples, unsigned frames);
