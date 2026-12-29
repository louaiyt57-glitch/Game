// minimal GLES2 declarations (real values) for desktop verification builds
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned int GLuint; typedef int GLint; typedef unsigned int GLenum; typedef int GLsizei; typedef float GLfloat; typedef unsigned char GLboolean; typedef unsigned int GLbitfield; typedef char GLchar; typedef ptrdiff_t GLsizeiptr; typedef unsigned char GLubyte;
#define GL_FUNC_ADD 0x8006
#define GL_FUNC_REVERSE_SUBTRACT 0x800B
#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TRIANGLES 4
#define GL_DEPTH_BUFFER_BIT 0x100
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_ONE 1
#define GL_ZERO 0
#define GL_SRC_ALPHA 0x302
#define GL_ONE_MINUS_SRC_ALPHA 0x303
#define GL_LEQUAL 0x203
#define GL_CULL_FACE 0xB44
#define GL_DEPTH_TEST 0xB71
#define GL_POLYGON_OFFSET_FILL 0x8037
#define GL_BLEND 0xBE2
#define GL_UNPACK_ALIGNMENT 0xCF5
#define GL_TEXTURE_2D 0xDE1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_RGBA 0x1908
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_NEAREST_MIPMAP_LINEAR 0x2702
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_REPEAT 0x2901
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE2 0x84C2
#define GL_TEXTURE3 0x84C3
#define GL_TEXTURE5 0x84C5
#define GL_TEXTURE6 0x84C6
#define GL_TEXTURE7 0x84C7
#define GL_SCISSOR_TEST 0x0C11
#define GL_FRONT 0x404
#define GL_BACK 0x405
#define GL_ARRAY_BUFFER 0x8892
#define GL_STREAM_DRAW 0x88E0
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_UNSIGNED_SHORT 0x1403
#define GL_STATIC_DRAW 0x88E4
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_DEPTH_COMPONENT16 0x81A5
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_EXTENSIONS 0x1F03
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_LINEAR_MIPMAP_NEAREST 0x2701
void glActiveTexture(GLenum); void glAttachShader(GLuint, GLuint); void glBindAttribLocation(GLuint, GLuint, const GLchar*); void glBindBuffer(GLenum, GLuint); void glBindFramebuffer(GLenum, GLuint);
void glBindRenderbuffer(GLenum, GLuint); void glBindTexture(GLenum, GLuint); void glBlendFunc(GLenum, GLenum); void glBlendEquation(GLenum); void glBlendEquationSeparate(GLenum, GLenum); void glBlendFuncSeparate(GLenum, GLenum, GLenum, GLenum); void glBufferData(GLenum, GLsizeiptr, const void*, GLenum); void glClear(GLbitfield); void glCullFace(GLenum); const GLubyte* glGetString(GLenum);
void glClearColor(GLfloat, GLfloat, GLfloat, GLfloat); void glCompileShader(GLuint); GLuint glCreateProgram(void); GLuint glCreateShader(GLenum); void glDeleteBuffers(GLsizei, const GLuint*);
void glDeleteFramebuffers(GLsizei, const GLuint*); void glDeleteRenderbuffers(GLsizei, const GLuint*); void glDeleteTextures(GLsizei, const GLuint*); void glDepthFunc(GLenum); void glPolygonOffset(GLfloat, GLfloat); void glDepthMask(GLboolean);
void glDisable(GLenum); void glDisableVertexAttribArray(GLuint); void glDrawArrays(GLenum, GLint, GLsizei); void glDrawElements(GLenum, GLsizei, GLenum, const void*); void glEnable(GLenum); void glEnableVertexAttribArray(GLuint);
void glFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint); void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint); void glGenBuffers(GLsizei, GLuint*); void glGenFramebuffers(GLsizei, GLuint*);
void glGenRenderbuffers(GLsizei, GLuint*); void glGenTextures(GLsizei, GLuint*); void glGenerateMipmap(GLenum); void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar*); void glGetShaderiv(GLuint, GLenum, GLint*);
void glScissor(GLint, GLint, GLsizei, GLsizei); void glGetProgramiv(GLuint, GLenum, GLint*); void glGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar*);
GLint glGetUniformLocation(GLuint, const GLchar*); void glLinkProgram(GLuint); void glPixelStorei(GLenum, GLint); void glReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
void glRenderbufferStorage(GLenum, GLenum, GLsizei, GLsizei); void glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*); void glTexSubImage2D(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*); void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
void glTexParameteri(GLenum, GLenum, GLint); void glUniform1f(GLint, GLfloat); void glUniform1i(GLint, GLint); void glUniform2f(GLint, GLfloat, GLfloat); void glUniform3f(GLint, GLfloat, GLfloat, GLfloat);
void glUniform4f(GLint, GLfloat, GLfloat, GLfloat, GLfloat); void glUniformMatrix4fv(GLint, GLsizei, GLboolean, const GLfloat*); void glUseProgram(GLuint);
void glUniformMatrix3fv(GLint, GLsizei, GLboolean, const GLfloat*);
void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*); void glViewport(GLint, GLint, GLsizei, GLsizei); GLenum glGetError(void); GLenum glCheckFramebufferStatus(GLenum);
#ifdef __cplusplus
}
#endif
