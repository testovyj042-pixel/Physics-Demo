/* Рендер сцен на компьютере без экрана (Mesa EGL) — для проверки картинки.
 * Использование: screenshot <сцена 0..9> <секунды> <ширина> <высота> <файл.ppm> [menu] */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "scenes.h"

int main(int argc, char** argv) {
    if (argc < 6) return 2;
    int scene = atoi(argv[1]), W = atoi(argv[3]), H = atoi(argv[4]);
    double seconds = atof(argv[2]);
    PFNEGLGETPLATFORMDISPLAYEXTPROC getDisplay =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = getDisplay(0x31DD /* surfaceless */, EGL_DEFAULT_DISPLAY, NULL);
    if (!eglInitialize(d, NULL, NULL)) return 3;
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext c = eglCreateContext(d, (EGLConfig)0, EGL_NO_CONTEXT, ctx);
    if (!eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c)) return 4;
    GLuint fbo, rb[2];
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenRenderbuffers(2, rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[0]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, W, H);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[1]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);

    app_state* a = app_create();
    if (!app_gl_init(a)) return 5;
    app_resize(a, W, H);
    app_select(a, scene);
    for (int i = 0; i < (int)(seconds * 60); ++i) app_frame(a, 1.0 / 60.0);
    if (argc > 6) {
        if (argc > 7 && atoi(argv[7]) >= 5) { /* страница своих тестов: добавим пример и пару ошибок */
            char err[160];
            scene_add_custom(scene_custom_example(), err, sizeof(err));
            scene_add_custom("ground\nball 0 5 0 1 1\nball 3 5 0 1 1\nname Падение шаров\n", err, sizeof(err));
        }
        app_open_menu(a, 1);
        if (argc > 7) app_menu_page(a, atoi(argv[7]));
    }
    app_frame(a, 0);

    unsigned char* px = malloc((size_t)W * H * 4);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
    FILE* f = fopen(argv[5], "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int y = H - 1; y >= 0; --y)
        for (int x = 0; x < W; ++x) fwrite(&px[(y * W + x) * 4], 1, 3, f);
    fclose(f);
    int err = glGetError();
    if (err) fprintf(stderr, "GL error 0x%x\n", err);
    app_gl_free(a);
    app_destroy(a);
    free(px);
    return err ? 1 : 0;
}
