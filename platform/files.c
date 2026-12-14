// Named saves shadow packaged assets. Each record holds a pair of u32 lengths,
// then the name and payload. A zero name length terminates the list.
#include "cart.h"
#include "files.h"
#include <stdlib.h>
#include <string.h>

// Canonical names never escape the cartridge root. Return absolute paths
// to the game, but strip the leading slash when addressing WasmCart.
static char cwd[PATH_CAP] = "/";

bool cart_path(char *out, const char *path)
{
    if (!path || !*path) return false;
    strcpy(out, *path=='/' ? "/" : cwd);
    size_t n = strlen(out);
    while (*path) {
        path += strspn(path, "/");
        size_t len = strcspn(path, "/");
        if (len == 2 && !memcmp(path,"..",2)) {
            if (n == 1) return false;
            while (n>1 && out[n-1]!='/') n--;
            if (n>1) n--;
        } else if (len && !(len == 1 && *path == '.')) {
            if (n+len+1 >= PATH_CAP) return false;
            if (n>1) out[n++] = '/';
            memcpy(out+n,path,len);
            n += len;
        }
        path += len;
    }
    out[n] = 0;
    return true;
}

const char *cart_cwd(void) { return cwd; }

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
    char absolute[PATH_CAP];
    if (!cart_path(absolute,path)) return -1;
    const char *name = absolute+1;
    Lookup l = lookup(name);
    if (l.found) return (int)l.length;
    return *name ? wc_asset_size(name, strlen(name)) : -1;
}

unsigned char *cart_read(const char *path, int *count)
{
    if (count) *count = 0;
    char absolute[PATH_CAP];
    if (!cart_path(absolute,path)) return NULL;
    const char *name = absolute+1;
    int n = cart_size(absolute);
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

bool cart_write(const char *path, const void *bytes, int n)
{
    char absolute[PATH_CAP];
    if (!cart_path(absolute,path)) return false;
    const char *name = absolute+1;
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

static char *load_text(const char *path) { return (char *)cart_read(path, NULL); }
static bool save_text(const char *path, const char *s) { return s && cart_write(path, s, strlen(s)); }

void cart_files_init(void)
{
    SetLoadFileDataCallback(cart_read);
    SetLoadFileTextCallback(load_text);
    SetSaveFileDataCallback(cart_write);
    SetSaveFileTextCallback(save_text);
}

int cart_remove(const char *path)
{
    char abs[PATH_CAP];
    if (!cart_path(abs,path)) return -1;
    Lookup l = lookup(abs+1);
    if (!l.found) return -1;
    unsigned n = 8 + strlen(abs+1) + l.length;
    memmove(saveData+l.offset, saveData+l.offset+n, l.end-l.offset-n);
    memset(saveData+l.end-n, 0, n);
    return 0;
}

int cart_move(const char *src, const char *dst)
{
    char a[PATH_CAP], b[PATH_CAP];
    if (!cart_path(a,src) || !cart_path(b,dst) || !lookup(a+1).found) return -1;
    if (!strcmp(a,b)) return 0;
    int n;
    unsigned char *bytes = cart_read(a,&n);
    if (!bytes) return -1;
    unsigned char *backup = MemAlloc(info.save_size);
    if (!backup) { MemFree(bytes); return -1; }
    memcpy(backup,saveData,info.save_size);
    bool ok = !cart_remove(a) && cart_write(b,bytes,n);
    if (!ok) memcpy(saveData,backup,info.save_size);
    MemFree(backup);
    MemFree(bytes);
    return ok ? 0 : -1;
}

// Empty directories created at runtime live until the cart unloads.
// Nonempty parents can always be inferred from their files.
static FilePathList dirs;

static void add(FilePathList *list, const char *path, size_t len)
{
    for (unsigned i=0; i<list->count; i++)
        if (strlen(list->paths[i])==len && !memcmp(list->paths[i],path,len)) return;
    char **paths = MemRealloc(list->paths, (list->count+1)*sizeof(char *));
    if (!paths) return;
    list->paths = paths;
    char *copy = MemAlloc(len+1);
    if (!copy) return;
    memcpy(copy,path,len);
    copy[len]=0;
    paths[list->count++] = copy;
}

static void include_path(FilePathList *list, const char *path, const char *base,
                         const char *filter, bool recursive, bool directory)
{
    size_t len = strlen(base);
    if (len && (strncmp(path,base,len) || path[len]!='/')) return;
    const char *part = path + len + !!len;
    if (!*part) return;
    bool all = !filter || !*filter || !strcmp(filter,"*.*");
    bool showDirs = all || !strcmp(filter,"DIRS*");
    const char *slash;
    while ((slash = strchr(part,'/'))) {
        if (showDirs) add(list,path,slash-path);
        if (!recursive) return;
        part = slash+1;
    }
    if (directory ? showDirs : (all || !strcmp(filter,"FILES*") || IsFileExtension(path,filter)))
        add(list,path,strlen(path));
}

FilePathList cart_list(const char *base, const char *filter, bool recursive)
{
    FilePathList list = {0};
    char abs[PATH_CAP];
    if (!cart_path(abs,base)) return list;
    char *files = load_text("/_filelist.txt");
    if (files) {
        char *next;
        for (char *p=strtok_r(files,"\r\n",&next); p; p=strtok_r(NULL,"\r\n",&next))
            include_path(&list,p,abs+1,filter,recursive,false);
        MemFree(files);
    }
    unsigned end = lookup("").end;
    for (unsigned at=0; at<end;) {
        unsigned size[2];
        memcpy(size,saveData+at,8);
        if (size[0]<PATH_CAP) {
            char name[PATH_CAP];
            memcpy(name,saveData+at+8,size[0]);
            name[size[0]]=0;
            include_path(&list,name,abs+1,filter,recursive,false);
        }
        at += 8+size[0]+size[1];
    }
    for (unsigned i=0; i<dirs.count; i++)
        include_path(&list,dirs.paths[i],abs+1,filter,recursive,true);
    // Make returned paths usable from the same current directory.
    size_t prefix = strlen(cwd);
    for (unsigned i=0; i<list.count; i++) {
        char *s = list.paths[i];
        if (prefix==1) continue;
        if (!strncmp(s,cwd+1,prefix-1) && s[prefix-1]=='/')
            memmove(s,s+prefix,strlen(s+prefix)+1);
        else {
            char *full = MemAlloc(strlen(s)+2);
            if (full) { full[0]='/'; strcpy(full+1,s); MemFree(s); list.paths[i]=full; }
        }
    }
    return list;
}

bool cart_directory(const char *path)
{
    char abs[PATH_CAP];
    if (!cart_path(abs,path)) return false;
    if (!abs[1]) return true;
    for (unsigned i=0; i<dirs.count; i++) if (!strcmp(abs+1,dirs.paths[i])) return true;
    FilePathList list = cart_list(abs,NULL,false);
    bool exists = list.count>0;
    UnloadDirectoryFiles(list);
    return exists;
}

int cart_mkdir(const char *path)
{
    char abs[PATH_CAP];
    if (!cart_path(abs,path) || FileExists(abs)) return -1;
    if (!cart_directory(abs)) add(&dirs,abs+1,strlen(abs+1));
    return cart_directory(abs) ? 0 : -1;
}

int cart_cd(const char *path)
{
    char abs[PATH_CAP];
    if (!cart_path(abs,path) || !cart_directory(abs)) return -1;
    strcpy(cwd,abs);
    return 0;
}

// Upstream OBJ loading changes to the model directory while reading its .mtl.
int __wrap_chdir(const char *path) { return cart_cd(path); }
