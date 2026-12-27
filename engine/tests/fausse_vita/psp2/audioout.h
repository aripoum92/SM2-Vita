#pragma once
enum { SCE_AUDIO_OUT_PORT_TYPE_MAIN = 0, SCE_AUDIO_OUT_MODE_STEREO = 1 };
int sceAudioOutOpenPort(int, int images, int taux, int mode);
int sceAudioOutOutput(int, const void*);
inline int sceAudioOutReleasePort(int) { return 0; }
