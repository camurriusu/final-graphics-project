#ifndef _SHADER_H_
#define _SHADER_H_

#include <glad/gl.h>
#include <string>

GLuint LoadShadersFromFile(const char *vertex_file_path, const char *fragment_file_path, const char *common_file_path = nullptr, const char *trace_file_path = nullptr);

GLuint LoadShadersFromString(std::string VertexShaderCode, std::string FragmentShaderCode);

// Set a number in a shader, program must be in use
void SetUniform(GLuint programID, const char *name, float value);

#endif
