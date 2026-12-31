#pragma once
#include <stdint.h>
#define TAG_MAX 256
typedef struct { char title[TAG_MAX], artist[TAG_MAX], album[TAG_MAX]; int track; } Tags;
/* Lee `len` bytes en `off`; devuelve los leidos (0 si nada). */
typedef uint32_t (*tag_read_fn)(void *ctx, uint32_t off, void *buf, uint32_t len);
/* 1 si hay al menos titulo y artista. */
int tags_read(tag_read_fn rd, void *ctx, uint32_t size, Tags *out);
int utf16_utf8(const uint8_t *s, uint32_t bytes, int big, char *out, int max);
