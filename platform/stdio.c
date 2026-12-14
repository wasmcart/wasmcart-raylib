// Adapt libc streams used by third-party loaders such as tinyobj's MTL
// reader. Writes commit to the named save region at fclose.
#define _GNU_SOURCE
#include "cart.h"
#include "files.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>

typedef struct {
    char path[PATH_CAP];
    unsigned char *bytes;
    size_t size, pos;
    bool append, dirty, failed;
} Stream;

static ssize_t read_bytes(void *cookie, char *dst, size_t n)
{
    Stream *f = cookie;
    if (f->pos >= f->size) return 0;
    if (n > f->size-f->pos) n = f->size-f->pos;
    memcpy(dst, f->bytes+f->pos, n);
    f->pos += n;
    return n;
}

static ssize_t write_bytes(void *cookie, const char *src, size_t n)
{
    Stream *f = cookie;
    if (f->append) f->pos = f->size;
    if (f->pos > info.save_size || n > info.save_size-f->pos) goto fail;
    if (f->pos+n > f->size) {
        unsigned char *p = MemRealloc(f->bytes,f->pos+n);
        if (!p) goto fail;
        if (f->pos>f->size) memset(p+f->size,0,f->pos-f->size);
        f->bytes = p;
        f->size = f->pos+n;
    }
    if (n) memcpy(f->bytes+f->pos,src,n);
    f->pos += n;
    f->dirty = true;
    return n;
fail:
    f->failed = true;
    return -1;
}

static int seek_bytes(void *cookie, off_t *offset, int whence)
{
    Stream *f = cookie;
    if (whence!=SEEK_SET && whence!=SEEK_END && whence!=SEEK_CUR) return -1;
    off_t base = whence==SEEK_SET ? 0 : whence==SEEK_END ? f->size : f->pos;
    if (*offset < -base || *offset > INT_MAX-base) return -1;
    f->pos = *offset += base;
    return 0;
}

static int close_bytes(void *cookie)
{
    Stream *f = cookie;
    bool ok = !f->failed && (!f->dirty || cart_write(f->path,f->bytes,f->size));
    MemFree(f->bytes);
    MemFree(f);
    return ok ? 0 : -1;
}

FILE *__wrap_fopen(const char *path, const char *mode)
{
    if (!mode || !*mode || !strchr("rwa",*mode)) return NULL;
    Stream *f = MemAlloc(sizeof *f);
    if (!f) return NULL;
    memset(f,0,sizeof *f);
    if (!cart_path(f->path,path) || !f->path[1]) { MemFree(f); return NULL; }
    f->append = *mode=='a';
    if (*mode!='w') {
        int n = 0;
        f->bytes = cart_read(f->path,&n);
        if (!f->bytes && !f->append) { MemFree(f); return NULL; }
        f->size = n;
    }
    FILE *stream = fopencookie(f,mode,(cookie_io_functions_t){read_bytes,write_bytes,seek_bytes,close_bytes});
    if (!stream) { close_bytes(f); return NULL; }
    f->dirty = !f->bytes;
    return stream;
}
