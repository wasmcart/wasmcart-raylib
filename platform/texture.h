#pragma once
// GLES2 luminance formats are translated to RED/RG on some WasmCart players.
// Expand on upload so text, sprites and later subimage updates retain alpha.
#include <stdlib.h>
#include <stdint.h>
static unsigned char *expand_gray(GLenum fmt, int w, int h, const unsigned char *src)
{
    if (!src || w <= 0 || h <= 0 || (size_t)w > SIZE_MAX/4/h) return NULL;
    unsigned char *dst = (unsigned char *)malloc((size_t)w*h*4);
    if (!dst) return NULL;
    for (int i=0; i<w*h; i++) {
        dst[4*i] = dst[4*i+1] = dst[4*i+2] = *src++;
        dst[4*i+3] = fmt == GL_LUMINANCE_ALPHA ? *src++ : 255;
    }
    return dst;
}

static inline void cart_image(GLenum target, GLint level, GLint internal, GLsizei w,
                             GLsizei h, GLint border, GLenum fmt, GLenum type, const void *pixels)
{
    if (type == GL_UNSIGNED_BYTE && (fmt == GL_LUMINANCE || fmt == GL_LUMINANCE_ALPHA)) {
        unsigned char *rgba = expand_gray(fmt,w,h,(const unsigned char *)pixels);
        glTexImage2D(target,level,GL_RGBA,w,h,border,GL_RGBA,type,rgba);
        free(rgba);
    } else glTexImage2D(target,level,internal,w,h,border,fmt,type,pixels);
}

static inline void cart_sub_image(GLenum target, GLint level, GLint x, GLint y, GLsizei w,
                                 GLsizei h, GLenum fmt, GLenum type, const void *pixels)
{
    if (type == GL_UNSIGNED_BYTE && (fmt == GL_LUMINANCE || fmt == GL_LUMINANCE_ALPHA)) {
        unsigned char *rgba = expand_gray(fmt,w,h,(const unsigned char *)pixels);
        if (rgba) glTexSubImage2D(target,level,x,y,w,h,GL_RGBA,type,rgba);
        free(rgba);
    } else glTexSubImage2D(target,level,x,y,w,h,fmt,type,pixels);
}

#define glTexImage2D cart_image
#define glTexSubImage2D cart_sub_image
