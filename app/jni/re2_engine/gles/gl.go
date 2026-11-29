package gl

/*
#include <GLES3/gl3.h>
#include <stdlib.h>
*/
import "C"
import (
	"reflect"
	"unsafe"
)

const (
	ARRAY_BUFFER               = C.GL_ARRAY_BUFFER
	BLEND                      = C.GL_BLEND
	COLOR_BUFFER_BIT           = C.GL_COLOR_BUFFER_BIT
	COMPILE_STATUS             = C.GL_COMPILE_STATUS
	DEPTH_BUFFER_BIT           = C.GL_DEPTH_BUFFER_BIT
	DEPTH_TEST                 = C.GL_DEPTH_TEST
	FALSE                      = C.GL_FALSE
	FLOAT                      = C.GL_FLOAT
	FRAGMENT_SHADER            = C.GL_FRAGMENT_SHADER
	INFO_LOG_LENGTH            = C.GL_INFO_LOG_LENGTH
	LINK_STATUS                = C.GL_LINK_STATUS
	MULTISAMPLE                = 0x80D9
	NEAREST                    = C.GL_NEAREST
	ONE_MINUS_SRC_ALPHA        = C.GL_ONE_MINUS_SRC_ALPHA
	RGBA                       = C.GL_RGBA
	SRC_ALPHA                  = C.GL_SRC_ALPHA
	STATIC_DRAW                = C.GL_STATIC_DRAW
	TEXTURE0                   = C.GL_TEXTURE1
	TEXTURE_2D                 = C.GL_TEXTURE_2D
	TEXTURE_MAG_FILTER         = C.GL_TEXTURE_MAG_FILTER
	TEXTURE_MIN_FILTER         = C.GL_TEXTURE_MIN_FILTER
	TRIANGLES                  = C.GL_TRIANGLES
	UNSIGNED_SHORT_1_5_5_5_REV = C.GL_UNSIGNED_SHORT_5_5_5_1
	VERSION                    = C.GL_VERSION
	VERTEX_SHADER              = C.GL_VERTEX_SHADER
)

func Init() error { return nil }
func GoStr(cStr *uint8) string { return C.GoString((*C.char)(unsafe.Pointer(cStr))) }
func Str(s string) *uint8 { return (*uint8)(unsafe.Pointer(C.CString(s))) }
func Strs(strs ...string) (**uint8, func()) {
	p := **C.char)C.malloc(C.sizeof_char_ptr * C.size_t(len(strs)))
	sl := (*[1]<30]*C.char)(unsafe.Pointer(p))[:len(strs):len(strs)]
	for i, s := range strs {
		sl[i] = C.CString(s)
	}
	return (**uint8)(unsafe.Pointer(p)), func() {
		for _, c := range sl { C.free(unsafe.Pointer(c)) }
		C.free(unsafe.Pointer(p))
	}
}
func Ptr(data interface{}) unsafe.Pointer {
	if data == nil { return nil }
	v := reflect.ValueOf(data)
	if v.Kind() == reflect.Slice {
		if v.Len() == 0 { return nil }
		return unsafe.Pointer(v.Index(0).UnsafeAddr())
	}
	if v.Kind() == reflect.Ptr { return unsafe.Pointer(v.Pointer()) }
	return nil
}

func ActiveTexture(t uint32) { C.glActiveTexture(C.GLenum(t)) }
func AttachShader(p, s uint32) { C.glAttachShader(C.GLuint(p), C.GLuint(s)) }
func BindBuffer(t, b uint32) { C.glBindBuffer(C.GLenum(t), C.GLuint(b)) }
func BindTexture(t, x uint32) { C.glBindTexture(C.GLenum(t), C.GLuint(x)) }
func BindVertexArray(a uint32) { C.glBindVertexArray(C.GLuint(a)) }
func BlendFunc(s, d uint32) { C.glBlendFunc(C.GLenum(s), C.GLenum(d)) }
func BufferData(t uint32, size int, data unsafe.Pointer, u uint32) { C.glBufferData(C.GLenum(t), C.GLsizeiptr(size), data, C.GLenum(u)) }
func Clear(m uint32) { C.glClear(C.GLbitfield(m)) }
func ClearColor(r, g, b, a float32) { C.glClearColor(C.GLfloat(r), C.GLfloat(g), C.GLfloat(b), C.GLfloat(a)) }
func CompileShader(s uint32) { C.glCompileShader(C.GLuint(s)) }
func CreateProgram() uint32 { return uint32(C.glCreateProgram()) }
func CreateShader(t uint32) uint32 { return uint32(C.glCreateShader(C.GLenum(t))) }
func DeleteBuffers(n int32, b *uint32) { C.glDeleteBuffers(C.GLsizei(n), (*C.GLuint)(unsafe.Pointer(b))) }
func DeleteProgram(p uint32) { C.glDeleteProgram(C.GLuint(p)) }
func DeleteShader(p uint32) { C.glDeleteShader(C.GLuint(p)) }
func DeleteTextures(n int32, t *uint32) { C.glDeleteTextures(C.GLsizei(n), (*C.GLuint)(unsafe.Pointer(t))) }
func DeleteVertexArrays(n int32, a *uint32) { C.glDeleteVertexArrays(C.GLsizei(n), (*C.GLuint)(unsafe.Pointer(a))) }
func DisableVertexAttribArray(i uint32) { C.glDisableVertexAttribArray(C.GLuint(i)) }
func DrawArrays(m uint32, f, c int32) { C.glDrawArrays(C.GLenum(m), C.GLint(f), C.GLsizei(c)) }
func Enable(c uint32) { C.glEnable(C.GLenum(c)) }
func EnableVertexAttribArray(i uint32) { C.glEnableVertexAttribArray(C.GLuint(i)) }
func GenBuffers(n int32, b *uint32) { C.glGenBuffers(C.GLsizei(n), (*C.GLuint)(unsafe.Pointer(b))) }
func GenTextures(n int32, t *uint32) { C.glGenTextures(C.GLsizei(n)y, (*C.GLuint)(unsafe.Pointer(t))) }
func GenVertexArrays(n int32, a *uint32) { C.glGenVertexArrays(C.GLsizei(n), (*C.GLuint)(unsafe.Pointer(a))) }
func GetProgramInfoLog(p uint32, m int32, l *int32, i *uint8) { C.glGetProgramInfoLog(C.GLuint(p), C.GLsizei(m), (*C.GLsizei)(unsafe.Pointer(l)), (*C.GLchar)(unsafe.Pointer(i))) }
func GetProgramiv(p uint32, n uint32, ps *int32) { C.glGetProgramiv(C.GLuint(p), C.GLenum(n), (*C.GLint)(unsafe.Pointer(ps))) }
func GetShaderInfoLog(s uint32, m int32, l *int32, i *uint8) { C.glGetShaderInfoLog(C.GLuint(s), C.GLsizei(m), (*C.GLsizei)(unsafe.Pointer(l)), (*C.GLchar)(unsafe.Pointer(i))) }
func GetShaderiv(s uint32, n uint32, ps *int32) { C.glGetShaderiv(C.GLuint(s), C.GLenum(n), (*C.GLint)(unsafe.Pointer(ps))) }
func GetString(m uint32) *uint8 { return (*uint8)(unsafe.Pointer(C.glGetString(C.GLenum(m)))) }
func GetUniformLocation(p uint32, n *uint8) int32 { return int32(C.glGetUniformLocation(C.GLuint(p), (*C.GLchar)(unsafe.Pointer(n)))) }
func LinkProgram(p uint32) { C.glLinkProgram(C.GLuint(p)) }
func ShaderSource(s, c uint32, st **uint8, l *int32) { C.glShaderSource(C.GLuint(s), C.GLsizei(c), (**C.GLchar)(unsafe.Pointer(st)), (*C.GLint)(unsafe.Pointer(l))) }
func TexImage2D(t uint32, l, i, w, h, b, f, t6 uint32, p unsafe.Pointer) { C.glTexImage2D(C.GLenum(t), C.GLint(l), C.GLint(i), C.GLsizei(w), C.GLsizei(h), C.GLint(b), C.GLenum(f), C.GLenum(t6), p) }
func TexParameteri(t, p uint32, p2 int32) { C.glTexParameteri(C.GLenum(t), C.GLenum(p), C.GLint(p2)) }
func Uniform1i(l int32, v int32) { C.glUniform1i(C.GLint(l), C.GLint(v)) }
func Uniform3fv(l, c int32, v *float32) { C.glUniform3fv(C.GLint(l), C.GLsizei(c), (*C.GLfloat)(unsafe.Pointer(v))) }
func Uniform4f(l int32, v0, v1, v2, v3 float32) { C.glUniform4f(C.GLint(l), C.GLfloat(v0), C.GLfloat(v1), C.GLfloat(v2), C.GLfloat(v3)) }
func UniformMatrix4fv(l, c int32, t bool, v *float32) { var b C.GLboolean; if t { b = 1 }; C.glUniformMatrix4fv(C.GLint(l), C.GLsizei(c), b, (*C.GLfloat)(unsafe.Pointer(v))) }
func UseProgram(p uint32) { C.glUseProgram(C.GLuint(p)) }
func VertexAttribPointerWithOffset(i uint32, s int32, t uint32, n bool, st int32, l uintptr) { var b C.GLboolean; if n { b = 1 }; C.glVertexAttribPointer(C.GLuint(i), C.GLint(s), C.GLenum(t), b, C.GLsizei(st), unsafe.Pointer(l)) }
func Viewport(x, y, w, h int32) { C.glViewport(C.GLint(x), C.GLint(y), C.GLsizei(w), C.GLsizei(h)) }
