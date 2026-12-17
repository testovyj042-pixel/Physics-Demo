#include "renderer.h"

#include <GLES3/gl3.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font_data.h"

#ifdef __ANDROID__
#include <android/log.h>
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "physdemo", __VA_ARGS__)
#else
#define LOGE(...) (fprintf(stderr, __VA_ARGS__), fputc('\n', stderr))
#endif

#define SHADOW_SIZE 2048
#define MAX_INSTANCES 2048
#define MAX_UI_VERTS 12000

typedef struct { float m[16]; float color[4]; } instance;
typedef struct { float x, y, u, v; unsigned char c[4]; } ui_vert;
typedef struct { GLuint vao, vbo, ibo, inst; int indices, count; instance* data; } mesh;

static struct {
    GLuint scene, depth, sky, ui;
    GLuint fbo, shadowTex, fontTex, uiVao, uiVbo, skyVao;
    mesh cube, sphere;
    ui_vert verts[MAX_UI_VERTS];
    int nverts, uiW, uiH;
} R;

/* ---------- шейдеры ---------- */

static const char* SCENE_VS =
    "#version 300 es\n"
    "layout(location=0) in vec3 aPos;\n"
    "layout(location=1) in vec3 aNormal;\n"
    "layout(location=2) in mat4 aModel;\n"
    "layout(location=6) in vec4 aColor;\n"
    "uniform mat4 uViewProj, uLightVP;\n"
    "out vec3 vNormal, vLocal, vWorld; out vec4 vColor, vLight;\n"
    "void main(){\n"
    "  vec4 world = aModel * vec4(aPos,1.0);\n"
    "  vNormal = mat3(aModel) * (aNormal / vec3(dot(aModel[0].xyz,aModel[0].xyz),"
    "      dot(aModel[1].xyz,aModel[1].xyz), dot(aModel[2].xyz,aModel[2].xyz)));\n"
    "  vLocal = aPos; vWorld = world.xyz; vColor = aColor;\n"
    "  vLight = uLightVP * vec4(world.xyz + normalize(vNormal)*0.03, 1.0);\n"
    "  gl_Position = uViewProj * world;\n"
    "}\n";

static const char* SCENE_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "precision highp sampler2DShadow;\n"
    "in vec3 vNormal, vLocal, vWorld; in vec4 vColor, vLight;\n"
    "uniform sampler2DShadow uShadow; uniform vec3 uLightDir, uEye;\n"
    "out vec4 frag;\n"
    "float shadow(){\n"
    "  vec3 p = vLight.xyz / vLight.w * 0.5 + 0.5;\n"
    "  if(p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0||p.z>1.0) return 1.0;\n"
    "  float s = 0.0, t = 1.0/2048.0;\n"
    "  for(int i=0;i<4;i++){\n"
    "    vec2 o = vec2(float(i%2)-0.5, float(i/2)-0.5)*t*1.5;\n"
    "    s += texture(uShadow, vec3(p.xy+o, p.z-0.0015));\n"
    "  }\n"
    "  return s*0.25;\n"
    "}\n"
    "void main(){\n"
    "  vec3 n = normalize(vNormal); vec3 base = vColor.rgb; float kind = vColor.a;\n"
    "  if(kind < 0.5){\n" /* куб: тёмные рёбра, чтобы кубики различались */
    "    vec3 a = abs(vLocal);\n"
    "    float mid = a.x+a.y+a.z - max(a.x,max(a.y,a.z)) - min(a.x,min(a.y,a.z));\n"
    "    base *= 1.0 - 0.35*smoothstep(0.86, 0.96, mid);\n"
    "  } else if(kind < 1.5){\n" /* шар: полосы, чтобы видеть вращение */
    "    if(abs(vLocal.y) < 0.16 || abs(vLocal.x) < 0.07) base *= 0.62;\n"
    "  } else if(kind < 2.5){\n" /* пол: шахматная сетка */
    "    vec2 c = floor(vWorld.xz/2.0); float m = mod(c.x+c.y, 2.0);\n"
    "    base *= 0.86 + 0.24*m;\n"
    "  }\n"
    "  float sh = shadow();\n"
    "  float diff = max(dot(n,uLightDir),0.0)*sh;\n"
    "  float amb = 0.34 + 0.16*n.y;\n"
    "  vec3 h = normalize(uLightDir + normalize(uEye - vWorld));\n"
    "  float spec = kind > 0.5 && kind < 1.5 ? pow(max(dot(n,h),0.0), 40.0)*sh : 0.0;\n"
    "  vec3 col = base*(amb + 0.75*diff) + vec3(0.5)*spec;\n"
    "  float fog = smoothstep(45.0, 110.0, length(uEye - vWorld));\n"
    "  frag = vec4(mix(col, vec3(0.10,0.13,0.21), fog), 1.0);\n"
    "}\n";

static const char* DEPTH_VS =
    "#version 300 es\n"
    "layout(location=0) in vec3 aPos;\n"
    "layout(location=2) in mat4 aModel;\n"
    "uniform mat4 uViewProj;\n"
    "void main(){ gl_Position = uViewProj * aModel * vec4(aPos,1.0); }\n";

static const char* DEPTH_FS = "#version 300 es\nprecision mediump float;\nvoid main(){}\n";

static const char* SKY_VS =
    "#version 300 es\n"
    "out float vY;\n"
    "void main(){ vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2)*2.0-1.0;\n"
    "  vY = p.y*0.5+0.5; gl_Position = vec4(p,0.999,1.0); }\n";

static const char* SKY_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in float vY; uniform float uFlash; out vec4 frag;\n"
    "void main(){ vec3 c = mix(vec3(0.16,0.20,0.30), vec3(0.04,0.05,0.10), vY);\n"
    "  frag = vec4(mix(c, vec3(1.0,0.75,0.4), uFlash), 1.0); }\n";

static const char* UI_VS =
    "#version 300 es\n"
    "layout(location=0) in vec4 aPosUv;\n"
    "layout(location=1) in vec4 aColor;\n"
    "uniform vec2 uScreen; out vec2 vUv; out vec4 vColor;\n"
    "void main(){ vUv = aPosUv.zw; vColor = aColor;\n"
    "  gl_Position = vec4(aPosUv.x/uScreen.x*2.0-1.0, 1.0-aPosUv.y/uScreen.y*2.0, 0.0, 1.0); }\n";

static const char* UI_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec2 vUv; in vec4 vColor; uniform sampler2D uFont; out vec4 frag;\n"
    "void main(){ float a = vUv.x < 0.0 ? 1.0 : texture(uFont, vUv).r;\n"
    "  frag = vec4(vColor.rgb, vColor.a*a); }\n";

static GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        LOGE("шейдер: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint program(const char* vs, const char* fs) {
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        LOGE("ошибка линковки шейдера");
        return 0;
    }
    return p;
}

/* ---------- геометрия ---------- */

static void meshCreate(mesh* m, const float* verts, int nverts, const unsigned short* idx, int nidx) {
    m->indices = nidx;
    m->data = malloc(sizeof(instance) * MAX_INSTANCES);
    glGenVertexArrays(1, &m->vao);
    glBindVertexArray(m->vao);
    glGenBuffers(1, &m->vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(nverts * 6 * sizeof(float)), verts, GL_STATIC_DRAW);
    for (int a = 0; a < 2; ++a) {
        glEnableVertexAttribArray(a);
        glVertexAttribPointer(a, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                              (void*)(a * 3 * sizeof(float)));
    }
    glGenBuffers(1, &m->ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(nidx * sizeof(*idx)), idx, GL_STATIC_DRAW);
    glGenBuffers(1, &m->inst);
    glBindBuffer(GL_ARRAY_BUFFER, m->inst);
    for (int a = 0; a < 5; ++a) { /* 4 столбца матрицы + цвет */
        glEnableVertexAttribArray(2 + a);
        glVertexAttribPointer(2 + a, 4, GL_FLOAT, GL_FALSE, sizeof(instance),
                              (void*)(a * 4 * sizeof(float)));
        glVertexAttribDivisor(2 + a, 1);
    }
    glBindVertexArray(0);
}

static void buildCube(void) {
    float v[24 * 6];
    unsigned short idx[36];
    int nv = 0, ni = 0;
    for (int axis = 0; axis < 3; ++axis)
        for (int s = -1; s <= 1; s += 2) {
            int u = (axis + 1) % 3, w = (axis + 2) % 3, base = nv;
            static const int corner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
            for (int c = 0; c < 4; ++c, ++nv) {
                float* p = &v[nv * 6];
                memset(p, 0, 6 * sizeof(float));
                p[axis] = (float)s;
                p[u] = (float)corner[c][0];
                p[w] = (float)corner[c][1];
                p[3 + axis] = (float)s;
            }
            static const int front[6] = {0, 1, 2, 0, 2, 3}, back[6] = {0, 2, 1, 0, 3, 2};
            for (int k = 0; k < 6; ++k)
                idx[ni++] = (unsigned short)(base + (s > 0 ? front[k] : back[k]));
        }
    meshCreate(&R.cube, v, nv, idx, ni);
}

static void buildSphere(void) {
    enum { LAT = 14, LON = 22 };
    static float v[(LAT + 1) * (LON + 1) * 6];
    static unsigned short idx[LAT * LON * 6];
    int nv = 0, ni = 0;
    for (int a = 0; a <= LAT; ++a)
        for (int b = 0; b <= LON; ++b, ++nv) {
            float th = 3.14159265f * a / LAT, ph = 6.2831853f * b / LON;
            float n[3] = {sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph)};
            for (int k = 0; k < 3; ++k) v[nv * 6 + k] = v[nv * 6 + 3 + k] = n[k];
        }
    for (int a = 0; a < LAT; ++a)
        for (int b = 0; b < LON; ++b) {
            unsigned short p = (unsigned short)(a * (LON + 1) + b), q = (unsigned short)(p + LON + 1);
            idx[ni++] = p; idx[ni++] = p + 1; idx[ni++] = q;
            idx[ni++] = p + 1; idx[ni++] = q + 1; idx[ni++] = q;
        }
    meshCreate(&R.sphere, v, nv, idx, ni);
}

int r_init(void) {
    memset(&R, 0, sizeof(R));
    R.scene = program(SCENE_VS, SCENE_FS);
    R.depth = program(DEPTH_VS, DEPTH_FS);
    R.sky = program(SKY_VS, SKY_FS);
    R.ui = program(UI_VS, UI_FS);
    if (!R.scene || !R.depth || !R.sky || !R.ui) return 0;
    buildCube();
    buildSphere();

    glGenTextures(1, &R.shadowTex);
    glBindTexture(GL_TEXTURE_2D, R.shadowTex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, SHADOW_SIZE, SHADOW_SIZE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    GLint prev = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev);
    glGenFramebuffers(1, &R.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, R.shadowTex, 0);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    int complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prev);

    glGenTextures(1, &R.fontTex);
    glBindTexture(GL_TEXTURE_2D, R.fontTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FONT_W, FONT_H, 0, GL_RED, GL_UNSIGNED_BYTE, font_pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glGenVertexArrays(1, &R.skyVao);
    glGenVertexArrays(1, &R.uiVao);
    glBindVertexArray(R.uiVao);
    glGenBuffers(1, &R.uiVbo);
    glBindBuffer(GL_ARRAY_BUFFER, R.uiVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(ui_vert), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(ui_vert),
                          (void*)offsetof(ui_vert, c));
    glBindVertexArray(0);
    return complete;
}

void r_shutdown(void) {
    mesh* ms[2] = {&R.cube, &R.sphere};
    for (int i = 0; i < 2; ++i) {
        glDeleteBuffers(1, &ms[i]->vbo);
        glDeleteBuffers(1, &ms[i]->ibo);
        glDeleteBuffers(1, &ms[i]->inst);
        glDeleteVertexArrays(1, &ms[i]->vao);
        free(ms[i]->data);
    }
    glDeleteProgram(R.scene);
    glDeleteProgram(R.depth);
    glDeleteProgram(R.sky);
    glDeleteProgram(R.ui);
    glDeleteFramebuffers(1, &R.fbo);
    glDeleteTextures(1, &R.shadowTex);
    glDeleteTextures(1, &R.fontTex);
    glDeleteBuffers(1, &R.uiVbo);
    glDeleteVertexArrays(1, &R.uiVao);
    glDeleteVertexArrays(1, &R.skyVao);
    memset(&R, 0, sizeof(R));
}

/* ---------- матрицы ---------- */

static void mul(float* o, const float* a, const float* b) {
    float r[16];
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row)
            r[c * 4 + row] = a[row] * b[c * 4] + a[4 + row] * b[c * 4 + 1] +
                             a[8 + row] * b[c * 4 + 2] + a[12 + row] * b[c * 4 + 3];
    memcpy(o, r, sizeof(r));
}

static void normalize3(float* v) {
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-6f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}

static void cross3(float* o, const float* a, const float* b) {
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}

static void lookAt(float* m, const float* eye, const float* at) {
    float f[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]}, up[3] = {0, 1, 0}, s[3], u[3];
    normalize3(f);
    cross3(s, f, up);
    normalize3(s);
    cross3(u, s, f);
    memset(m, 0, 16 * sizeof(float));
    for (int i = 0; i < 3; ++i) {
        m[i * 4] = s[i];
        m[i * 4 + 1] = u[i];
        m[i * 4 + 2] = -f[i];
        m[12] -= s[i] * eye[i];
        m[13] -= u[i] * eye[i];
        m[14] += f[i] * eye[i];
    }
    m[15] = 1;
}

void r_camera_eye(const r_camera* c, float eye[3]) {
    eye[0] = c->target[0] + c->dist * cosf(c->pitch) * sinf(c->yaw);
    eye[1] = c->target[1] + c->dist * sinf(c->pitch);
    eye[2] = c->target[2] + c->dist * cosf(c->pitch) * cosf(c->yaw);
}

/* ---------- сцена ---------- */

static void setColor(float* c, unsigned rgb, float kind) {
    c[0] = ((rgb >> 16) & 255) / 255.0f;
    c[1] = ((rgb >> 8) & 255) / 255.0f;
    c[2] = (rgb & 255) / 255.0f;
    c[3] = kind;
}

static void push(mesh* ms, const float* pos, const float* q, const float* scale, unsigned rgb,
                 float kind) {
    if (ms->count >= MAX_INSTANCES) return;
    instance* in = &ms->data[ms->count++];
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float r[3][3] = {
        {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)},
        {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)},
        {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}};
    for (int c = 0; c < 3; ++c) {
        for (int k = 0; k < 3; ++k) in->m[c * 4 + k] = r[c][k] * scale[c];
        in->m[c * 4 + 3] = 0;
    }
    memcpy(&in->m[12], pos, 3 * sizeof(float));
    in->m[15] = 1;
    setColor(in->color, rgb, kind);
}

/* Отрезок между точками a и b — тонкий брусок. */
static void rod(const float* a, const float* b, float thick, unsigned rgb) {
    float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len < 1e-4f) return;
    float mid[3] = {(a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f};
    /* поворот оси Y к направлению d */
    float q[4] = {d[2] / len, 0, -d[0] / len, 1 + d[1] / len};
    if (q[3] < 1e-5f) { q[0] = 1; q[3] = 0; }
    float l = sqrtf(q[0] * q[0] + q[2] * q[2] + q[3] * q[3]);
    q[0] /= l; q[2] /= l; q[3] /= l;
    float s[3] = {thick, len * 0.5f, thick};
    push(&R.cube, mid, q, s, rgb, 3);
}

static void collect(phys_world* w) {
    R.cube.count = R.sphere.count = 0;
    for (int i = 0, n = phys_body_count(w); i < n; ++i) {
        phys_body_info b;
        phys_body_get(w, i, &b);
        if (b.flags & PHYS_HIDDEN) continue;
        if (b.shape == PHYS_SPHERE)
            push(&R.sphere, b.pos, b.rot, b.half, b.color, 1);
        else
            push(&R.cube, b.pos, b.rot, b.half, b.color, b.flags & PHYS_GROUND ? 2.0f : 0.0f);
    }
    for (int j = 0, n = phys_joint_count(w); j < n; ++j) {
        float a[3], b[3];
        int style = phys_joint_get(w, j, a, b);
        if (style == PHYS_JOINT_ROD) rod(a, b, 0.025f, 0xcbd5e1);
        if (style == PHYS_JOINT_CHAIN)
            for (int k = 0; k < 24; ++k) { /* звенья цепи */
                float p[3], q[3];
                for (int c = 0; c < 3; ++c) {
                    p[c] = a[c] + (b[c] - a[c]) * (k + 0.05f) / 24.0f;
                    q[c] = a[c] + (b[c] - a[c]) * (k + 0.8f) / 24.0f;
                }
                rod(p, q, k % 2 ? 0.06f : 0.1f, 0x94a3b8);
            }
    }
}

static void drawMesh(mesh* m) {
    if (!m->count) return;
    glBindVertexArray(m->vao);
    glDrawElementsInstanced(GL_TRIANGLES, m->indices, GL_UNSIGNED_SHORT, 0, m->count);
}

static void upload(mesh* m) {
    glBindBuffer(GL_ARRAY_BUFFER, m->inst);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m->count * sizeof(instance)), m->data,
                 GL_STREAM_DRAW);
}

void r_draw_world(phys_world* w, const r_camera* cam, int width, int height, float flash) {
    GLint screen = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &screen);
    collect(w);
    upload(&R.cube);
    upload(&R.sphere);

    float light[3] = {0.45f, 1.0f, 0.55f};
    normalize3(light);
    float extent = cam->dist * 0.75f;
    if (extent < 14) extent = 14;
    if (extent > 28) extent = 28;
    float leye[3] = {cam->target[0] + light[0] * 40, cam->target[1] + light[1] * 40,
                     cam->target[2] + light[2] * 40};
    float lview[16], lproj[16] = {0}, lvp[16];
    lookAt(lview, leye, cam->target);
    lproj[0] = lproj[5] = 1 / extent;
    lproj[10] = -2.0f / 79.0f;
    lproj[14] = -81.0f / 79.0f;
    lproj[15] = 1;
    mul(lvp, lproj, lview);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);

    /* проход 1: тени */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fbo);
    glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(R.depth);
    glUniformMatrix4fv(glGetUniformLocation(R.depth, "uViewProj"), 1, GL_FALSE, lvp);
    drawMesh(&R.cube);
    drawMesh(&R.sphere);

    /* проход 2: картинка */
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)screen);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glUseProgram(R.sky);
    glUniform1f(glGetUniformLocation(R.sky, "uFlash"), flash * 0.8f);
    glBindVertexArray(R.skyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);

    float eye[3], view[16], proj[16] = {0}, vp[16];
    r_camera_eye(cam, eye);
    lookAt(view, eye, cam->target);
    float f = 1.0f / tanf(R_FOV_Y * 0.5f), zn = 0.3f, zf = 200.0f;
    proj[0] = f * (float)height / (float)width;
    proj[5] = f;
    proj[10] = (zf + zn) / (zn - zf);
    proj[11] = -1;
    proj[14] = 2 * zf * zn / (zn - zf);
    mul(vp, proj, view);

    glUseProgram(R.scene);
    glUniformMatrix4fv(glGetUniformLocation(R.scene, "uViewProj"), 1, GL_FALSE, vp);
    glUniformMatrix4fv(glGetUniformLocation(R.scene, "uLightVP"), 1, GL_FALSE, lvp);
    glUniform3fv(glGetUniformLocation(R.scene, "uLightDir"), 1, light);
    glUniform3fv(glGetUniformLocation(R.scene, "uEye"), 1, eye);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, R.shadowTex);
    glUniform1i(glGetUniformLocation(R.scene, "uShadow"), 0);
    drawMesh(&R.cube);
    drawMesh(&R.sphere);
    glBindVertexArray(0);
}

/* ---------- интерфейс ---------- */

void r_ui_begin(int width, int height) {
    R.nverts = 0;
    R.uiW = width;
    R.uiH = height;
}

static void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                 unsigned rgb, float alpha) {
    if (R.nverts + 6 > MAX_UI_VERTS) return;
    unsigned char c[4] = {(rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255,
                          (unsigned char)(alpha * 255)};
    float p[6][4] = {{x, y, u0, v0},         {x + w, y, u1, v0},     {x + w, y + h, u1, v1},
                     {x, y, u0, v0},         {x + w, y + h, u1, v1}, {x, y + h, u0, v1}};
    for (int i = 0; i < 6; ++i) {
        ui_vert* v = &R.verts[R.nverts++];
        v->x = p[i][0]; v->y = p[i][1]; v->u = p[i][2]; v->v = p[i][3];
        memcpy(v->c, c, 4);
    }
}

void r_ui_rect(float x, float y, float w, float h, unsigned rgb, float alpha) {
    quad(x, y, w, h, -1, -1, -1, -1, rgb, alpha);
}

static unsigned utf8_next(const char** s) {
    const unsigned char* p = (const unsigned char*)*s;
    unsigned c = *p++;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (extra) c &= 0x3F >> extra;
    while (extra-- && (*p & 0xC0) == 0x80) c = (c << 6) | (*p++ & 0x3F);
    *s = (const char*)p;
    return c;
}

static const font_glyph* glyph(unsigned code) {
    for (int i = 0; i < FONT_GLYPHS; ++i)
        if (font_glyphs[i].code == code) return &font_glyphs[i];
    return &font_glyphs['?' - 32];
}

float r_ui_text_width(float size, const char* s) {
    float w = 0, k = size / FONT_LINE;
    while (*s) w += glyph(utf8_next(&s))->adv * k;
    return w;
}

void r_ui_text(float x, float y, float size, unsigned rgb, const char* s) {
    float k = size / FONT_LINE;
    while (*s) {
        const font_glyph* g = glyph(utf8_next(&s));
        quad(x - k, y, g->w * k, FONT_LINE * k, (float)g->x / FONT_W, (float)g->y / FONT_H,
             (float)(g->x + g->w) / FONT_W, (float)(g->y + FONT_LINE) / FONT_H, rgb, 1);
        x += g->adv * k;
    }
}

void r_ui_end(void) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(R.ui);
    glUniform2f(glGetUniformLocation(R.ui, "uScreen"), (float)R.uiW, (float)R.uiH);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, R.fontTex);
    glUniform1i(glGetUniformLocation(R.ui, "uFont"), 0);
    glBindVertexArray(R.uiVao);
    glBindBuffer(GL_ARRAY_BUFFER, R.uiVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(R.nverts * sizeof(ui_vert)), R.verts, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, R.nverts);
    glBindVertexArray(0);
}
