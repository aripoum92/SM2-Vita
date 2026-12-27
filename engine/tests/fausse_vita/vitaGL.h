// Fausse Vita : remplace vitaGL et le système par OSMesa, pour exécuter le vrai main.cpp sur PC.
#pragma once
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <cstddef>
enum { SCE_GXM_MULTISAMPLE_NONE, SCE_GXM_MULTISAMPLE_2X, SCE_GXM_MULTISAMPLE_4X };
enum vglMemType { VGL_MEM_VRAM, VGL_MEM_RAM };
GLboolean vglInitWithCustomThreshold(int, int l, int h, int, int, int, int, int);
// Les limites de la console : un dessin sans indices de plus de 0xC000 points y lit hors de sa table d'indices.
void hors_limite(const char* quoi, long combien);
inline void dessiner_borne(GLenum m, GLint a, GLsizei n) { if (n > 0xC000) hors_limite("glDrawArrays", n); glDrawArrays(m, a, n); }
#define glDrawArrays dessiner_borne
void vglSwapBuffers(GLboolean);
inline void vglUseTripleBuffering(GLboolean) {}
inline void vglWaitVblankStart(GLboolean) {}
inline unsigned eglSwapInterval(void*, int) { return 1; }
inline size_t vglMemFree(vglMemType) { return 0; }
