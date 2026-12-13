#include <Geode/Geode.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <GLES2/gl2.h>

using namespace geode::prelude;

namespace {
GLuint g_texture = 0;
GLuint g_program = 0;
GLint g_position = -1;
GLint g_uv = -1;
GLint g_sampler = -1;
GLsizei g_width = 0;
GLsizei g_height = 0;
bool g_reported = false;

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool ensureProgram() {
    if (g_program) return true;
    static const char* vertex =
        "attribute vec2 a_position; attribute vec2 a_uv; varying vec2 v_uv;"
        "void main(){ gl_Position=vec4(a_position,0.0,1.0); v_uv=a_uv; }";
    static const char* fragment =
        "precision mediump float; varying vec2 v_uv; uniform sampler2D u_texture;"
        "void main(){ gl_FragColor=texture2D(u_texture,v_uv); }";
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertex);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragment);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_uv");
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        glDeleteProgram(program);
        return false;
    }
    g_program = program;
    g_position = glGetAttribLocation(program, "a_position");
    g_uv = glGetAttribLocation(program, "a_uv");
    g_sampler = glGetUniformLocation(program, "u_texture");
    return g_position >= 0 && g_uv >= 0 && g_sampler >= 0;
}

bool ensureTexture(GLsizei width, GLsizei height) {
    if (width <= 0 || height <= 0) return false;
    if (!g_texture) glGenTextures(1, &g_texture);
    if (!g_texture) return false;
    GLint oldActive = GL_TEXTURE0, oldBinding = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActive);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldBinding);
    glBindTexture(GL_TEXTURE_2D, g_texture);
    if (g_width != width || g_height != height) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        g_width = width;
        g_height = height;
    }
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldBinding));
    glActiveTexture(static_cast<GLenum>(oldActive));
    return true;
}

void drawPanel(float left, float bottom, float right, float top) {
    const GLfloat vertices[] = {
        left, bottom, 0.f, 0.f,
        right, bottom, 1.f, 0.f,
        left, top, 0.f, 1.f,
        right, top, 1.f, 1.f
    };
    glVertexAttribPointer(static_cast<GLuint>(g_position), 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices);
    glVertexAttribPointer(static_cast<GLuint>(g_uv), 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices + 2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void composeSplitFrame() {
    if (!Mod::get()->getSettingValue<bool>("activate") ||
        !Mod::get()->getSettingValue<bool>("second_view")) return;

    GLint viewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const GLsizei width = viewport[2], height = viewport[3];
    if (!ensureTexture(width, height) || !ensureProgram()) return;

    GLint oldActive = GL_TEXTURE0, oldBinding = 0, oldProgram = 0, oldArrayBuffer = 0;
    GLint oldBlend = glIsEnabled(GL_BLEND), oldDepth = glIsEnabled(GL_DEPTH_TEST);
    GLint oldScissor = glIsEnabled(GL_SCISSOR_TEST), oldCull = glIsEnabled(GL_CULL_FACE);
    GLfloat oldClear[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActive);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldBinding);
    glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &oldArrayBuffer);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, oldClear);

    glBindTexture(GL_TEXTURE_2D, g_texture);
    while (glGetError() != GL_NO_ERROR) {}
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, viewport[0], viewport[1], width, height);
    const GLenum copyError = glGetError();
    if (copyError != GL_NO_ERROR) {
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldBinding));
        glActiveTexture(static_cast<GLenum>(oldActive));
        return;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], width, height);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(g_program);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, g_texture);
    glUniform1i(g_sampler, 0);
    glEnableVertexAttribArray(static_cast<GLuint>(g_position));
    glEnableVertexAttribArray(static_cast<GLuint>(g_uv));

    if (width >= height) {
        drawPanel(-1.f, -1.f, 0.f, 1.f);
        drawPanel(0.f, -1.f, 1.f, 1.f);
    } else {
        drawPanel(-1.f, 0.f, 1.f, 1.f);
        drawPanel(-1.f, -1.f, 1.f, 0.f);
    }

    glDisableVertexAttribArray(static_cast<GLuint>(g_position));
    glDisableVertexAttribArray(static_cast<GLuint>(g_uv));
    glUseProgram(static_cast<GLuint>(oldProgram));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(oldArrayBuffer));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldBinding));
    glActiveTexture(static_cast<GLenum>(oldActive));
    glViewport(viewport[0], viewport[1], width, height);
    glClearColor(oldClear[0], oldClear[1], oldClear[2], oldClear[3]);
    if (oldBlend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (oldDepth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (oldScissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (oldCull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);

    if (!g_reported) {
        g_reported = true;
        log::info("GD Dual Experimental: composicion dividida ejecutada sobre el frame original.");
    }
}
}

// Nombre del mod: GD Dual (experimental).
// Experimental: el frame original se dibuja una sola vez y luego se duplica
// en dos paneles iguales. No crea una segunda simulacion ni cambia las fisicas.
class $modify(GDDualExperimentalDirector, CCDirector) {
    void drawScene() {
        CCDirector::drawScene();
        composeSplitFrame();
    }
};

$on_mod(Loaded) {
    log::info("GD Dual (experimental): division de pantalla habilitada.");
}
