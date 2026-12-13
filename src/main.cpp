#include <Geode/Geode.hpp>

#ifdef GEODE_IS_ANDROID
#include <Geode/utils/AndroidEvent.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/cocos/platform/CCEGLView.h>
#include <GLES2/gl2.h>
#include <algorithm>
#include <unordered_map>
#include <vector>
#endif

using namespace geode::prelude;

#ifdef GEODE_IS_ANDROID
namespace {
    bool g_splitPresentationActive = false;
    GLuint g_frameTexture = 0;
    GLuint g_program = 0;
    GLint g_position = -1;
    GLint g_texCoord = -1;
    GLint g_sampler = -1;
    int g_textureWidth = 0;
    int g_textureHeight = 0;

    enum class TouchRegion : uint8_t { First, Second };
    std::unordered_map<int, TouchRegion> g_touchRegions;

    bool featureEnabled() {
        auto mod = Mod::get();
        return mod && mod->getSettingValue<bool>("activate")
            && mod->getSettingValue<bool>("second_view");
    }

    bool compileShader(GLuint shader, const char* source) {
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::vector<char> log(static_cast<size_t>(std::max(1, length)));
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            log::error("GD Dual shader error: {}", log.data());
        }
        return ok == GL_TRUE;
    }

    bool ensureRenderer() {
        if (g_program && g_frameTexture) return true;
        static constexpr char vertexSource[] =
            "attribute vec2 a_position; attribute vec2 a_texCoord; "
            "varying vec2 v_texCoord; "
            "void main(){ gl_Position=vec4(a_position,0.0,1.0); v_texCoord=a_texCoord; }";
        static constexpr char fragmentSource[] =
            "precision mediump float; varying vec2 v_texCoord; "
            "uniform sampler2D u_texture; "
            "void main(){ gl_FragColor=texture2D(u_texture,v_texCoord); }";

        GLuint vs = glCreateShader(GL_VERTEX_SHADER);
        GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
        if (!vs || !fs || !compileShader(vs, vertexSource) || !compileShader(fs, fragmentSource)) {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return false;
        }
        g_program = glCreateProgram();
        glAttachShader(g_program, vs);
        glAttachShader(g_program, fs);
        glBindAttribLocation(g_program, 0, "a_position");
        glBindAttribLocation(g_program, 1, "a_texCoord");
        glLinkProgram(g_program);
        glDeleteShader(vs);
        glDeleteShader(fs);
        GLint linked = GL_FALSE;
        glGetProgramiv(g_program, GL_LINK_STATUS, &linked);
        if (!linked) {
            glDeleteProgram(g_program);
            g_program = 0;
            return false;
        }
        g_position = 0;
        g_texCoord = 1;
        g_sampler = glGetUniformLocation(g_program, "u_texture");
        GLint oldActiveTexture = GL_TEXTURE0;
        GLint oldTextureBinding = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActiveTexture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTextureBinding);
        glGenTextures(1, &g_frameTexture);
        glBindTexture(GL_TEXTURE_2D, g_frameTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldTextureBinding));
        glActiveTexture(static_cast<GLenum>(oldActiveTexture));
        return g_frameTexture != 0;
    }

    void drawPanel(float panelAspect, float imageAspect) {
        float sx = 1.f, sy = 1.f;
        if (panelAspect < imageAspect) sx = panelAspect / imageAspect;
        else sy = imageAspect / panelAspect;

        const GLfloat vertices[] = {
            -sx, -sy,  0.f, 0.f,
             sx, -sy,  1.f, 0.f,
            -sx,  sy,  0.f, 1.f,
             sx,  sy,  1.f, 1.f
        };
        // Client-side vertex arrays require no VBO to be bound in GLES2.
        glVertexAttribPointer(static_cast<GLuint>(g_position), 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices);
        glVertexAttribPointer(static_cast<GLuint>(g_texCoord), 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), vertices + 2);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    void presentSplitFrame() {
        g_splitPresentationActive = false;
        if (!featureEnabled() || !ensureRenderer()) return;

        GLint viewport[4] = {0, 0, 0, 0};
        glGetIntegerv(GL_VIEWPORT, viewport);
        const int width = viewport[2], height = viewport[3];
        if (width < 2 || height < 2) return;

        GLint oldActiveTexture = GL_TEXTURE0;
        GLint oldTexture0Binding = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActiveTexture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture0Binding);
        glBindTexture(GL_TEXTURE_2D, g_frameTexture);
        if (width != g_textureWidth || height != g_textureHeight) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            g_textureWidth = width;
            g_textureHeight = height;
        }
        // Do not clear the game's frame unless the framebuffer copy succeeded.
        while (glGetError() != GL_NO_ERROR) {}
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, viewport[0], viewport[1], width, height);
        if (glGetError() != GL_NO_ERROR) {
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldTexture0Binding));
            glActiveTexture(static_cast<GLenum>(oldActiveTexture));
            log::warn("GD Dual: framebuffer capture failed; original frame left untouched.");
            return;
        }

        const bool landscape = width >= height;
        const int firstWidth = landscape ? width / 2 : width;
        const int firstHeight = landscape ? height : height / 2;
        const int secondWidth = landscape ? width - firstWidth : width;
        const int secondHeight = landscape ? height : height - firstHeight;
        const float imageAspect = static_cast<float>(width) / static_cast<float>(height);
        const float panelAspect = static_cast<float>(firstWidth) / static_cast<float>(firstHeight);

        GLint oldProgram = 0, oldArrayBuffer = 0;
        GLint oldClearColor[4] = {0, 0, 0, 0};
        glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &oldArrayBuffer);
        GLfloat clearColor[4] = {0.f, 0.f, 0.f, 0.f};
        glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
        const GLboolean blend = glIsEnabled(GL_BLEND);
        const GLboolean depth = glIsEnabled(GL_DEPTH_TEST);
        const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(g_program);
        glBindTexture(GL_TEXTURE_2D, g_frameTexture);
        // Use client-side arrays explicitly; retaining the game's VBO makes stack pointers invalid.
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glUniform1i(g_sampler, 0);
        glEnableVertexAttribArray(static_cast<GLuint>(g_position));
        glEnableVertexAttribArray(static_cast<GLuint>(g_texCoord));

        glViewport(viewport[0], viewport[1], firstWidth, firstHeight);
        drawPanel(panelAspect, imageAspect);
        glViewport(
            viewport[0] + (landscape ? firstWidth : 0),
            viewport[1] + (landscape ? 0 : firstHeight),
            secondWidth, secondHeight
        );
        drawPanel(
            static_cast<float>(secondWidth) / static_cast<float>(secondHeight),
            imageAspect
        );

        glDisableVertexAttribArray(static_cast<GLuint>(g_position));
        glDisableVertexAttribArray(static_cast<GLuint>(g_texCoord));
        glUseProgram(static_cast<GLuint>(oldProgram));
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(oldArrayBuffer));
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldTexture0Binding));
        glActiveTexture(static_cast<GLenum>(oldActiveTexture));
        glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        glViewport(viewport[0], viewport[1], width, height);
        if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        if (depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
        if (scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
        g_splitPresentationActive = true;
    }

    bool touchAdaptationEnabled() {
        auto mod = Mod::get();
        return g_splitPresentationActive && mod
            && mod->getSettingValue<bool>("activate")
            && mod->getSettingValue<bool>("adapt_controls");
    }

    void transformTouch(AndroidTouchInput::Data& touch, TouchRegion region,
                        bool landscape, float width, float height) {
        if (landscape) {
            const float half = width * 0.5f;
            touch.x = region == TouchRegion::First ? touch.x * 2.f : (touch.x - half) * 2.f;
        } else {
            const float half = height * 0.5f;
            touch.y = region == TouchRegion::First ? touch.y * 2.f : (touch.y - half) * 2.f;
        }
    }

    ListenerResult routeAndroidTouch(int64_t timestamp, int, int, AndroidRichInput input) {
        auto* touchInput = std::get_if<AndroidTouchInput>(&input);
        if (!touchInput || !touchAdaptationEnabled()) return ListenerResult::Propagate;
        auto view = cocos2d::CCEGLView::sharedOpenGLView();
        if (!view) return ListenerResult::Propagate;
        const auto frame = view->getFrameSize();
        const float width = frame.width, height = frame.height;
        if (width <= 0.f || height <= 0.f) return ListenerResult::Propagate;
        const bool landscape = width >= height;
        const float divider = (landscape ? width : height) * 0.5f;
        const auto type = touchInput->type();
        auto touches = touchInput->touches();
        std::vector<int> ids;
        std::vector<float> xs, ys;
        ids.reserve(touches.size()); xs.reserve(touches.size()); ys.reserve(touches.size());
        for (auto touch : touches) {
            auto it = g_touchRegions.find(touch.id);
            if (type == AndroidTouchInput::Type::Began || it == g_touchRegions.end()) {
                const float coordinate = landscape ? touch.x : touch.y;
                it = g_touchRegions.insert_or_assign(
                    touch.id, coordinate < divider ? TouchRegion::First : TouchRegion::Second
                ).first;
            }
            transformTouch(touch, it->second, landscape, width, height);
            ids.push_back(touch.id); xs.push_back(touch.x); ys.push_back(touch.y);
            if (type == AndroidTouchInput::Type::Ended || type == AndroidTouchInput::Type::Cancelled)
                g_touchRegions.erase(touch.id);
        }
        const double seconds = static_cast<double>(timestamp) / 1'000'000'000.0;
        switch (type) {
            case AndroidTouchInput::Type::Began:
                view->handleTouchesBegin(static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds); break;
            case AndroidTouchInput::Type::Moved:
                view->handleTouchesMove(static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds); break;
            case AndroidTouchInput::Type::Ended:
                view->handleTouchesEnd(static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds); break;
            case AndroidTouchInput::Type::Cancelled:
                view->handleTouchesCancel(static_cast<int>(ids.size()), ids.data(), xs.data(), ys.data(), seconds); break;
        }
        return ListenerResult::Stop;
    }

    ListenerHandle g_androidTouchListener;
}
#endif

#ifdef GEODE_IS_ANDROID
class $modify(GDDualDirectorHook, cocos2d::CCDirector) {
    void drawScene() {
        cocos2d::CCDirector::drawScene();
        presentSplitFrame();
    }
};
#endif

$on_mod(Loaded) {
#ifdef GEODE_IS_ANDROID
    g_androidTouchListener = AndroidRichInputEvent().listen(routeAndroidTouch, Priority::VeryEarly);
    log::info("GD Dual: global split renderer and Android touch routing initialized.");
#else
    log::info("GD Dual: esta compilacion esta preparada para Android.");
#endif
}
