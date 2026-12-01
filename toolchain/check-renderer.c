// Draw a triangle to an EGL pbuffer and read one fragment from the framebuffer.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check_egl(EGLBoolean ok, const char *operation)
{
    if (!ok) {
        fprintf(stderr, "%s failed with EGL error %#x\n", operation, eglGetError());
        exit(EXIT_FAILURE);
    }
}

static GLuint compile_shader(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    GLint ok;
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "Shader compilation failed: %s\n", log);
        exit(EXIT_FAILURE);
    }
    return shader;
}

int main(void)
{
    PFNEGLGETPLATFORMDISPLAYEXTPROC get_display =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (!get_display) {
        fprintf(stderr, "eglGetPlatformDisplayEXT unavailable\n");
        return EXIT_FAILURE;
    }
    EGLDisplay display = get_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    EGLint major, minor, count;
    EGLConfig config;
    const EGLint config_attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE,
    };
    const EGLint surface_attributes[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    const EGLint context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    check_egl(eglInitialize(display, &major, &minor), "eglInitialize");
    check_egl(eglBindAPI(EGL_OPENGL_ES_API), "eglBindAPI");
    check_egl(eglChooseConfig(display, config_attributes, &config, 1, &count), "eglChooseConfig");
    if (count == 0) {
        fprintf(stderr, "Missing RGBA8 pbuffer configuration\n");
        return EXIT_FAILURE;
    }
    EGLSurface surface = eglCreatePbufferSurface(display, config, surface_attributes);
    check_egl(surface != EGL_NO_SURFACE, "eglCreatePbufferSurface");
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attributes);
    check_egl(context != EGL_NO_CONTEXT, "eglCreateContext");
    check_egl(eglMakeCurrent(display, surface, surface, context), "eglMakeCurrent");
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    if (!renderer || !strstr(renderer, "llvmpipe")) {
        fprintf(stderr, "Expected llvmpipe, got %s\n", renderer ? renderer : "(null)");
        return EXIT_FAILURE;
    }
    printf("EGL %d.%d, renderer %s\n", major, minor, renderer);
    fflush(stdout);

    GLuint vertex = compile_shader(GL_VERTEX_SHADER,
        "attribute vec2 p; void main() { gl_Position = vec4(p, 0.0, 1.0); }");
    GLuint fragment = compile_shader(GL_FRAGMENT_SHADER,
        "precision mediump float; void main() { gl_FragColor = vec4(0.125, 0.5, 0.875, 1.0); }");
    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "p");
    glLinkProgram(program);
    GLint linked;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), NULL, log);
        fprintf(stderr, "Program link failed: %s\n", log);
        return EXIT_FAILURE;
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    glUseProgram(program);
    const GLfloat vertices[] = {-1, -1, 3, -1, -1, 3};
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, vertices);
    glEnableVertexAttribArray(0);
    glViewport(0, 0, 16, 16);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    GLubyte pixel[4] = {0};
    glReadPixels(8, 8, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        fprintf(stderr, "Drawing and readback failed with GL error %#x\n", err);
        return EXIT_FAILURE;
    }
    printf("RV64 GLES pixel %u %u %u %u\n", pixel[0], pixel[1], pixel[2], pixel[3]);
    glDeleteProgram(program);
    check_egl(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT), "release context");
    check_egl(eglDestroyContext(display, context), "eglDestroyContext");
    check_egl(eglDestroySurface(display, surface), "eglDestroySurface");
    check_egl(eglTerminate(display), "eglTerminate");
    if (abs(pixel[0] - 32) > 1 || abs(pixel[1] - 128) > 1 ||
        abs(pixel[2] - 223) > 1 || pixel[3] != 255) {
        fprintf(stderr, "Unexpected shader output\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
