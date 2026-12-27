#pragma once
struct SceTouchReport { unsigned char id, force; short x, y; };
struct SceTouchData { unsigned long long timeStamp; unsigned status, reportNum; SceTouchReport report[8]; };
enum { SCE_TOUCH_PORT_FRONT = 0, SCE_TOUCH_PORT_BACK = 1, SCE_TOUCH_SAMPLING_STATE_STOP = 0, SCE_TOUCH_SAMPLING_STATE_START = 1 };
int sceTouchPeek(unsigned, SceTouchData*, unsigned);
inline int sceTouchSetSamplingState(unsigned, int) { return 0; }
