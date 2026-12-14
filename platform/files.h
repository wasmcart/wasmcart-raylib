#pragma once
#include "raylib.h"
#define PATH_CAP 4096
const char *cart_cwd(void);
int cart_cd(const char *path);
int cart_mkdir(const char *path);
int cart_remove(const char *path);
int cart_move(const char *src, const char *dst);
bool cart_directory(const char *path);
FilePathList cart_list(const char *base, const char *filter, bool recursive);
bool cart_path(char *out, const char *path);
unsigned char *cart_read(const char *path, int *n);
bool cart_write(const char *path, const void *data, int n);
