/* Точка входа Android: чистый нативный код (NativeActivity), без Java. */
#include <EGL/egl.h>
#include <android/log.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "physdemo", __VA_ARGS__)

typedef struct {
    struct android_app* android;
    app_state* app;
    EGLDisplay display;
    EGLSurface surface;
    EGLContext context;
    int focused;
    double last;
} host;

static struct android_app* g_android;
static int g_attached;

/* Текст из буфера обмена Android через JNI. Возвращает malloc-строку или NULL. */
static char* read_clipboard(void) {
    JavaVM* vm = g_android->activity->vm;
    JNIEnv* env = NULL;
    if ((*vm)->AttachCurrentThread(vm, (void*)&env, NULL) != JNI_OK || !env) return NULL;
    g_attached = 1;
    char* result = NULL;
    (*env)->PushLocalFrame(env, 16);
    jobject act = g_android->activity->clazz;
    jclass ctx = (*env)->GetObjectClass(env, act);
    jmethodID getService = (*env)->GetMethodID(env, ctx, "getSystemService",
                                               "(Ljava/lang/String;)Ljava/lang/Object;");
    jobject cm = getService ? (*env)->CallObjectMethod(env, act, getService,
                                                       (*env)->NewStringUTF(env, "clipboard")) : NULL;
    jobject clip = NULL, item = NULL, text = NULL;
    if (cm && !(*env)->ExceptionCheck(env)) {
        jclass cmc = (*env)->GetObjectClass(env, cm);
        jmethodID getClip = (*env)->GetMethodID(env, cmc, "getPrimaryClip", "()Landroid/content/ClipData;");
        clip = getClip ? (*env)->CallObjectMethod(env, cm, getClip) : NULL;
    }
    if (clip && !(*env)->ExceptionCheck(env)) {
        jclass cc = (*env)->GetObjectClass(env, clip);
        jmethodID count = (*env)->GetMethodID(env, cc, "getItemCount", "()I");
        jmethodID getItem = (*env)->GetMethodID(env, cc, "getItemAt", "(I)Landroid/content/ClipData$Item;");
        if (count && getItem && (*env)->CallIntMethod(env, clip, count) > 0)
            item = (*env)->CallObjectMethod(env, clip, getItem, 0);
    }
    if (item && !(*env)->ExceptionCheck(env)) {
        jclass ic = (*env)->GetObjectClass(env, item);
        jmethodID coerce = (*env)->GetMethodID(env, ic, "coerceToText",
                                               "(Landroid/content/Context;)Ljava/lang/CharSequence;");
        text = coerce ? (*env)->CallObjectMethod(env, item, coerce, act) : NULL;
    }
    if (text && !(*env)->ExceptionCheck(env)) {
        jclass tc = (*env)->GetObjectClass(env, text);
        jmethodID toString = (*env)->GetMethodID(env, tc, "toString", "()Ljava/lang/String;");
        jstring js = toString ? (jstring)(*env)->CallObjectMethod(env, text, toString) : NULL;
        if (js && !(*env)->ExceptionCheck(env)) {
            const char* utf = (*env)->GetStringUTFChars(env, js, NULL);
            if (utf) {
                result = strdup(utf);
                (*env)->ReleaseStringUTFChars(env, js, utf);
            }
        }
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);   /* нет доступа к буферу и т.п. */
    (*env)->PopLocalFrame(env, NULL);
    return result;
}

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static void egl_stop(host* h) {
    if (h->display == EGL_NO_DISPLAY) return;
    if (h->context != EGL_NO_CONTEXT) app_gl_free(h->app);
    eglMakeCurrent(h->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (h->context != EGL_NO_CONTEXT) eglDestroyContext(h->display, h->context);
    if (h->surface != EGL_NO_SURFACE) eglDestroySurface(h->display, h->surface);
    eglTerminate(h->display);
    h->display = EGL_NO_DISPLAY;
    h->surface = EGL_NO_SURFACE;
    h->context = EGL_NO_CONTEXT;
}

static int egl_start(host* h) {
    h->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(h->display, NULL, NULL)) return 0;
    const EGLint attribs[] = {EGL_RENDERABLE_TYPE, 0x40 /* ES3 */, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                              EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
                              EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig config;
    EGLint n = 0;
    if (!eglChooseConfig(h->display, attribs, &config, 1, &n) || n < 1) return 0;
    h->surface = eglCreateWindowSurface(h->display, config, h->android->window, NULL);
    const EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    h->context = eglCreateContext(h->display, config, EGL_NO_CONTEXT, ctx);
    if (h->surface == EGL_NO_SURFACE || h->context == EGL_NO_CONTEXT) return 0;
    if (!eglMakeCurrent(h->display, h->surface, h->surface, h->context)) return 0;
    return app_gl_init(h->app);
}

static void on_cmd(struct android_app* android, int32_t cmd) {
    host* h = android->userData;
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (android->window && !egl_start(h)) {
                LOGE("не удалось запустить OpenGL ES 3.0");
                egl_stop(h);
            }
            break;
        case APP_CMD_TERM_WINDOW: egl_stop(h); break;
        case APP_CMD_GAINED_FOCUS: h->focused = 1; h->last = now(); break;
        case APP_CMD_LOST_FOCUS: h->focused = 0; break;
        default: break;
    }
}

static int32_t on_input(struct android_app* android, AInputEvent* e) {
    host* h = android->userData;
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) {
        if (AKeyEvent_getKeyCode(e) != AKEYCODE_BACK) return 0;
        if (AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_UP) return app_back(h->app);
        return 0;
    }
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) return 0;
    int32_t action = AMotionEvent_getAction(e);
    int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
    size_t index = (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                            AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    if (masked == AMOTION_EVENT_ACTION_MOVE || masked == AMOTION_EVENT_ACTION_CANCEL) {
        for (size_t i = 0; i < AMotionEvent_getPointerCount(e); ++i)
            app_pointer(h->app, masked == AMOTION_EVENT_ACTION_MOVE ? APP_MOVE : APP_CANCEL,
                        AMotionEvent_getPointerId(e, i), AMotionEvent_getX(e, i),
                        AMotionEvent_getY(e, i));
        return 1;
    }
    app_touch t;
    if (masked == AMOTION_EVENT_ACTION_DOWN || masked == AMOTION_EVENT_ACTION_POINTER_DOWN)
        t = APP_DOWN;
    else if (masked == AMOTION_EVENT_ACTION_UP || masked == AMOTION_EVENT_ACTION_POINTER_UP)
        t = APP_UP;
    else
        return 0;
    app_pointer(h->app, t, AMotionEvent_getPointerId(e, index), AMotionEvent_getX(e, index),
                AMotionEvent_getY(e, index));
    return 1;
}

void android_main(struct android_app* android) {
    host h = {0};
    h.android = android;
    h.app = app_create();
    h.display = EGL_NO_DISPLAY;
    h.surface = EGL_NO_SURFACE;
    h.context = EGL_NO_CONTEXT;
    g_android = android;
    android->userData = &h;
    {
        app_host host = {android->activity->internalDataPath, read_clipboard};
        app_set_host(h.app, &host);
    }
    android->onAppCmd = on_cmd;
    android->onInputEvent = on_input;
    ANativeActivity_setWindowFlags(android->activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    h.last = now();

    while (!android->destroyRequested) {
        int events;
        struct android_poll_source* source;
        int drawing = h.focused && h.display != EGL_NO_DISPLAY;
        while (ALooper_pollOnce(drawing ? 0 : -1, NULL, &events, (void**)&source) >= 0) {
            if (source) source->process(android, source);
            if (android->destroyRequested) break;
            drawing = h.focused && h.display != EGL_NO_DISPLAY;
        }
        if (android->destroyRequested || h.display == EGL_NO_DISPLAY) continue;
        if (!h.focused) continue;
        EGLint w = 0, ht = 0;
        eglQuerySurface(h.display, h.surface, EGL_WIDTH, &w);
        eglQuerySurface(h.display, h.surface, EGL_HEIGHT, &ht);
        app_resize(h.app, w, ht);
        double t = now();
        app_frame(h.app, t - h.last);
        h.last = t;
        eglSwapBuffers(h.display, h.surface);
    }
    egl_stop(&h);
    app_destroy(h.app);
    if (g_attached) (*android->activity->vm)->DetachCurrentThread(android->activity->vm);
}
