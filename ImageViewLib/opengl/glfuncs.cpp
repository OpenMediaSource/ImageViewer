#include "glfuncs.h"
#include <cstdio>

// ============================================================================
// Function pointer definitions (matching PFNGLxxxPROC typedefs in glfuncs.h)
// ============================================================================

#define DEFINE_PFN(name) name = NULL

// Core 1.1
PFNGLENABLEPROC DEFINE_PFN(glEnable);
PFNGLDISABLEPROC DEFINE_PFN(glDisable);
PFNGLCLEARCOLORPROC DEFINE_PFN(glClearColor);
PFNGLCLEARPROC DEFINE_PFN(glClear);
PFNGLVIEWPORTPROC DEFINE_PFN(glViewport);
PFNGLFINISHPROC DEFINE_PFN(glFinish);
PFNGLPIXELSTOREIPROC DEFINE_PFN(glPixelStorei);
PFNGLGETINTEGERVPROC DEFINE_PFN(glGetIntegerv);
PFNGLGETFLOATVPROC DEFINE_PFN(glGetFloatv);
PFNGLGETBOOLEANVPROC DEFINE_PFN(glGetBooleanv);
PFNGLISENABLEDPROC DEFINE_PFN(glIsEnabled);
PFNGLCOLORMASKPROC DEFINE_PFN(glColorMask);
PFNGLGETERRORPROC DEFINE_PFN(glGetError);

// Texture
PFNGLGENTEXTURESPROC DEFINE_PFN(glGenTextures);
PFNGLDELETETEXTURESPROC DEFINE_PFN(glDeleteTextures);
PFNGLBINDTEXTUREPROC DEFINE_PFN(glBindTexture);
PFNGLTEXIMAGE2DPROC DEFINE_PFN(glTexImage2D);
PFNGLTEXPARAMETERIPROC DEFINE_PFN(glTexParameteri);
PFNGLACTIVETEXTUREPROC DEFINE_PFN(glActiveTexture);
PFNGLGENERATEMIPMAPPROC DEFINE_PFN(glGenerateMipmap);

// FBO
PFNGLGENFRAMEBUFFERSPROC DEFINE_PFN(glGenFramebuffers);
PFNGLDELETEFRAMEBUFFERSPROC DEFINE_PFN(glDeleteFramebuffers);
PFNGLBINDFRAMEBUFFERPROC DEFINE_PFN(glBindFramebuffer);
PFNGLCHECKFRAMEBUFFERSTATUSPROC DEFINE_PFN(glCheckFramebufferStatus);
PFNGLFRAMEBUFFERTEXTURE2DPROC DEFINE_PFN(glFramebufferTexture2D);
PFNGLGENRENDERBUFFERSPROC DEFINE_PFN(glGenRenderbuffers);
PFNGLDELETERENDERBUFFERSPROC DEFINE_PFN(glDeleteRenderbuffers);
PFNGLBINDRENDERBUFFERPROC DEFINE_PFN(glBindRenderbuffer);
PFNGLRENDERBUFFERSTORAGEPROC DEFINE_PFN(glRenderbufferStorage);
PFNGLFRAMEBUFFERRENDERBUFFERPROC DEFINE_PFN(glFramebufferRenderbuffer);
PFNGLREADPIXELSPROC DEFINE_PFN(glReadPixels);
PFNGLGETTEXIMAGEPROC DEFINE_PFN(glGetTexImage);

// VAO / VBO
PFNGLGENVERTEXARRAYSPROC DEFINE_PFN(glGenVertexArrays);
PFNGLDELETEVERTEXARRAYSPROC DEFINE_PFN(glDeleteVertexArrays);
PFNGLBINDVERTEXARRAYPROC DEFINE_PFN(glBindVertexArray);
PFNGLGENBUFFERSPROC DEFINE_PFN(glGenBuffers);
PFNGLDELETEBUFFERSPROC DEFINE_PFN(glDeleteBuffers);
PFNGLBINDBUFFERPROC DEFINE_PFN(glBindBuffer);
PFNGLBUFFERDATAPROC DEFINE_PFN(glBufferData);
PFNGLVERTEXATTRIBPOINTERPROC DEFINE_PFN(glVertexAttribPointer);
PFNGLENABLEVERTEXATTRIBARRAYPROC DEFINE_PFN(glEnableVertexAttribArray);
PFNGLDRAWELEMENTSPROC DEFINE_PFN(glDrawElements);

// Shader
PFNGLCREATESHADERPROC DEFINE_PFN(glCreateShader);
PFNGLSHADERSOURCEPROC DEFINE_PFN(glShaderSource);
PFNGLCOMPILESHADERPROC DEFINE_PFN(glCompileShader);
PFNGLGETSHADERIVPROC DEFINE_PFN(glGetShaderiv);
PFNGLGETSHADERINFOLOGPROC DEFINE_PFN(glGetShaderInfoLog);
PFNGLDELETESHADERPROC DEFINE_PFN(glDeleteShader);
PFNGLCREATEPROGRAMPROC DEFINE_PFN(glCreateProgram);
PFNGLATTACHSHADERPROC DEFINE_PFN(glAttachShader);
PFNGLLINKPROGRAMPROC DEFINE_PFN(glLinkProgram);
PFNGLGETPROGRAMIVPROC DEFINE_PFN(glGetProgramiv);
PFNGLGETPROGRAMINFOLOGPROC DEFINE_PFN(glGetProgramInfoLog);
PFNGLDELETEPROGRAMPROC DEFINE_PFN(glDeleteProgram);
PFNGLUSEPROGRAMPROC DEFINE_PFN(glUseProgram);
PFNGLGETUNIFORMLOCATIONPROC DEFINE_PFN(glGetUniformLocation);
PFNGLBINDATTRIBLOCATIONPROC DEFINE_PFN(glBindAttribLocation);
PFNGLUNIFORM1IPROC DEFINE_PFN(glUniform1i);
PFNGLUNIFORM1FPROC DEFINE_PFN(glUniform1f);
PFNGLUNIFORM2FPROC DEFINE_PFN(glUniform2f);
PFNGLUNIFORM3FPROC DEFINE_PFN(glUniform3f);
PFNGLUNIFORMMATRIX4FVPROC DEFINE_PFN(glUniformMatrix4fv);
PFNGLDRAWBUFFERSPROC DEFINE_PFN(glDrawBuffers);
PFNGLBINDFRAGDATALOCATIONPROC DEFINE_PFN(glBindFragDataLocation);

// ============================================================================
// External callback (e.g. from ImGui's loader)
// ============================================================================

static GLGetProcCallback g_getProcCallback = NULL;

void glSetGetProcCallback(GLGetProcCallback callback) {
    g_getProcCallback = callback;
}

// ============================================================================
// Platform-specific loading
// ============================================================================

#ifdef _WIN32

// Helper: get GL function pointer from wglGetProcAddress or opengl32.dll
static void* getGLProc(const char* name) {
    // Try wglGetProcAddress first (for extensions)
    typedef void* (APIENTRY* WGLEPROC)(const char*);
    static WGLEPROC wglGetProcAddressPtr = NULL;
    if (!wglGetProcAddressPtr) {
        HMODULE hGL = GetModuleHandleA("opengl32.dll");
        if (hGL) {
            wglGetProcAddressPtr = (WGLEPROC)GetProcAddress(hGL, "wglGetProcAddress");
        }
    }
    if (wglGetProcAddressPtr) {
        void* p = wglGetProcAddressPtr(name);
        if (p && p != (void*)1 && p != (void*)2 && p != (void*)3 && p != (void*)-1)
            return p;
    }
    // Fallback to opengl32.dll export
    HMODULE hGL = GetModuleHandleA("opengl32.dll");
    if (hGL) {
        return (void*)GetProcAddress(hGL, name);
    }
    return NULL;
}

#else // Linux / Unix

static void* getGLProc(const char* name) {
    // Try glXGetProcAddress first
    typedef void* (*GLXGETPROCADDRESSPROC)(const unsigned char*);
    static GLXGETPROCADDRESSPROC glXGetProcAddressPtr = NULL;
    if (!glXGetProcAddressPtr) {
        void* libGL = dlopen("libGL.so.1", RTLD_LAZY | RTLD_NOLOAD);
        if (!libGL) libGL = dlopen("libGL.so", RTLD_LAZY | RTLD_NOLOAD);
        if (libGL) {
            glXGetProcAddressPtr = (GLXGETPROCADDRESSPROC)dlsym(libGL, "glXGetProcAddress");
            dlclose(libGL);
        }
    }
    if (glXGetProcAddressPtr) {
        void* p = glXGetProcAddressPtr((const unsigned char*)name);
        if (p) return p;
    }
    // Fallback to dlsym on libGL
    void* libGL = dlopen("libGL.so.1", RTLD_LAZY | RTLD_NOLOAD);
    if (!libGL) libGL = dlopen("libGL.so", RTLD_LAZY | RTLD_NOLOAD);
    if (libGL) {
        void* p = dlsym(libGL, name);
        dlclose(libGL);
        return p;
    }
    return NULL;
}

#endif

// ============================================================================
// Loader
// ============================================================================

#define LOAD_PFN(name) do { \
    if (!name) { \
        if (g_getProcCallback) { \
            *(void**)&name = g_getProcCallback(#name); \
        } \
        if (!name) { \
            *(void**)&name = getGLProc(#name); \
        } \
        if (!name) { \
            std::fprintf(stderr, "glfuncs: failed to load " #name "\n"); \
            return 0; \
        } \
    } \
} while(0)

#define LOAD_PFN_OPTIONAL(name) do { \
    if (!name) { \
        if (g_getProcCallback) { \
            *(void**)&name = g_getProcCallback(#name); \
        } \
        if (!name) { \
            *(void**)&name = getGLProc(#name); \
        } \
        if (!name) { \
            std::fprintf(stderr, "glfuncs: optional " #name " not available (will fall back)\n"); \
        } \
    } \
} while(0)

int glLoadFunctions(void) {
    // Core 1.1 (always available from opengl32/libGL)
    LOAD_PFN(glEnable);
    LOAD_PFN(glDisable);
    LOAD_PFN(glClearColor);
    LOAD_PFN(glClear);
    LOAD_PFN(glViewport);
    LOAD_PFN(glFinish);
    LOAD_PFN(glPixelStorei);
    LOAD_PFN(glGetIntegerv);
    LOAD_PFN(glGetFloatv);
    LOAD_PFN(glGetBooleanv);
    LOAD_PFN(glIsEnabled);
    LOAD_PFN(glColorMask);
    LOAD_PFN(glGetError);

    // Texture
    LOAD_PFN(glGenTextures);
    LOAD_PFN(glDeleteTextures);
    LOAD_PFN(glBindTexture);
    LOAD_PFN(glTexImage2D);
    LOAD_PFN(glTexParameteri);
    LOAD_PFN(glActiveTexture);
    LOAD_PFN(glGenerateMipmap);

    // FBO
    LOAD_PFN(glGenFramebuffers);
    LOAD_PFN(glDeleteFramebuffers);
    LOAD_PFN(glBindFramebuffer);
    LOAD_PFN(glCheckFramebufferStatus);
    LOAD_PFN(glFramebufferTexture2D);
    LOAD_PFN(glGenRenderbuffers);
    LOAD_PFN(glDeleteRenderbuffers);
    LOAD_PFN(glBindRenderbuffer);
    LOAD_PFN(glRenderbufferStorage);
    LOAD_PFN(glFramebufferRenderbuffer);
    LOAD_PFN(glReadPixels);
    LOAD_PFN(glGetTexImage);

    // VAO / VBO
    LOAD_PFN(glGenVertexArrays);
    LOAD_PFN(glDeleteVertexArrays);
    LOAD_PFN(glBindVertexArray);
    LOAD_PFN(glGenBuffers);
    LOAD_PFN(glDeleteBuffers);
    LOAD_PFN(glBindBuffer);
    LOAD_PFN(glBufferData);
    LOAD_PFN(glVertexAttribPointer);
    LOAD_PFN(glEnableVertexAttribArray);
    LOAD_PFN(glDrawElements);

    // Shader
    LOAD_PFN(glCreateShader);
    LOAD_PFN(glShaderSource);
    LOAD_PFN(glCompileShader);
    LOAD_PFN(glGetShaderiv);
    LOAD_PFN(glGetShaderInfoLog);
    LOAD_PFN(glDeleteShader);
    LOAD_PFN(glCreateProgram);
    LOAD_PFN(glAttachShader);
    LOAD_PFN(glLinkProgram);
    LOAD_PFN(glGetProgramiv);
    LOAD_PFN(glGetProgramInfoLog);
    LOAD_PFN(glDeleteProgram);
    LOAD_PFN(glUseProgram);
    LOAD_PFN(glGetUniformLocation);
    LOAD_PFN(glBindAttribLocation);
    LOAD_PFN(glUniform1i);
    LOAD_PFN(glUniform1f);
    LOAD_PFN(glUniform2f);
    LOAD_PFN(glUniform3f);
    LOAD_PFN(glUniformMatrix4fv);
    LOAD_PFN(glDrawBuffers);
    LOAD_PFN_OPTIONAL(glBindFragDataLocation);

    return 1;
}
