// Named saves shadow packaged assets. Each record holds a pair of u32 lengths,
// then the name and payload. A zero name length terminates the list.
#include "cart.h"
#include "raylib.h"
#include <string.h>

static const char *clean(const char *name)
{
    if (!name) return "";
    while (!strncmp(name, "./", 2)) name += 2;
    return name;
}

typedef struct { unsigned offset, length, end; bool found; } Lookup;

static Lookup lookup(const char *name)
{
    Lookup l = {0};
    unsigned n = strlen(name);
    while (info.save_size - l.end >= 8) {
        unsigned size[2];
        memcpy(size, saveData + l.end, 8);
        unsigned left = info.save_size - l.end - 8;
        if (!size[0] || size[0] > left || size[1] > left - size[0]) break;
        if (n == size[0] && !memcmp(saveData + l.end + 8, name, n)) {
            l.found = true;
            l.offset = l.end;
            l.length = size[1];
        }
        l.end += 8 + size[0] + size[1];
    }
    return l;
}

int cart_size(const char *path)
{
    const char *name = clean(path);
    Lookup l = lookup(name);
    if (l.found) return (int)l.length;
    return *name ? wc_asset_size(name, strlen(name)) : -1;
}

static unsigned char *load(const char *path, int *count)
{
    if (count) *count = 0;
    const char *name = clean(path);
    int n = cart_size(name);
    if (n < 0) return NULL;
    unsigned char *bytes = MemAlloc((unsigned)n + 1);
    if (!bytes) return NULL;
    Lookup l = lookup(name);
    if (l.found) memcpy(bytes, saveData + l.offset + 8 + strlen(name), n);
    else if (n && wc_load_asset(name, strlen(name), bytes, n) != n) {
        MemFree(bytes);
        return NULL;
    }
    bytes[n] = 0;
    if (count) *count = n;
    return bytes;
}

static bool save(const char *path, const void *bytes, int n)
{
    const char *name = clean(path);
    unsigned len = strlen(name);
    if (!len || n < 0 || (n && !bytes)) return false;
    Lookup l = lookup(name);
    unsigned old = l.found ? 8 + len + l.length : 0;
    unsigned space = info.save_size - l.end + old;
    if (space < 8 || len > space - 8 || (unsigned)n > space - 8 - len) return false;
    if (old) {
        memmove(saveData + l.offset, saveData + l.offset + old, l.end - l.offset - old);
        l.end -= old;
    }
    unsigned size[] = {len, n};
    unsigned char *p = saveData + l.end;
    memcpy(p, size, 8);
    memcpy(p + 8, name, len);
    if (n) memcpy(p + 8 + len, bytes, n);
    memset(p + 8 + len + n, 0, space - 8 - len - n);
    return true;
}

static char *load_text(const char *path) { return (char *)load(path, NULL); }
static bool save_text(const char *path, const char *s) { return s && save(path, s, strlen(s)); }

void cart_files_init(void)
{
    SetLoadFileDataCallback(load);
    SetLoadFileTextCallback(load_text);
    SetSaveFileDataCallback(save);
    SetSaveFileTextCallback(save_text);
}
