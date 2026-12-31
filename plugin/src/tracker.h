#pragma once
#include <stdint.h>
#define PATH_LEN 0x106
enum { EV_NONE, EV_NOW, EV_SCROBBLE };
typedef struct { uint16_t path[PATH_LEN]; uint32_t dur, pos; } Sample;
typedef struct {
    Sample cur; int active, now_sent, done;
    uint32_t listened; uint64_t moved_ms; int64_t started;
} Tracker;
/* now_ms: reloj monotono. wall: hora de la consola en segundos. */
int tracker_step(Tracker *t, const Sample *s, uint64_t now_ms, int64_t wall);
