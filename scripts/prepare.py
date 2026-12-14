"""Generate patched translation units, leaving the pinned upstream tree pristine."""
from pathlib import Path
import re

src = Path('.deps/raylib-6.2/src')
out = Path('build')
(out / 'GLES3').mkdir(parents=True, exist_ok=True)

def region(text, start, end, replacement):
    a = text.index(start)
    b = text.index(end, a + len(start))
    return text[:a] + replacement + text[b:]

def body(text, signature, replacement):
    return region(text, signature + '\n{', '\n}', signature + '\n{\n    ' + replacement)

# Keep Khronos prototypes and pointer types. Give the linker explicit host imports.
gl = Path('.deps/GLES3/gl3.h').read_text()
gl = re.sub(r'^GL_APICALL (.*?GL_APIENTRY (gl\w+) \()',
            r'__attribute__((import_module("gl"), import_name("\2"))) GL_APICALL \1',
            gl, flags=re.M)
for i in range(1, 4):
    name = f'glVertexAttrib{i}fv'
    args = ', '.join(f'v[{j}]' for j in range(i))
    gl = re.sub(r'^.*GL_APIENTRY ' + name + r' .*$',
                f'static inline void {name}(GLuint index, const GLfloat *v) {{ glVertexAttrib{i}f(index, {args}); }}',
                gl, flags=re.M)
gl += '\n#include "texture.h"\n'
(out / 'GLES3/gl3.h').write_text(gl)

core = (src / 'rcore.c').read_text()
core = core.replace('#include "platforms/rcore_memory.c"', '#include "rcore_wasmcart.c"')
core = core.replace('defined(PLATFORM_MEMORY)', 'defined(PLATFORM_WASMCART)')
core = core.replace('PLATFORM: MEMORY', 'PLATFORM: WASMCART')
core = region(core, '    // Frame time control system', '    PollInputEvents();', '')
core = body(core, 'void WaitTime(double seconds)', 'cart_wait(seconds);')
core = body(core, 'bool FileExists(const char *fileName)', 'return cart_size(fileName) >= 0;')
core = body(core, 'int GetFileLength(const char *fileName)', 'int n = cart_size(fileName); return n < 0 ? 0 : n;')
for signature, implementation in {
    'const char *GetWorkingDirectory(void)': 'return cart_cwd();',
    'const char *GetApplicationDirectory(void)': 'return "/";',
    'int ChangeDirectory(const char *dirPath)': 'return cart_cd(dirPath);',
    'int MakeDirectory(const char *dirPath)': 'return cart_mkdir(dirPath);',
    'bool DirectoryExists(const char *dirPath)': 'return cart_directory(dirPath);',
    'bool IsPathDirectory(const char *path)': 'return cart_directory(path);',
    'bool IsPathFile(const char *path)': 'return FileExists(path);',
    'long GetFileModTime(const char *fileName)': 'return 0;',
    'int FileRemove(const char *fileName)': 'return cart_remove(fileName);',
    'int FileRename(const char *fileName, const char *fileRename)': 'return cart_move(fileName,fileRename);',
    'int FileMove(const char *srcPath, const char *dstPath)': 'return cart_move(srcPath,dstPath);',
    'int FileCopy(const char *srcPath, const char *dstPath)': """
    int n = 0;
    unsigned char *p = LoadFileData(srcPath,&n);
    bool ok = p && SaveFileData(dstPath,p,n);
    UnloadFileData(p);
    return ok ? 0 : -1;""",
    'FilePathList LoadDirectoryFilesEx(const char *basePath, const char *filter, bool scanSubdirs)':
        'return cart_list(basePath,filter,scanSubdirs);',
    'unsigned int GetDirectoryFileCountEx(const char *basePath, const char *filter, bool scanSubdirs)': """
    FilePathList list = cart_list(basePath,filter,scanSubdirs);
    unsigned n = list.count;
    UnloadDirectoryFiles(list);
    return n;"""
}.items():
    core = body(core, signature, implementation)
(out / 'rcore.c').write_text(core)

audio = (src / 'raudio.c').read_text()
audio = audio.replace('#define MINIAUDIO_IMPLEMENTATION',
                      '#define MA_NO_THREADING\n#define MA_NO_DEVICE_IO\n#define MINIAUDIO_IMPLEMENTATION')
audio = region(audio, '        ma_context context;', '        bool isReady;', '''
        struct CartDevice {
            unsigned sampleRate;
            struct { ma_format format; unsigned channels, internalPeriodSizeInFrames; } playback;
        } device;
        float volume;
''')
audio = audio.replace('ma_device *pDevice', 'struct CartDevice *pDevice')
audio = body(audio, 'void InitAudioDevice(void)', '''
    AUDIO.System.device.sampleRate = 48000;
    AUDIO.System.device.playback.format = ma_format_f32;
    AUDIO.System.device.playback.channels = 2;
    AUDIO.System.device.playback.internalPeriodSizeInFrames = 512;
    AUDIO.System.volume = 1;
    AUDIO.System.isReady = true;''')
audio = region(audio, '        // Stop the device first', '        AUDIO.System.isReady = false;', '')
audio = re.sub(r'^[ ]*ma_mutex_(un)?lock\(&AUDIO.System.lock\);', '', audio, flags=re.M)
audio = body(audio, 'void SetMasterVolume(float volume)', 'AUDIO.System.volume = volume;')
audio = body(audio, 'float GetMasterVolume(void)', 'return AUDIO.System.volume;')
# The decoder borrows the bytes. Keep them with the stream until unload.
audio = audio.replace('struct rAudioBuffer {', 'struct rAudioBuffer {\n    unsigned char *cartMusic;')
audio = body(audio, 'Music LoadMusicStream(const char *fileName)', '''
    int n = 0;
    unsigned char *bytes = LoadFileData(fileName, &n);
    const char *ext = GetFileExtension(fileName);
    Music m = {0};
    if (bytes && ext) m = LoadMusicStreamFromMemory(ext, bytes, n);
    if (m.stream.buffer) m.stream.buffer->cartMusic = bytes;
    else UnloadFileData(bytes);
    return m;''')
audio = audio.replace('void UnloadMusicStream(Music music)\n{', '''void UnloadMusicStream(Music music)
{
    unsigned char *owned = music.stream.buffer ? music.stream.buffer->cartMusic : NULL;''')
a = audio.index('void UnloadMusicStream(Music music)\n{')
b = audio.index('\n}', a)
audio = audio[:b] + '\n    if (owned) UnloadFileData(owned);' + audio[b:]
audio += '''
void cart_mix(float *samples, unsigned frames)
{
    if (!AUDIO.System.isReady) { memset(samples, 0, frames*2*sizeof(float)); return; }
    OnSendAudioDataToDevice(&AUDIO.System.device, samples, NULL, frames);
    for (unsigned i=0; i<frames*2; ++i) samples[i] *= AUDIO.System.volume;
}
'''
(out / 'raudio.c').write_text(audio)

# GL tracks element array bindings per VAO. Players that also support client
# indices may cache the last explicit bind independently of VAO switches.
# Reassert the batch EBO before any nonzero index offsets can be interpreted
# as client memory by such a player.
rlgl = (src / 'rlgl.h').read_text()
rlgl = rlgl.replace('    // Setup some default shader values', '''
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, batch->vertexBuffer[batch->currentBuffer].vboId[4]);
            // Setup some default shader values''')
rlgl = rlgl.replace('    isGpuReady = true;', '''    isGpuReady = true;
    RLGL.State.glBlendEquation = GL_FUNC_ADD;
    RLGL.State.glBlendEquationRGB = GL_FUNC_ADD;
    RLGL.State.glBlendEquationAlpha = GL_FUNC_ADD;''')
rlgl = rlgl.replace('unsigned int rlLoadShader(const char *code, int type)\n{',
                    '#include "shader.h"\nunsigned int rlLoadShader(const char *code, int type)\n{')
rlgl = rlgl.replace('glShaderSource(shaderId, 1, &code, NULL);', 'cart_shader_source(shaderId, code, type);')
rlgl = rlgl.replace('location = glGetUniformLocation(id, uniformName);',
                    'location = id ? glGetUniformLocation(id, uniformName) : -1;')
rlgl = rlgl.replace('location = glGetAttribLocation(id, attribName);',
                    'location = id ? glGetAttribLocation(id, attribName) : -1;')
(out / 'rlgl.h').write_text(rlgl)
