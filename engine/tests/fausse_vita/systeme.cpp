// Scénario rejoué sur le vrai main.cpp. Chaque ligne : première image, dernière image, touches, manches, fichier image.
#include "vitaGL.h"
#include <GL/osmesa.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

static std::vector<unsigned char> tampon;
static int L, H;
static std::atomic<int> image_no{0};
struct Pas { int a, b; unsigned t; int lx, ly, rx, ry; const char* photo; };
static const unsigned X = SCE_CTRL_CROSS, R1 = SCE_CTRL_RTRIGGER, L1 = SCE_CTRL_LTRIGGER, BAS = SCE_CTRL_DOWN, ST = SCE_CTRL_START;
static const Pas SCENARIO[] = {
    {0, 39, 0, 128, 128, 128, 128, "legal"},
    {40, 40, X, 128, 128, 128, 128, nullptr},
    {41, 41, 0, 128, 128, 128, 128, nullptr},
    {42, 61, 0, 128, 128, 128, 128, "titre"},
    {62, 62, ST, 128, 128, 128, 128, nullptr},
    {63, 63, 0, 128, 128, 128, 128, nullptr},
    {64, 73, 0, 128, 128, 128, 128, "principal"},
    {74, 74, X, 128, 128, 128, 128, nullptr},
    {75, 75, 0, 128, 128, 128, 128, nullptr},
    {76, 79, 0, 128, 128, 128, 128, "nom"},
    {80, 80, ST, 128, 128, 128, 128, nullptr},
    {81, 86, 0, 128, 128, 128, 128, "balancement"},
    {87, 87, X, 128, 128, 128, 128, nullptr},
    {88, 235, 0, 128, 128, 128, 128, "depart"},
    {236, 276, L1, 128, 0, 128, 128, "sprint"},
    {277, 298, L1 | X, 128, 0, 128, 128, nullptr},
    {299, 311, 0, 128, 0, 128, 128, "saut"},
    {312, 406, R1, 128, 0, 128, 128, "toile"},
    {407, 596, R1, 128, 0, 128, 128, "toile2"},
    {597, 716, SCE_CTRL_CIRCLE, 255, 0, 128, 128, "mur"},
    {717, 836, SCE_CTRL_CIRCLE, 128, 0, 128, 128, "grimpe"},
    {837, 837, ST, 128, 128, 128, 128, nullptr},
    {838, 838, 0, 128, 128, 128, 128, nullptr},
    {839, 846, 0, 128, 128, 128, 128, "menu"},
    {847, 847, BAS, 128, 128, 128, 128, nullptr},
    {848, 848, 0, 128, 128, 128, 128, nullptr},
    {849, 849, BAS, 128, 128, 128, 128, nullptr},
    {850, 850, 0, 128, 128, 128, 128, nullptr},
    {851, 851, BAS, 128, 128, 128, 128, nullptr},
    {852, 852, 0, 128, 128, 128, 128, nullptr},
    {853, 853, BAS, 128, 128, 128, 128, nullptr},
    {854, 854, 0, 128, 128, 128, 128, nullptr},
    {855, 855, BAS, 128, 128, 128, 128, nullptr},
    {856, 856, 0, 128, 128, 128, 128, nullptr},
    {857, 857, X, 128, 128, 128, 128, nullptr},
    {858, 858, 0, 128, 128, 128, 128, nullptr},
    {859, 859, X, 128, 128, 128, 128, nullptr},
    {860, 860, 0, 128, 128, 128, 128, nullptr},
    {861, 866, 0, 128, 128, 128, 128, "sauvegarde"},
    {867, 867, X, 128, 128, 128, 128, nullptr},
    {868, 868, 0, 128, 128, 128, 128, nullptr},
    {869, 869, BAS, 128, 128, 128, 128, nullptr},
    {870, 870, 0, 128, 128, 128, 128, nullptr},
    {871, 871, X, 128, 128, 128, 128, nullptr},
    {872, 872, 0, 128, 128, 128, 128, nullptr},
    {873, 1012, 0, 128, 128, 128, 128, "carte"},
    {1013, 1013, SCE_CTRL_CIRCLE, 128, 128, 128, 128, nullptr},
    {1014, 1014, 0, 128, 128, 128, 128, nullptr},
    {1015, 1015, BAS, 128, 128, 128, 128, nullptr},
    {1016, 1016, 0, 128, 128, 128, 128, nullptr},
    {1017, 1017, BAS, 128, 128, 128, 128, nullptr},
    {1018, 1018, 0, 128, 128, 128, 128, nullptr},
    {1019, 1019, BAS, 128, 128, 128, 128, nullptr},
    {1020, 1020, 0, 128, 128, 128, 128, nullptr},
    {1021, 1021, BAS, 128, 128, 128, 128, nullptr},
    {1022, 1022, 0, 128, 128, 128, 128, nullptr},
    {1023, 1023, BAS, 128, 128, 128, 128, nullptr},
    {1024, 1024, 0, 128, 128, 128, 128, nullptr},
    {1025, 1025, BAS, 128, 128, 128, 128, nullptr},
    {1026, 1026, 0, 128, 128, 128, 128, nullptr},
    {1027, 1027, BAS, 128, 128, 128, 128, nullptr},
    {1028, 1028, 0, 128, 128, 128, 128, nullptr},
    {1029, 1029, X, 128, 128, 128, 128, nullptr},
    {1030, 1030, 0, 128, 128, 128, 128, nullptr},
    {1031, 1157, 0, 128, 128, 128, 128, nullptr},
    {1158, 1162, SCE_CTRL_SQUARE, 128, 128, 128, 128, nullptr},
    {1163, 1192, 0, 128, 128, 128, 128, nullptr},
    {1193, 1197, SCE_CTRL_TRIANGLE, 128, 128, 128, 128, nullptr},
    {1198, 1232, 0, 128, 128, 128, 128, nullptr},
    {1233, 1236, SCE_CTRL_CIRCLE, 128, 128, 128, 128, nullptr},
    {1237, 1237, 0, 128, 128, 128, 128, "sommet"},
    {1238, 1297, 0, 128, 0, 128, 128, "plongeon"},
    {1298, 1298, ST, 128, 128, 128, 128, nullptr},
    {1299, 1299, 0, 128, 128, 128, 128, nullptr},
    {1300, 1300, BAS, 128, 128, 128, 128, nullptr},
    {1301, 1301, 0, 128, 128, 128, 128, nullptr},
    {1302, 1302, BAS, 128, 128, 128, 128, nullptr},
    {1303, 1303, 0, 128, 128, 128, 128, nullptr},
    {1304, 1304, BAS, 128, 128, 128, 128, nullptr},
    {1305, 1305, 0, 128, 128, 128, 128, nullptr},
    {1306, 1306, BAS, 128, 128, 128, 128, nullptr},
    {1307, 1307, 0, 128, 128, 128, 128, nullptr},
    {1308, 1308, BAS, 128, 128, 128, 128, nullptr},
    {1309, 1309, 0, 128, 128, 128, 128, nullptr},
    {1310, 1310, BAS, 128, 128, 128, 128, nullptr},
    {1311, 1311, 0, 128, 128, 128, 128, nullptr},
    {1312, 1312, BAS, 128, 128, 128, 128, nullptr},
    {1313, 1313, 0, 128, 128, 128, 128, nullptr},
    {1314, 1463, X, 128, 0, 160, 128, "visite"},
    {1464, 1464, ST, 128, 128, 128, 128, nullptr},
    {1465, 1465, 0, 128, 128, 128, 128, nullptr},
    {1466, 1466, BAS, 128, 128, 128, 128, nullptr},
    {1467, 1467, 0, 128, 128, 128, 128, nullptr},
    {1468, 1468, BAS, 128, 128, 128, 128, nullptr},
    {1469, 1469, 0, 128, 128, 128, 128, nullptr},
    {1470, 1470, BAS, 128, 128, 128, 128, nullptr},
    {1471, 1471, 0, 128, 128, 128, 128, nullptr},
    {1472, 1472, BAS, 128, 128, 128, 128, nullptr},
    {1473, 1473, 0, 128, 128, 128, 128, nullptr},
    {1474, 1474, BAS, 128, 128, 128, 128, nullptr},
    {1475, 1475, 0, 128, 128, 128, 128, nullptr},
    {1476, 1476, BAS, 128, 128, 128, 128, nullptr},
    {1477, 1477, 0, 128, 128, 128, 128, nullptr},
    {1478, 1478, BAS, 128, 128, 128, 128, nullptr},
    {1479, 1479, 0, 128, 128, 128, 128, nullptr},
    {1480, 1480, BAS, 128, 128, 128, 128, nullptr},
    {1481, 1481, 0, 128, 128, 128, 128, nullptr},
    {1482, 1482, BAS, 128, 128, 128, 128, nullptr},
    {1483, 1483, 0, 128, 128, 128, 128, nullptr},
    {1484, 1484, X, 128, 128, 128, 128, nullptr},
    {1485, 1485, 0, 128, 128, 128, 128, nullptr},
    {1486, 1486, X, 128, 128, 128, 128, nullptr},
    {1487, 1487, 0, 128, 128, 128, 128, nullptr},
    {1488, 1488, X, 128, 128, 128, 128, nullptr},
    {1489, 1489, 0, 128, 128, 128, 128, nullptr},
    {1490, 1490, SCE_CTRL_CIRCLE, 128, 128, 128, 128, nullptr},
    {1491, 1689, 0, 128, 128, 128, 128, "nuit"},
    {1690, 1690, ST, 128, 128, 128, 128, nullptr},
    {1691, 1691, 0, 128, 128, 128, 128, nullptr},
    {1692, 1692, BAS, 128, 128, 128, 128, nullptr},
    {1693, 1693, 0, 128, 128, 128, 128, nullptr},
    {1694, 1694, BAS, 128, 128, 128, 128, nullptr},
    {1695, 1695, 0, 128, 128, 128, 128, nullptr},
    {1696, 1696, BAS, 128, 128, 128, 128, nullptr},
    {1697, 1697, 0, 128, 128, 128, 128, nullptr},
    {1698, 1698, BAS, 128, 128, 128, 128, nullptr},
    {1699, 1699, 0, 128, 128, 128, 128, nullptr},
    {1700, 1700, BAS, 128, 128, 128, 128, nullptr},
    {1701, 1701, 0, 128, 128, 128, 128, nullptr},
    {1702, 1702, BAS, 128, 128, 128, 128, nullptr},
    {1703, 1703, 0, 128, 128, 128, 128, nullptr},
    {1704, 1704, BAS, 128, 128, 128, 128, nullptr},
    {1705, 1705, 0, 128, 128, 128, 128, nullptr},
    {1706, 1706, BAS, 128, 128, 128, 128, nullptr},
    {1707, 1707, 0, 128, 128, 128, 128, nullptr},
    {1708, 1708, BAS, 128, 128, 128, 128, nullptr},
    {1709, 1709, 0, 128, 128, 128, 128, nullptr},
    {1710, 1710, BAS, 128, 128, 128, 128, nullptr},
    {1711, 1711, 0, 128, 128, 128, 128, nullptr},
    {1712, 1712, X, 128, 128, 128, 128, nullptr},
    {1713, 1713, 0, 128, 128, 128, 128, nullptr},
    {1714, 1714, SCE_CTRL_LEFT, 128, 128, 128, 128, nullptr},
    {1715, 1715, 0, 128, 128, 128, 128, nullptr},
    {1716, 1716, X, 128, 128, 128, 128, nullptr},
    {1717, 1735, 0, 128, 128, 128, 128, "retour"},
    {1736, 1736, ST, 128, 128, 128, 128, nullptr},
    {1737, 1737, 0, 128, 128, 128, 128, nullptr},
    {1738, 1738, SCE_CTRL_UP, 128, 128, 128, 128, nullptr},
    {1739, 1739, 0, 128, 128, 128, 128, nullptr},
    {1740, 1740, X, 128, 128, 128, 128, nullptr},
    {1741, 1741, 0, 128, 128, 128, 128, nullptr},
    {1742, 1746, X, 128, 128, 128, 128, nullptr},
};

void hors_limite(const char* quoi, long combien) {
    std::fprintf(stderr, "LIMITE DE LA CONSOLE DEPASSEE : %s, %ld\n", quoi, combien);
    if (FILE* f = std::fopen("journal.txt", "a")) { std::fprintf(f, "ERREUR : limite de la console depassee, %s %ld\n", quoi, combien); std::fclose(f); }
}

// SCENARIO=fichier : un autre scénario, une ligne par étape : « première dernière touches lx ly photo » ; touches parmi XCSTRLUDGE (Croix, Carré, Start, Triangle, R, L, haut, bas, gauche, rond).
static const std::vector<Pas>& etapes() {
    static std::vector<Pas> l;
    if (!l.empty()) return l;
    const char* nom = std::getenv("SCENARIO");
    FILE* f = nom ? std::fopen(nom, "r") : nullptr;
    if (!f) { l.assign(std::begin(SCENARIO), std::end(SCENARIO)); return l; }
    char t[32], photo[64];
    for (Pas p{}; std::fscanf(f, "%d %d %31s %d %d %63s", &p.a, &p.b, t, &p.lx, &p.ly, photo) == 6;) {
        static const struct { char c; unsigned b; } T[] = {{'Z', SCE_CTRL_SELECT}, {'1', 1u << 30}, {'2', 1u << 31}, {'X', SCE_CTRL_CROSS}, {'C', SCE_CTRL_SQUARE}, {'S', SCE_CTRL_START}, {'T', SCE_CTRL_TRIANGLE}, {'R', SCE_CTRL_RTRIGGER}, {'L', SCE_CTRL_LTRIGGER},
            {'U', SCE_CTRL_UP}, {'D', SCE_CTRL_DOWN}, {'G', SCE_CTRL_LEFT}, {'E', SCE_CTRL_CIRCLE}};
        p.t = 0; p.rx = p.ry = 128;
        for (const char* c = t; *c; c++) for (const auto& x : T) if (x.c == *c) p.t |= x.b;
        p.photo = photo[0] == '-' ? nullptr : strdup(photo);
        l.push_back(p);
    }
    std::fclose(f);
    return l;
}

GLboolean vglInitWithCustomThreshold(int, int l, int h, int, int, int, int, int) {
    L = l; H = h;
    tampon.resize(size_t(l) * h * 4);
    int att[] = {OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_PROFILE, OSMESA_COMPAT_PROFILE, 0};
    return OSMesaMakeCurrent(OSMesaCreateContextAttribs(att, nullptr), tampon.data(), GL_UNSIGNED_BYTE, l, h);
}
bool suite_voulue = true;                   // un banc peut n'en garder que certaines
void vglSwapBuffers(GLboolean) {
    glFinish();
    if (GLenum e = glGetError()) { std::printf("erreur OpenGL 0x%X à l'image %d\n", e, image_no.load()); std::exit(1); }
    for (const Pas& p : etapes())
        if (p.photo && p.b == image_no) {
            FILE* f = std::fopen((std::string("photo_") + p.photo + ".ppm").c_str(), "wb");
            std::fprintf(f, "P6 %d %d 255\n", L, H);
            for (int y = H - 1; y >= 0; y--) for (int x = 0; x < L; x++) std::fwrite(&tampon[(size_t(y) * L + x) * 4], 1, 3, f);
            std::fclose(f);
        }
    image_no++;
    // SUITE=n : une photo toutes les n images, les autres à peine dessinées, pour jouer une mission entière.
    static const int suite = std::getenv("SUITE") ? std::atoi(std::getenv("SUITE")) : 0;
    if (suite > 0) {
        const int n = image_no;
        if (n > suite && (n - 1) % suite == 0 && suite_voulue) {
            char nom[32];
            std::snprintf(nom, sizeof nom, "suite_%06d.ppm", n - 1);
            if (FILE* f = std::fopen(nom, "wb")) {
                static const int R = std::getenv("GRAND") ? 1 : 3;            // GRAND : photos en taille réelle
                std::fprintf(f, "P6 %d %d 255\n", L / R, H / R);
                for (int y = H / R - 1; y >= 0; y--) for (int x = 0; x < L / R; x++) std::fwrite(&tampon[(size_t(y) * size_t(R) * L + size_t(x) * size_t(R)) * 4], 1, 3, f);
                std::fclose(f);
            }
        }
        if (n % suite) { glEnable(GL_SCISSOR_TEST); glScissor(0, 0, 1, 1); } else glDisable(GL_SCISSOR_TEST);
    }
}
// « 1 » et « 2 » dans un scénario : un doigt posé à gauche ou à droite du pavé arrière.
int sceTouchPeek(unsigned, SceTouchData* d, unsigned) {
    *d = {};
    for (const Pas& p : etapes()) if (image_no >= p.a && image_no <= p.b && p.t >> 30) d->report[d->reportNum++] = {7, 1, short(p.t >> 31 ? 1500 : 400), 500};
    return 1;
}
unsigned pilote_touches = 0;                    // celles du héros automatique
int pilote_x = -1, pilote_y = -1;
int sceCtrlPeekBufferPositive(int, SceCtrlData* m, int) {
    *m = {0, 128, 128, 128, 128};
    for (const Pas& p : etapes())
        if (image_no >= p.a && image_no <= p.b) *m = {p.t, (unsigned char)p.lx, (unsigned char)p.ly, (unsigned char)p.rx, (unsigned char)p.ry};
    m->buttons |= pilote_touches;
    if (pilote_x >= 0) { m->lx = (unsigned char)pilote_x; m->ly = (unsigned char)pilote_y; }
    if (std::getenv("SCENARIO") && image_no > etapes().back().b) { std::puts("scenario fini"); std::_Exit(0); }
    if (!std::getenv("SCENARIO") && image_no > 1807) { std::puts("le programme ne s'arrête pas"); std::fflush(stdout); std::_Exit(1); }
    return 1;
}
// Horloge fixe : 30 images par seconde, pour un résultat identique à chaque essai.
unsigned long long sceKernelGetProcessTimeWide() { static std::atomic<unsigned long long> petit{0}; return image_no.load() * 33333ull + (petit += 7); }
int sceKernelExitProcess(int c) { std::printf("sortie %d après %d images\n", c, image_no.load()); return 0; }
static std::vector<int (*)(SceSize, void*)> entrees;
static std::thread fils[8];
int sceKernelCreateThread(const char*, int (*f)(SceSize, void*), int, unsigned, unsigned, int, const void*) { entrees.push_back(f); return int(entrees.size()) - 1; }
int sceKernelStartThread(int id, SceSize n, void* a) {
    std::vector<char>* c = new std::vector<char>((char*)a, (char*)a + n);      // la console copie aussi l'argument
    fils[id] = std::thread([n, c, f = entrees[size_t(id)]] { f(n, c->data()); delete c; });
    return 0;
}
int sceKernelWaitThreadEnd(int id, int*, unsigned*) { fils[id].join(); return 0; }
int sceKernelGetThreadId() { static std::atomic<int> n{100}; thread_local const int moi = n++; return moi; }
int sceKernelDelayThread(unsigned us) { std::this_thread::sleep_for(std::chrono::microseconds(us / 10)); return 0; }

// Sortie son : au rythme de l'horloge fixe (1 600 échantillons par image), enregistrée dans son.wav.
static FILE* wav;
static int par_envoi;
static uint32_t envoyes = 0;
int sceAudioOutOpenPort(int, int images, int taux, int mode) {
    if (images % 64 || taux != 48000 || mode != SCE_AUDIO_OUT_MODE_STEREO || !(wav = std::fopen("son.wav", "wb"))) return -1;
    par_envoi = images;
    const uint32_t h[11] = {0x46464952, 0x7FFFFFFF, 0x45564157, 0x20746D66, 16, 0x00020001, 48000, 192000, 0x00100004, 0x61746164, 0x7FFFFFFF};
    std::fwrite(h, 4, 11, wav);
    return 0;
}
int sceAudioOutOutput(int, const void* t) {
    if (!t) { std::fclose(wav); return 0; }
    for (int i = 0; i < 100 && envoyes > uint32_t(image_no.load()) * 1600; i++) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::fwrite(t, 4, size_t(par_envoi), wav);
    envoyes += uint32_t(par_envoi);
    return 0;
}

// Sémaphores : un compteur, un verrou.
#include <condition_variable>
#include <mutex>
namespace { struct Sema { std::mutex m; std::condition_variable c; int n = 0; }; std::vector<Sema*> semas; }
int sceKernelCreateSema(const char*, unsigned, int n, int, const void*) { semas.push_back(new Sema); semas.back()->n = n; return int(semas.size()) - 1; }
int sceKernelSignalSema(int id, int n) { Sema& s = *semas[size_t(id)]; { std::lock_guard<std::mutex> g(s.m); s.n += n; } s.c.notify_one(); return 0; }
int sceKernelWaitSema(int id, int n, unsigned*) { Sema& s = *semas[size_t(id)]; std::unique_lock<std::mutex> g(s.m); s.c.wait(g, [&] { return s.n >= n; }); s.n -= n; return 0; }
