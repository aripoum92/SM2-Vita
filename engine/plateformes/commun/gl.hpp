// OpenGL à fonctions fixes : le même code sur la Vita (vitaGL), sur le Mac et en rendu hors écran.
#pragma once
#ifdef __vita__
#include <vitaGL.h>
#elif defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#endif

// Un dessin sans indices ne doit pas dépasser 0xC000 points sur la Vita : au-delà, vitaGL lit après la fin de sa table d'indices
// (dessin faux, voire arrêt du jeu). Les longs dessins partent donc en morceaux entiers de triangles.
inline void tracer_triangles(int premier, int nombre) {
    constexpr int PAR_DESSIN = 0xC000 / 3 * 3;
    for (; nombre > 0; premier += PAR_DESSIN, nombre -= PAR_DESSIN) glDrawArrays(GL_TRIANGLES, premier, nombre < PAR_DESSIN ? nombre : PAR_DESSIN);
}
