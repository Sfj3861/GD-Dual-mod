#include <Geode/Geode.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <GLES2/gl2.h>

using namespace geode::prelude;

namespace {
GLuint s_frameTexture = 0;
GLuint s_program = 0;
GLint s_sampler = -1;
GLsizei s_textureWidth = 0;
GLsizei s_textureHeight = 0;
bool s_loggedActive = false;

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        if (length > 1) {
            std::string info(static_cast<size_t>(length), '\0');
            glGetShaderInfoLog(shader, length, nullptr, info.data());
            log::error("GD Dual: shader compilation failed: {}", info);
        }
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool ensureProgram() {
    if (s_program) return true;

    static constexpr char vertexSource[] =
        "attribute vec2 a_position;"
        "attribute vec2 a_uv;"
        "varying vec2 v_uv;"
        "void main(){ gl_Position=vec4(a_position,0.0,1.0); v_uv=a_uv; }";

    static constexpr char fragmentSource[] =
        "precision mediump float;"
        "varying vec2 v_uv;"
        "uniform sampler2D u_texture;"
        "void main(){ gl_FragColor=texture2D(u_texture,v_uv); }";

    GLuint vs = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }

    GLuint program = glCreateProgram();
    if (!program) {
        glDeleteShader(vs);
        glDeleteShader(fs);
        return false;
    }

    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_uv");
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        if (length > 1) {
            std::string info(static_cast<size_t>(length), '\0');
            glGetProgramInfoLog(program, length, nullptr, info.data());
            log::error("GD Dual: program link failed: {}", info);
        }
        glDeleteProgram(program);
        return false;
    }

    GLint sampler = glGetUniformLocation(program, "u_texture");
    if (sampler < 0) {
        glDeleteProgram(program);
        return false;
    }

    s_program = program;
    s_sampler = sampler;
    return true;
}

bool ensureFrameTexture(GLsizei width, GLsizei height) {
    if (width <= 0 || height <= 0) return false;

    GLint previousActiveTexture = GL_TEXTURE0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
    glActiveTexture(GL_TEXTURE0);

    GLint previousTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);

    if (!s_frameTexture) glGenTextures(1, &s_frameTexture);
    if (!s_frameTexture) {
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
        glActiveTexture(static_cast<GLenum>(previousActiveTexture));
        return false;
    }

    glBindTexture(GL_TEXTURE_2D, s_frameTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (s_textureWidth != width || s_textureHeight != height) {
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
            GL_RGBA, GL_UNSIGNED_BYTE, nullptr
        );
        if (glGetError() != GL_NO_ERROR) {
            s_textureWidth = 0;
            s_textureHeight = 0;
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
            glActiveTexture(static_cast<GLenum>(previousActiveTexture));
            return false;
        }
        s_textureWidth = width;
        s_textureHeight = height;
    }

    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glActiveTexture(static_cast<GLenum>(previousActiveTexture));
    return true;
}

struct AttributeState {
    GLint enabled = GL_FALSE;
    GLint size = 4;
    GLint type = GL_FLOAT;
    GLint normalized = GL_FALSE;
    GLint stride = 0;
    GLint buffer = 0;
    void* pointer = nullptr;
};

AttributeState saveAttribute(GLuint index) {
    AttributeState state;
    glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &state.enabled);
    glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_SIZE, &state.size);
    glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_TYPE, &state.type);
    glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &state.normalized);
    glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &state.stride);
    glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &state.buffer);
    glGetVertexAttribPointerv(index, GL_VERTEX_ATTRIB_ARRAY_POINTER, &state.pointer);
    return state;
}

void restoreAttribute(GLuint index, const AttributeState& state) {
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(state.buffer));
    glVertexAttribPointer(
        index, state.size, static_cast<GLenum>(state.type),
        static_cast<GLboolean>(state.normalized), state.stride, state.pointer
    );
    if (state.enabled) glEnableVertexAttribArray(index);
    else glDisableVertexAttribArray(index);
}

void drawPanel(float left, float bottom, float right, float top) {
    const GLfloat vertices[] = {
        left,  bottom, 0.f, 0.f,
        right, bottom, 1.f, 0.f,
        left,  top,    0.f, 1.f,
        right, top,    1.f, 1.f
    };

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices + 2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void composeSplitFrame() {
    auto mod = Mod::get();
    if (!mod ||
        !mod->getSettingValue<bool>("activate") ||
        !mod->getSettingValue<bool>("second_view")) {
        return;
    }

    GLint viewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const GLsizei width = viewport[2];
    const GLsizei height = viewport[3];
    if (width < 2 || height < 2) return;

    if (!ensureProgram() || !ensureFrameTexture(width, height)) return;

    // Capture from the framebuffer currently selected by the game.
    // Crucially, never bind framebuffer 0: Android may be rendering into
    // an engine-owned framebuffer and replacing it causes a black screen.
    GLint originalFramebuffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &originalFramebuffer);

    GLint oldActiveTexture = GL_TEXTURE0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActiveTexture);
    glActiveTexture(GL_TEXTURE0);

    GLint oldTexture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture);
    glBindTexture(GL_TEXTURE_2D, s_frameTexture);

    while (glGetError() != GL_NO_ERROR) {}
    glCopyTexSubImage2D(
        GL_TEXTURE_2D, 0, 0, 0,
        viewport[0], viewport[1], width, height
    );
    const GLenum captureError = glGetError();

    if (captureError != GL_NO_ERROR) {
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldTexture));
        glActiveTexture(static_cast<GLenum>(oldActiveTexture));
        log::warn("GD Dual: frame capture failed ({}); original frame preserved.", captureError);
        return;
    }

    GLint oldProgram = 0;
    GLint oldArrayBuffer = 0;
    GLint oldScissorBox[4] = {0, 0, 0, 0};
    GLboolean oldBlend = glIsEnabled(GL_BLEND);
    GLboolean oldDepth = glIsEnabled(GL_DEPTH_TEST);
    GLboolean oldStencil = glIsEnabled(GL_STENCIL_TEST);
    GLboolean oldCull = glIsEnabled(GL_CULL_FACE);
    GLboolean oldScissor = glIsEnabled(GL_SCISSOR_TEST);
    GLboolean oldDither = glIsEnabled(GL_DITHER);
    GLboolean oldColorMask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
    GLfloat oldClearColor[4] = {0.f, 0.f, 0.f, 0.f};

    glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &oldArrayBuffer);
    glGetIntegerv(GL_SCISSOR_BOX, oldScissorBox);
    glGetBooleanv(GL_COLOR_WRITEMASK, oldColorMask);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, oldClearColor);

    const AttributeState oldPosition = saveAttribute(0);
    const AttributeState oldUV = saveAttribute(1);

    // Draw directly into the framebuffer that was active during capture.
    // No framebuffer switch and no clear are needed: the two quads cover
    // the complete viewport and each receives the same captured image.
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DITHER);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(s_program);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, s_frameTexture);
    glUniform1i(s_sampler, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);

    if (width >= height) {
        drawPanel(-1.f, -1.f, 0.f, 1.f);
        drawPanel(0.f, -1.f, 1.f, 1.f);
    } else {
        drawPanel(-1.f, 0.f, 1.f, 1.f);
        drawPanel(-1.f, -1.f, 1.f, 0.f);
    }

    // Restore every GL state touched by the compositor.
    restoreAttribute(0, oldPosition);
    restoreAttribute(1, oldUV);
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(oldArrayBuffer));
    glUseProgram(static_cast<GLuint>(oldProgram));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldTexture));
    glActiveTexture(static_cast<GLenum>(oldActiveTexture));
    glViewport(viewport[0], viewport[1], width, height);
    glScissor(oldScissorBox[0], oldScissorBox[1], oldScissorBox[2], oldScissorBox[3]);
    glColorMask(oldColorMask[0], oldColorMask[1], oldColorMask[2], oldColorMask[3]);
    glClearColor(oldClearColor[0], oldClearColor[1], oldClearColor[2], oldClearColor[3]);

    if (oldBlend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (oldDepth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (oldStencil) glEnable(GL_STENCIL_TEST); else glDisable(GL_STENCIL_TEST);
    if (oldCull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    if (oldScissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    if (oldDither) glEnable(GL_DITHER); else glDisable(GL_DITHER);

    GLint framebufferAfter = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebufferAfter);
    if (framebufferAfter != originalFramebuffer) {
        log::error("GD Dual: framebuffer binding changed unexpectedly during composition.");
    }

    if (!s_loggedActive) {
        s_loggedActive = true;
        log::info("GD Dual: safe split presentation active on the game's framebuffer.");
    }
}

} // namespace

class $modify(GDDualDirector, cocos2d::CCDirector) {
    void drawScene() {
        cocos2d::CCDirector::drawScene();
        composeSplitFrame();
    }
};

$on_mod(Loaded) {
    log::info("GD Dual (experimental): safe split compositor initialized.");
}
