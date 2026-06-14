#ifndef GLFUNCS_H
#define GLFUNCS_H

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#else
    #include <GL/glx.h>
    #include <dlfcn.h>
    #ifndef APIENTRY
        #define APIENTRY
    #endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

// ---------- Core OpenGL 1.1 (always available via opengl32/libGL) ----------
typedef void (APIENTRY* PFNGLENABLEPROC)(unsigned int cap);
typedef void (APIENTRY* PFNGLDISABLEPROC)(unsigned int cap);
typedef void (APIENTRY* PFNGLCLEARCOLORPROC)(float r, float g, float b, float a);
typedef void (APIENTRY* PFNGLCLEARPROC)(unsigned int mask);
typedef void (APIENTRY* PFNGLVIEWPORTPROC)(int x, int y, int w, int h);
typedef void (APIENTRY* PFNGLFINISHPROC)(void);
typedef void (APIENTRY* PFNGLPIXELSTOREIPROC)(unsigned int pname, int param);
typedef void (APIENTRY* PFNGLGETINTEGERVPROC)(unsigned int pname, int* params);
typedef void (APIENTRY* PFNGLGETFLOATVPROC)(unsigned int pname, float* params);
typedef void (APIENTRY* PFNGLGETBOOLEANVPROC)(unsigned int pname, unsigned char* params);
typedef unsigned char (APIENTRY* PFNGLISENABLEDPROC)(unsigned int cap);
typedef void (APIENTRY* PFNGLCOLORMASKPROC)(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
typedef unsigned int (APIENTRY* PFNGLGETERRORPROC)(void);

// ---------- OpenGL 1.1+ texture functions ----------
typedef void (APIENTRY* PFNGLGENTEXTURESPROC)(int n, unsigned int* textures);
typedef void (APIENTRY* PFNGLDELETETEXTURESPROC)(int n, const unsigned int* textures);
typedef void (APIENTRY* PFNGLBINDTEXTUREPROC)(unsigned int target, unsigned int texture);
typedef void (APIENTRY* PFNGLTEXIMAGE2DPROC)(unsigned int target, int level, int internalFormat, int width, int height, int border, unsigned int format, unsigned int type, const void* data);
typedef void (APIENTRY* PFNGLTEXPARAMETERIPROC)(unsigned int target, unsigned int pname, int param);
typedef void (APIENTRY* PFNGLACTIVETEXTUREPROC)(unsigned int texture);
typedef void (APIENTRY* PFNGLGENERATEMIPMAPPROC)(unsigned int target);

// ---------- FBO (OpenGL 3.0+) ----------
typedef void (APIENTRY* PFNGLGENFRAMEBUFFERSPROC)(int n, unsigned int* framebuffers);
typedef void (APIENTRY* PFNGLDELETEFRAMEBUFFERSPROC)(int n, const unsigned int* framebuffers);
typedef void (APIENTRY* PFNGLBINDFRAMEBUFFERPROC)(unsigned int target, unsigned int framebuffer);
typedef unsigned int (APIENTRY* PFNGLCHECKFRAMEBUFFERSTATUSPROC)(unsigned int target);
typedef void (APIENTRY* PFNGLFRAMEBUFFERTEXTURE2DPROC)(unsigned int target, unsigned int attachment, unsigned int textarget, unsigned int texture, int level);
typedef void (APIENTRY* PFNGLGENRENDERBUFFERSPROC)(int n, unsigned int* renderbuffers);
typedef void (APIENTRY* PFNGLDELETERENDERBUFFERSPROC)(int n, const unsigned int* renderbuffers);
typedef void (APIENTRY* PFNGLBINDRENDERBUFFERPROC)(unsigned int target, unsigned int renderbuffer);
typedef void (APIENTRY* PFNGLRENDERBUFFERSTORAGEPROC)(unsigned int target, unsigned int internalFormat, int width, int height);
typedef void (APIENTRY* PFNGLFRAMEBUFFERRENDERBUFFERPROC)(unsigned int target, unsigned int attachment, unsigned int renderbuffertarget, unsigned int renderbuffer);
typedef void (APIENTRY* PFNGLREADPIXELSPROC)(int x, int y, int width, int height, unsigned int format, unsigned int type, void* data);
typedef void (APIENTRY* PFNGLGETTEXIMAGEPROC)(unsigned int target, int level, unsigned int format, unsigned int type, void* pixels);

// ---------- VAO / VBO (OpenGL 3.0+) ----------
typedef void (APIENTRY* PFNGLGENVERTEXARRAYSPROC)(int n, unsigned int* arrays);
typedef void (APIENTRY* PFNGLDELETEVERTEXARRAYSPROC)(int n, const unsigned int* arrays);
typedef void (APIENTRY* PFNGLBINDVERTEXARRAYPROC)(unsigned int array);
typedef void (APIENTRY* PFNGLGENBUFFERSPROC)(int n, unsigned int* buffers);
typedef void (APIENTRY* PFNGLDELETEBUFFERSPROC)(int n, const unsigned int* buffers);
typedef void (APIENTRY* PFNGLBINDBUFFERPROC)(unsigned int target, unsigned int buffer);
typedef void (APIENTRY* PFNGLBUFFERDATAPROC)(unsigned int target, long long size, const void* data, unsigned int usage);
typedef void (APIENTRY* PFNGLVERTEXATTRIBPOINTERPROC)(unsigned int index, int size, unsigned int type, unsigned char normalized, int stride, const void* pointer);
typedef void (APIENTRY* PFNGLENABLEVERTEXATTRIBARRAYPROC)(unsigned int index);
typedef void (APIENTRY* PFNGLDRAWELEMENTSPROC)(unsigned int mode, int count, unsigned int type, const void* indices);

// ---------- Shader (OpenGL 2.0+) ----------
typedef unsigned int (APIENTRY* PFNGLCREATESHADERPROC)(unsigned int type);
typedef void (APIENTRY* PFNGLSHADERSOURCEPROC)(unsigned int shader, int count, const char** string, const int* length);
typedef void (APIENTRY* PFNGLCOMPILESHADERPROC)(unsigned int shader);
typedef void (APIENTRY* PFNGLGETSHADERIVPROC)(unsigned int shader, unsigned int pname, int* params);
typedef void (APIENTRY* PFNGLGETSHADERINFOLOGPROC)(unsigned int shader, int bufSize, int* length, char* infoLog);
typedef void (APIENTRY* PFNGLDELETESHADERPROC)(unsigned int shader);
typedef unsigned int (APIENTRY* PFNGLCREATEPROGRAMPROC)(void);
typedef void (APIENTRY* PFNGLATTACHSHADERPROC)(unsigned int program, unsigned int shader);
typedef void (APIENTRY* PFNGLLINKPROGRAMPROC)(unsigned int program);
typedef void (APIENTRY* PFNGLGETPROGRAMIVPROC)(unsigned int program, unsigned int pname, int* params);
typedef void (APIENTRY* PFNGLGETPROGRAMINFOLOGPROC)(unsigned int program, int bufSize, int* length, char* infoLog);
typedef void (APIENTRY* PFNGLDELETEPROGRAMPROC)(unsigned int program);
typedef void (APIENTRY* PFNGLUSEPROGRAMPROC)(unsigned int program);
typedef int (APIENTRY* PFNGLGETUNIFORMLOCATIONPROC)(unsigned int program, const char* name);
typedef void (APIENTRY* PFNGLBINDATTRIBLOCATIONPROC)(unsigned int program, unsigned int index, const char* name);
typedef void (APIENTRY* PFNGLUNIFORM1IPROC)(int location, int v0);
typedef void (APIENTRY* PFNGLUNIFORM1FPROC)(int location, float v0);
typedef void (APIENTRY* PFNGLUNIFORM2FPROC)(int location, float v0, float v1);
typedef void (APIENTRY* PFNGLUNIFORM3FPROC)(int location, float v0, float v1, float v2);
typedef void (APIENTRY* PFNGLUNIFORMMATRIX4FVPROC)(int location, int count, unsigned char transpose, const float* value);
typedef void (APIENTRY* PFNGLDRAWBUFFERSPROC)(int n, const unsigned int* bufs);
typedef void (APIENTRY* PFNGLBINDFRAGDATALOCATIONPROC)(unsigned int program, unsigned int color, const char* name);

// ---------- Exported function pointers ----------
extern PFNGLENABLEPROC glEnable;
extern PFNGLDISABLEPROC glDisable;
extern PFNGLCLEARCOLORPROC glClearColor;
extern PFNGLCLEARPROC glClear;
extern PFNGLVIEWPORTPROC glViewport;
extern PFNGLFINISHPROC glFinish;
extern PFNGLPIXELSTOREIPROC glPixelStorei;
extern PFNGLGETINTEGERVPROC glGetIntegerv;
extern PFNGLGETFLOATVPROC glGetFloatv;
extern PFNGLGETBOOLEANVPROC glGetBooleanv;
extern PFNGLISENABLEDPROC glIsEnabled;
extern PFNGLCOLORMASKPROC glColorMask;
extern PFNGLGETERRORPROC glGetError;

extern PFNGLGENTEXTURESPROC glGenTextures;
extern PFNGLDELETETEXTURESPROC glDeleteTextures;
extern PFNGLBINDTEXTUREPROC glBindTexture;
extern PFNGLTEXIMAGE2DPROC glTexImage2D;
extern PFNGLTEXPARAMETERIPROC glTexParameteri;
extern PFNGLACTIVETEXTUREPROC glActiveTexture;
extern PFNGLGENERATEMIPMAPPROC glGenerateMipmap;

extern PFNGLGENFRAMEBUFFERSPROC glGenFramebuffers;
extern PFNGLDELETEFRAMEBUFFERSPROC glDeleteFramebuffers;
extern PFNGLBINDFRAMEBUFFERPROC glBindFramebuffer;
extern PFNGLCHECKFRAMEBUFFERSTATUSPROC glCheckFramebufferStatus;
extern PFNGLFRAMEBUFFERTEXTURE2DPROC glFramebufferTexture2D;
extern PFNGLGENRENDERBUFFERSPROC glGenRenderbuffers;
extern PFNGLDELETERENDERBUFFERSPROC glDeleteRenderbuffers;
extern PFNGLBINDRENDERBUFFERPROC glBindRenderbuffer;
extern PFNGLRENDERBUFFERSTORAGEPROC glRenderbufferStorage;
extern PFNGLFRAMEBUFFERRENDERBUFFERPROC glFramebufferRenderbuffer;
extern PFNGLREADPIXELSPROC glReadPixels;
extern PFNGLGETTEXIMAGEPROC glGetTexImage;

extern PFNGLGENVERTEXARRAYSPROC glGenVertexArrays;
extern PFNGLDELETEVERTEXARRAYSPROC glDeleteVertexArrays;
extern PFNGLBINDVERTEXARRAYPROC glBindVertexArray;
extern PFNGLGENBUFFERSPROC glGenBuffers;
extern PFNGLDELETEBUFFERSPROC glDeleteBuffers;
extern PFNGLBINDBUFFERPROC glBindBuffer;
extern PFNGLBUFFERDATAPROC glBufferData;
extern PFNGLVERTEXATTRIBPOINTERPROC glVertexAttribPointer;
extern PFNGLENABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArray;
extern PFNGLDRAWELEMENTSPROC glDrawElements;

extern PFNGLCREATESHADERPROC glCreateShader;
extern PFNGLSHADERSOURCEPROC glShaderSource;
extern PFNGLCOMPILESHADERPROC glCompileShader;
extern PFNGLGETSHADERIVPROC glGetShaderiv;
extern PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog;
extern PFNGLDELETESHADERPROC glDeleteShader;
extern PFNGLCREATEPROGRAMPROC glCreateProgram;
extern PFNGLATTACHSHADERPROC glAttachShader;
extern PFNGLLINKPROGRAMPROC glLinkProgram;
extern PFNGLGETPROGRAMIVPROC glGetProgramiv;
extern PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog;
extern PFNGLDELETEPROGRAMPROC glDeleteProgram;
extern PFNGLUSEPROGRAMPROC glUseProgram;
extern PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocation;
extern PFNGLBINDATTRIBLOCATIONPROC glBindAttribLocation;
extern PFNGLUNIFORM1IPROC glUniform1i;
extern PFNGLUNIFORM1FPROC glUniform1f;
extern PFNGLUNIFORM2FPROC glUniform2f;
extern PFNGLUNIFORM3FPROC glUniform3f;
extern PFNGLUNIFORMMATRIX4FVPROC glUniformMatrix4fv;
extern PFNGLDRAWBUFFERSPROC glDrawBuffers;
extern PFNGLBINDFRAGDATALOCATIONPROC glBindFragDataLocation;

// ---------- GL constants (to avoid including gl.h) ----------
#ifndef GL_FALSE
    #define GL_FALSE 0
#endif
#ifndef GL_TRUE
    #define GL_TRUE 1
#endif
#ifndef GL_NO_ERROR
    #define GL_NO_ERROR 0
#endif

// Common GL types
#ifndef GLint
    #define GLint int
#endif
#ifndef GLenum
    #define GLenum unsigned int
#endif
#ifndef GLboolean
    #define GLboolean unsigned char
#endif
#ifndef GLbitfield
    #define GLbitfield unsigned int
#endif
#ifndef GLsizei
    #define GLsizei int
#endif
#ifndef GLuint
    #define GLuint unsigned int
#endif
#ifndef GLfloat
    #define GLfloat float
#endif
#ifndef GLclampf
    #define GLclampf float
#endif

// Enable capabilities
#ifndef GL_TEXTURE_2D
    #define GL_TEXTURE_2D 0x0DE1
#endif
#ifndef GL_BLEND
    #define GL_BLEND 0x0BE2
#endif
#ifndef GL_DEPTH_TEST
    #define GL_DEPTH_TEST 0x0B71
#endif
#ifndef GL_CULL_FACE
    #define GL_CULL_FACE 0x0B44
#endif
#ifndef GL_SCISSOR_TEST
    #define GL_SCISSOR_TEST 0x0C11
#endif
#ifndef GL_STENCIL_TEST
    #define GL_STENCIL_TEST 0x0B90
#endif
#ifndef GL_COLOR_WRITEMASK
    #define GL_COLOR_WRITEMASK 0x0C23
#endif

// Clear buffer bits
#ifndef GL_COLOR_BUFFER_BIT
    #define GL_COLOR_BUFFER_BIT 0x00004000
#endif
#ifndef GL_DEPTH_BUFFER_BIT
    #define GL_DEPTH_BUFFER_BIT 0x00000100
#endif
#ifndef GL_STENCIL_BUFFER_BIT
    #define GL_STENCIL_BUFFER_BIT 0x00000400
#endif

// Texture targets
#ifndef GL_TEXTURE_2D
    #define GL_TEXTURE_2D 0x0DE1
#endif

// Texture parameters
#ifndef GL_TEXTURE_MIN_FILTER
    #define GL_TEXTURE_MIN_FILTER 0x2801
#endif
#ifndef GL_TEXTURE_MAG_FILTER
    #define GL_TEXTURE_MAG_FILTER 0x2800
#endif
#ifndef GL_TEXTURE_WRAP_S
    #define GL_TEXTURE_WRAP_S 0x2802
#endif
#ifndef GL_TEXTURE_WRAP_T
    #define GL_TEXTURE_WRAP_T 0x2803
#endif
#ifndef GL_LINEAR
    #define GL_LINEAR 0x2601
#endif
#ifndef GL_NEAREST
    #define GL_NEAREST 0x2600
#endif
#ifndef GL_LINEAR_MIPMAP_LINEAR
    #define GL_LINEAR_MIPMAP_LINEAR 0x2703
#endif
#ifndef GL_CLAMP_TO_EDGE
    #define GL_CLAMP_TO_EDGE 0x812F
#endif

// Texture formats
#ifndef GL_RGB
    #define GL_RGB 0x1907
#endif
#ifndef GL_RGBA
    #define GL_RGBA 0x1908
#endif
#ifndef GL_RED
    #define GL_RED 0x1903
#endif
#ifndef GL_RG
    #define GL_RG 0x8227
#endif
#ifndef GL_R8
    #define GL_R8 0x8229
#endif
#ifndef GL_R16
    #define GL_R16 0x822A
#endif
#ifndef GL_RG8
    #define GL_RG8 0x822B
#endif
#ifndef GL_RG16
    #define GL_RG16 0x822C
#endif
#ifndef GL_RGBA8
    #define GL_RGBA8 0x8058
#endif
#ifndef GL_RGBA16
    #define GL_RGBA16 0x805B
#endif
#ifndef GL_RG8UI
    #define GL_RG8UI 0x8238
#endif
#ifndef GL_RGBA8UI
    #define GL_RGBA8UI 0x8D7C
#endif
#ifndef GL_RG16UI
    #define GL_RG16UI 0x823A
#endif
#ifndef GL_RGBA16UI
    #define GL_RGBA16UI 0x8D76
#endif
#ifndef GL_RGB8
    #define GL_RGB8 0x8051
#endif
#ifndef GL_RGBA8
    #define GL_RGBA8 0x8058
#endif

// Texture units
#ifndef GL_TEXTURE0
    #define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_TEXTURE1
    #define GL_TEXTURE1 0x84C1
#endif
#ifndef GL_TEXTURE2
    #define GL_TEXTURE2 0x84C2
#endif
#ifndef GL_TEXTURE3
    #define GL_TEXTURE3 0x84C3
#endif

// Data types
#ifndef GL_UNSIGNED_BYTE
    #define GL_UNSIGNED_BYTE 0x1401
#endif
#ifndef GL_UNSIGNED_SHORT
    #define GL_UNSIGNED_SHORT 0x1403
#endif
#ifndef GL_FLOAT
    #define GL_FLOAT 0x1406
#endif
#ifndef GL_UNSIGNED_INT
    #define GL_UNSIGNED_INT 0x1405
#endif

// Buffer targets
#ifndef GL_ARRAY_BUFFER
    #define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER
    #define GL_ELEMENT_ARRAY_BUFFER 0x8893
#endif

// Buffer usage
#ifndef GL_STATIC_DRAW
    #define GL_STATIC_DRAW 0x88E4
#endif

// Draw modes
#ifndef GL_TRIANGLES
    #define GL_TRIANGLES 0x0004
#endif

// FBO targets
#ifndef GL_FRAMEBUFFER
    #define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_READ_FRAMEBUFFER
    #define GL_READ_FRAMEBUFFER 0x8CA8
#endif
#ifndef GL_DRAW_FRAMEBUFFER
    #define GL_DRAW_FRAMEBUFFER 0x8CA9
#endif
#ifndef GL_COLOR_ATTACHMENT0
    #define GL_COLOR_ATTACHMENT0 0x8CE0
#endif
#ifndef GL_NONE
    #define GL_NONE 0
#endif
#ifndef GL_DEPTH_ATTACHMENT
    #define GL_DEPTH_ATTACHMENT 0x8D00
#endif
#ifndef GL_STENCIL_ATTACHMENT
    #define GL_STENCIL_ATTACHMENT 0x8D20
#endif
#ifndef GL_DEPTH_STENCIL_ATTACHMENT
    #define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#endif
#ifndef GL_RENDERBUFFER
    #define GL_RENDERBUFFER 0x8D41
#endif
#ifndef GL_DEPTH24_STENCIL8
    #define GL_DEPTH24_STENCIL8 0x88F0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
    #define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif

// VAO
#ifndef GL_VERTEX_SHADER
    #define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_FRAGMENT_SHADER
    #define GL_FRAGMENT_SHADER 0x8B32
#endif
#ifndef GL_COMPILE_STATUS
    #define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
    #define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_INFO_LOG_LENGTH
    #define GL_INFO_LOG_LENGTH 0x8B84
#endif

// Integer texture formats
#ifndef GL_RG_INTEGER
    #define GL_RG_INTEGER 0x8228
#endif
#ifndef GL_RGBA_INTEGER
    #define GL_RGBA_INTEGER 0x8D99
#endif

// Pixel store / state query
#ifndef GL_UNPACK_ALIGNMENT
    #define GL_UNPACK_ALIGNMENT 0x0CF5
#endif
#ifndef GL_PACK_ALIGNMENT
    #define GL_PACK_ALIGNMENT 0x0D05
#endif
#ifndef GL_RGB16
    #define GL_RGB16 0x8054
#endif
#ifndef GL_DRAW_FRAMEBUFFER_BINDING
    #define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif
#ifndef GL_READ_FRAMEBUFFER_BINDING
    #define GL_READ_FRAMEBUFFER_BINDING 0x8CA8
#endif
#ifndef GL_CURRENT_PROGRAM
    #define GL_CURRENT_PROGRAM 0x8B8D
#endif
#ifndef GL_VERTEX_ARRAY_BINDING
    #define GL_VERTEX_ARRAY_BINDING 0x85B5
#endif
#ifndef GL_ACTIVE_TEXTURE
    #define GL_ACTIVE_TEXTURE 0x84E0
#endif
#ifndef GL_VIEWPORT
    #define GL_VIEWPORT 0x0BA2
#endif
#ifndef GL_COLOR_CLEAR_VALUE
    #define GL_COLOR_CLEAR_VALUE 0x0C22
#endif

// ---------- Loader function ----------
/**
 * @brief Load all OpenGL function pointers.
 * Must be called after creating an OpenGL context (e.g. after wglMakeCurrent / glfwMakeContextCurrent).
 * @return 1 on success, 0 on failure.
 */
int glLoadFunctions(void);

/**
 * @brief Register an external get-proc-address callback (e.g. from ImGui's loader).
 * When set, glLoadFunctions() will try this callback first before falling back
 * to its own platform-specific loading (wglGetProcAddress / glXGetProcAddress).
 * Pass NULL to clear.
 */
typedef void* (*GLGetProcCallback)(const char* name);
void glSetGetProcCallback(GLGetProcCallback callback);

#ifdef __cplusplus
}
#endif

#endif // GLFUNCS_H
