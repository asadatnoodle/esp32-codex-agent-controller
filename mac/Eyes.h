#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { float x, y, a, b, c, d, width, height; } Lens;
typedef struct { Lens left, right; unsigned color; float core, energy; } Gaze;
unsigned dialColor(unsigned index);
void *newEyes(void);
void freeEyes(void *eyes);
Gaze look(void *eyes, unsigned phase, unsigned time, int motion, int miniature, int waiting);
#ifdef __cplusplus
}
#endif
