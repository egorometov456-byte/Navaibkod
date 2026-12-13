#include <android_native_app_glue.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <cmath>
#include <ctime>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "StreetRacing", __VA_ARGS__)

static const char* VERT = R"(
attribute vec2 aPos;
uniform vec2 uOffset;
uniform vec2 uScale;
void main() { gl_Position = vec4(aPos * uScale + uOffset, 0.0, 1.0); }
)";
static const char* FRAG = R"(
precision mediump float;
uniform vec4 uColor;
void main() { gl_FragColor = uColor; }
)";

struct Game {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    GLuint program = 0;
    GLint posLoc = -1, colorLoc = -1, offsetLoc = -1, scaleLoc = -1;
    int width = 1, height = 1;
    float steer = 0.0f;
    float carX = 0.0f;
    bool running = true;
};

static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[512]; glGetShaderInfoLog(s, 512, nullptr, log); LOGI("Shader: %s", log); }
    return s;
}

static void drawRect(Game& g, float x, float y, float w, float h,
                     float r, float gr, float b) {
    const GLfloat v[] = {-1,-1, 1,-1, -1,1, 1,1};
    glUseProgram(g.program);
    glEnableVertexAttribArray(g.posLoc);
    glVertexAttribPointer(g.posLoc, 2, GL_FLOAT, GL_FALSE, 0, v);
    glUniform2f(g.offsetLoc, x, y);
    glUniform2f(g.scaleLoc, w, h);
    glUniform4f(g.colorLoc, r, gr, b, 1.0f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(g.posLoc);
}

static bool initDisplay(Game& g, ANativeWindow* window) {
    g.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g.display == EGL_NO_DISPLAY || !eglInitialize(g.display, 0, 0)) return false;
    const EGLint attrs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_BLUE_SIZE,8,EGL_GREEN_SIZE,8,
        EGL_RED_SIZE,8,EGL_NONE};
    EGLConfig config; EGLint count;
    eglChooseConfig(g.display, attrs, &config, 1, &count);
    if (!count) return false;
    EGLint format; eglGetConfigAttrib(g.display, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(window, 0, 0, format);
    g.surface = eglCreateWindowSurface(g.display, config, window, nullptr);
    const EGLint ctxAttrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    g.context = eglCreateContext(g.display, config, EGL_NO_CONTEXT, ctxAttrs);
    if (g.surface == EGL_NO_SURFACE || g.context == EGL_NO_CONTEXT) return false;
    if (!eglMakeCurrent(g.display, g.surface, g.surface, g.context)) return false;

    GLuint vs = compileShader(GL_VERTEX_SHADER, VERT);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, FRAG);
    g.program = glCreateProgram();
    glAttachShader(g.program, vs); glAttachShader(g.program, fs);
    glLinkProgram(g.program);
    glDeleteShader(vs); glDeleteShader(fs);
    g.posLoc = glGetAttribLocation(g.program, "aPos");
    g.colorLoc = glGetUniformLocation(g.program, "uColor");
    g.offsetLoc = glGetUniformLocation(g.program, "uOffset");
    g.scaleLoc = glGetUniformLocation(g.program, "uScale");
    eglQuerySurface(g.display, g.surface, EGL_WIDTH, &g.width);
    eglQuerySurface(g.display, g.surface, EGL_HEIGHT, &g.height);
    glViewport(0, 0, g.width, g.height);
    return true;
}

static void render(Game& g) {
    if (g.display == EGL_NO_DISPLAY) return;
    glViewport(0, 0, g.width, g.height);
    glClearColor(0.35f, 0.62f, 0.82f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Road and lane markings: first playable-scene placeholder.
    drawRect(g, 0, -0.05f, 0.43f, 1.0f, 0.18f, 0.19f, 0.20f);
    drawRect(g, -0.29f, 0.0f, 0.012f, 1.0f, 0.95f, 0.91f, 0.72f);
    drawRect(g,  0.29f, 0.0f, 0.012f, 1.0f, 0.95f, 0.91f, 0.72f);

    // Dashed center line moves to suggest forward motion.
    float phase = float(std::fmod(double(std::clock()) / CLOCKS_PER_SEC * 0.7, 0.55));
    for (int i = 0; i < 4; ++i) {
        float y = -0.85f + i * 0.55f + phase;
        drawRect(g, 0, y, 0.012f, 0.13f, 0.95f, 0.88f, 0.55f);
    }

    // Player car.
    drawRect(g, g.carX, -0.58f, 0.095f, 0.20f, 0.80f, 0.08f, 0.06f);
    drawRect(g, g.carX, -0.54f, 0.060f, 0.075f, 0.10f, 0.18f, 0.25f);
    eglSwapBuffers(g.display, g.surface);
}

static void termDisplay(Game& g) {
    if (g.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(g.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g.context != EGL_NO_CONTEXT) eglDestroyContext(g.display, g.context);
        if (g.surface != EGL_NO_SURFACE) eglDestroySurface(g.display, g.surface);
        eglTerminate(g.display);
    }
    g.display = EGL_NO_DISPLAY; g.context = EGL_NO_CONTEXT; g.surface = EGL_NO_SURFACE;
}

static void handleCmd(android_app* app, int32_t cmd) {
    auto* g = static_cast<Game*>(app->userData);
    if (!g) return;
    if (cmd == APP_CMD_INIT_WINDOW && app->window) initDisplay(*g, app->window);
    if (cmd == APP_CMD_TERM_WINDOW) termDisplay(*g);
}

static int32_t handleInput(android_app* app, AInputEvent* event) {
    auto* g = static_cast<Game*>(app->userData);
    if (!g || AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION) return 0;
    int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_MOVE) {
        float x = AMotionEvent_getX(event, 0) / float(g->width);
        g->carX = (x - 0.5f) * 0.72f;
        if (g->carX < -0.25f) g->carX = -0.25f;
        if (g->carX >  0.25f) g->carX =  0.25f;
        return 1;
    }
    return 1;
}

void android_main(android_app* app) {
    app_dummy();
    Game game;
    app->userData = &game;
    app->onAppCmd = handleCmd;
    app->onInputEvent = handleInput;
    LOGI("Street Racing Mobile started");
    while (game.running) {
        int events; android_poll_source* source;
        while (ALooper_pollOnce(game.display == EGL_NO_DISPLAY ? -1 : 0,
                                nullptr, &events, (void**)&source) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) { game.running = false; break; }
        }
        if (game.display != EGL_NO_DISPLAY) render(game);
    }
    termDisplay(game);
}
