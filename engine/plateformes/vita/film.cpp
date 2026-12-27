// D'après l'exemple video_playback de vitaGL pour l'enchaînement sceAvPlayer -> texture. PAS ENCORE ESSAYÉ SUR UNE CONSOLE.
#include "film.hpp"
#include <cstdio>

#if defined(__vita__) && !defined(SM2_SANS_FILMS)
#include "../commun/gl.hpp"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <psp2/audioout.h>
#include <psp2/avplayer.h>
#include <psp2/ctrl.h>
#include <psp2/gxm.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>

namespace sm2 {

namespace {
constexpr int TAMPONS = 5;                     // images de suite gardées par le lecteur : 3 au moins avec deux tampons d'écran
constexpr int SON = 1024;                      // échantillons par bloc AAC
constexpr unsigned BLOC = 1024 * 1024;         // la mémoire d'un seul tenant se prend par mégaoctet
constexpr double ATTENTE_DEBUT = 9;            // secondes laissées au lecteur pour la première image

struct Lecture {
    SceAvPlayerHandle lecteur = 0;
    std::atomic<bool> fin{false}, refus{false};
    // Blocs prêtés au lecteur ; il les demande depuis ses propres fils.
    struct Bloc { void *image, *brut; SceUID uid; unsigned taille; } blocs[24] = {};
    std::atomic_flag verrou = ATOMIC_FLAG_INIT;
    unsigned pris = 0, plus_haut = 0;
    int nombre = 0, empruntes = 0, erreur = 0;
};
struct Garde {
    std::atomic_flag& v;
    explicit Garde(std::atomic_flag& f) : v(f) { while (v.test_and_set(std::memory_order_acquire)) sceKernelDelayThread(100); }
    ~Garde() { v.clear(std::memory_order_release); }
};

void* prendre(void*, uint32_t alignement, uint32_t taille) { return memalign(alignement, taille); }
void rendre(void*, void* p) { std::free(p); }

// Les images décodées doivent être d'un seul tenant en mémoire physique et vues par la puce graphique. vitaGL prend d'ordinaire
// toute cette mémoire au lancement : si la console n'en a plus, on en emprunte à vitaGL.
void* prendre_image(void* arg, uint32_t alignement, uint32_t taille) {
    Lecture& l = *static_cast<Lecture*>(arg);
    taille = (taille + BLOC - 1) & ~(BLOC - 1);
    Garde g(l.verrou);
    Lecture::Bloc* b = nullptr;
    for (Lecture::Bloc& x : l.blocs) if (!x.image) { b = &x; break; }
    if (b) {
        b->uid = sceKernelAllocMemBlock("film", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, taille, nullptr);
        if (b->uid >= 0 && (sceKernelGetMemBlockBase(b->uid, &b->image) < 0 || sceGxmMapMemory(b->image, taille, SCE_GXM_MEMORY_ATTRIB_RW) < 0)) {
            sceKernelFreeMemBlock(b->uid);
            b->uid = -1; b->image = nullptr;
        }
        if (b->uid < 0) {
            l.erreur = b->uid;
            l.empruntes++;
            if (alignement < 4096) alignement = 4096;
            b->brut = vglAlloc(taille + alignement, VGL_MEM_PHYCONT);
            if (b->brut) b->image = reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(b->brut) + alignement - 1) / alignement * alignement);
        }
    }
    if (!b || !b->image) { l.refus = true; return nullptr; }
    b->taille = taille;
    l.nombre++;
    l.pris += taille;
    if (l.pris > l.plus_haut) l.plus_haut = l.pris;
    return b->image;
}

void rendre_image(void* arg, void* p) {
    if (!p) return;
    Lecture& l = *static_cast<Lecture*>(arg);
    Garde g(l.verrou);
    for (Lecture::Bloc& b : l.blocs) if (b.image == p) {
        if (b.uid >= 0) { sceGxmUnmapMemory(p); sceKernelFreeMemBlock(b.uid); }
        else vglFree(b.brut);
        l.pris -= b.taille;
        b = Lecture::Bloc();
        return;
    }
}

int fil_son_film(SceSize, void* arg) {
    Lecture& l = **static_cast<Lecture**>(arg);
    int port = -1, taux = 0, voies = 0;
    while (!l.fin.load(std::memory_order_acquire)) {
        SceAvPlayerFrameInfo f;
        std::memset(&f, 0, sizeof f);
        if (!sceAvPlayerIsActive(l.lecteur) || !sceAvPlayerGetAudioData(l.lecteur, &f)) { sceKernelDelayThread(1000); continue; }
        const int t = int(f.details.audio.sampleRate), v = f.details.audio.channelCount == 1 ? 1 : 2;
        if (port < 0 || t != taux || v != voies) {
            if (port >= 0) sceAudioOutReleasePort(port);
            port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, SON, t, v == 1 ? SCE_AUDIO_OUT_MODE_MONO : SCE_AUDIO_OUT_MODE_STEREO);
            taux = t; voies = v;
        }
        if (port >= 0) sceAudioOutOutput(port, f.pData);
        else sceKernelDelayThread(SceUInt(SON * 1000000LL / (t > 0 ? t : 48000)));      // sans sortie, le film garde son allure
    }
    if (port >= 0) { sceAudioOutOutput(port, nullptr); sceAudioOutReleasePort(port); }
    return sceKernelExitThread(0);
}

double maintenant() { return double(sceKernelGetProcessTimeWide()) / 1e6; }
}  // namespace

bool jouer_film(const std::string& dossier, const std::string& nom, bool passable, FilmInfos* infos) {
    FilmInfos bilan;
    std::string chemin = nom;
    for (char& c : chemin) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    chemin = dossier + chemin + ".mp4";
    auto rater = [&](const char* etape, int erreur) { bilan.etape = etape; bilan.erreur = erreur; if (infos) *infos = bilan; return false; };
    if (FILE* f = std::fopen(chemin.c_str(), "rb")) std::fclose(f);
    else return rater("fichier absent", 0);
    const bool charge = sceSysmoduleIsLoaded(SCE_SYSMODULE_AVPLAYER) == SCE_SYSMODULE_LOADED;
    if (!charge) if (const int e = sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER); e < 0) return rater("module", e);

    Lecture l;
    SceAvPlayerInitData d;
    std::memset(&d, 0, sizeof d);
    d.memoryReplacement.objectPointer = &l;
    d.memoryReplacement.allocate = prendre;
    d.memoryReplacement.deallocate = rendre;
    d.memoryReplacement.allocateTexture = prendre_image;
    d.memoryReplacement.deallocateTexture = rendre_image;
    d.basePriority = 0xA0;
    d.numOutputVideoFrameBuffers = TAMPONS;
    d.autoStart = SCE_TRUE;
    l.lecteur = sceAvPlayerInit(&d);
    // La poignée peut être une adresse, donc un entier négatif : seuls 0 et les codes 0x806Axxxx sont des refus.
    if (!l.lecteur || (unsigned(l.lecteur) >> 16) == 0x806A) return rater("lecteur", l.lecteur);
    if (const int e = sceAvPlayerAddSource(l.lecteur, chemin.c_str()); e < 0) { sceAvPlayerClose(l.lecteur); return rater("ouverture", e); }

    // Une texture par image gardée : son contenu est celui du lecteur, sans copie.
    GLuint textures[TAMPONS];
    SceGxmTexture* gxm[TAMPONS];
    glGenTextures(TAMPONS, textures);
    for (int i = 0; i < TAMPONS; i++) {
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gxm[i] = vglGetGxmTexture(GL_TEXTURE_2D);
    }
    SceGxmTexture depart[TAMPONS];             // remises telles quelles avant d'être effacées
    for (int i = 0; i < TAMPONS; i++) depart[i] = *gxm[i];

    Lecture* pl = &l;
    const SceUID fil = sceKernelCreateThread("son du film", fil_son_film, 0x10000100 - 20, 32 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
    if (fil >= 0) sceKernelStartThread(fil, sizeof pl, &pl);

    constexpr float L = 960, H = 544;
    const float places[12] = {0, 0, 0, L, 0, 0, 0, H, 0, L, H, 0}, coins[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    const double debut = maintenant();
    unsigned avant = 0xFFFFFFFF;               // un bouton déjà tenu ne passe pas le film
    int k = -1;
    while (true) {
        SceCtrlData m;
        std::memset(&m, 0, sizeof m);
        sceCtrlPeekBufferPositive(0, &m, 1);
        const unsigned appuis = m.buttons & ~avant;
        avant = m.buttons;
        if (passable && appuis & (SCE_CTRL_CROSS | SCE_CTRL_START)) { bilan.etape = "passe"; break; }
        const bool actif = sceAvPlayerIsActive(l.lecteur);
        if (!actif && k >= 0) { bilan.etape = "fini"; break; }
        if (k < 0 && l.refus) { bilan.etape = "memoire"; break; }
        if (k < 0 && maintenant() - debut > ATTENTE_DEBUT) { bilan.etape = "aucune image"; break; }
        SceAvPlayerFrameInfo f;
        std::memset(&f, 0, sizeof f);
        if (actif && sceAvPlayerGetVideoData(l.lecteur, &f) && f.pData) {
            k = (k + 1) % TAMPONS;
            sceGxmTextureInitLinear(gxm[k], f.pData, SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1, f.details.video.width, f.details.video.height, 0);
            sceGxmTextureSetMinFilter(gxm[k], SCE_GXM_TEXTURE_FILTER_LINEAR);
            sceGxmTextureSetMagFilter(gxm[k], SCE_GXM_TEXTURE_FILTER_LINEAR);
            if (!bilan.images++) bilan.attente = maintenant() - debut;
        }
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (k >= 0) {
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            glOrtho(0, L, H, 0, -1, 1);
            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();
            glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, textures[k]);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
            glEnableClientState(GL_VERTEX_ARRAY);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisableClientState(GL_COLOR_ARRAY);
            glVertexPointer(3, GL_FLOAT, 0, places);
            glTexCoordPointer(2, GL_FLOAT, 0, coins);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        vglSwapBuffers(GL_FALSE);
    }

    // Dans l'ordre : le son d'abord, puis la puce graphique, puis le lecteur, qui reprend ses images.
    l.fin.store(true, std::memory_order_release);
    if (fil >= 0) { sceKernelWaitThreadEnd(fil, nullptr, nullptr); sceKernelDeleteThread(fil); }
    glFinish();
    for (int i = 0; i < TAMPONS; i++) *gxm[i] = depart[i];
    glDeleteTextures(TAMPONS, textures);
    sceAvPlayerStop(l.lecteur);
    sceAvPlayerClose(l.lecteur);
    if (!charge) sceSysmoduleUnloadModule(SCE_SYSMODULE_AVPLAYER);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);       // l'état laissé par Rendu::preparer (couleurs doublées)
    glEnableClientState(GL_COLOR_ARRAY);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
    bilan.memoire = l.plus_haut;
    bilan.blocs = l.nombre; bilan.empruntes = l.empruntes; bilan.refus = l.erreur;
    if (infos) *infos = bilan;
    return bilan.images > 0;
}

}  // namespace sm2

#else

namespace sm2 {
// Sur PC : rien à montrer, mais le reste du programme peut être essayé.
bool jouer_film(const std::string& dossier, const std::string& nom, bool, FilmInfos* infos) {
    (void)dossier; (void)nom;
    if (infos) { *infos = FilmInfos(); infos->etape = "pas de lecteur"; }
    return false;
}
}  // namespace sm2
#endif
