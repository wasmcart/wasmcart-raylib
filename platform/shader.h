// Match the ES 300 default vertex/fragment shaders on *all* players. Older
// raylib resources use ES 100, including "# version 100" and custom matrix
// functions whose names became built-ins in ES 300. This covers the common
// raylib vocabulary, not arbitrary desktop GLSL or a full preprocessor.
#include <ctype.h>

// Replacements never grow. Keep offsets within the source line unchanged.
static void replace_token(char *code, const char *from, const char *to)
{
    size_t n = strlen(from), len = strlen(to);
    if (len>n) return;
    for (char *p=code; (p=strstr(p,from)); p+=n) {
        if (p!=code && (isalnum((unsigned char)p[-1]) || p[-1]=='_')) continue;
        if (isalnum((unsigned char)p[n]) || p[n]=='_') continue;
        memcpy(p,to,len);
        memset(p+len,' ',n-len);
    }
}

static void cart_shader_source(GLuint shader, const char *code, int type)
{
    const char *v = code + strspn(code, " \t\r\n");
    if (*v=='#') {
        v++;
        v += strspn(v," \t");
    }
    if (strncmp(v,"version 100",11) || !isspace((unsigned char)v[11])) {
        glShaderSource(shader,1,&code,NULL);
        return;
    }

    char *body = RL_MALLOC(strlen(v)+1);
    if (!body) return;
    strcpy(body,v+11);
    for (char *ext=body; (ext=strstr(ext,"#extension")); ext++) {
        size_t n = strcspn(ext,"\r\n");
        if (!strncmp(ext,"#extension GL_EXT_frag_depth ",29) ||
            !strncmp(ext,"#extension GL_OES_standard_derivatives ",39))
            memset(ext,' ',n);
    }
    bool fragment = type == GL_FRAGMENT_SHADER;
    bool output = fragment && strstr(body,"gl_FragColor");
    if (strstr(body,"mat3 inverse(")) replace_token(body,"inverse","wcInv33");
    if (strstr(body,"mat3 transpose(")) replace_token(body,"transpose","wcTrans33");
    replace_token(body,"attribute","in");
    replace_token(body,"varying",fragment ? "in" : "out");
    replace_token(body,"texture2D","texture");
    replace_token(body,"textureCube","texture");
    replace_token(body,"gl_FragDepthEXT","gl_FragDepth");
    if (output) replace_token(body,"gl_FragColor","wcColor");
    const char *parts[] = {output ? "#version 300 es\nout mediump vec4 wcColor;" : "#version 300 es", body};
    glShaderSource(shader,2,parts,NULL);
    RL_FREE(body);
}
