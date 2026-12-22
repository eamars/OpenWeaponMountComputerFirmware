/* The PC's stand-in for ESP-IDF's esp_heap_caps.h: one heap */
#pragma once
#include <stdlib.h>
#define MALLOC_CAP_SPIRAM       (1 << 10)
#define MALLOC_CAP_INTERNAL     (1 << 11)
#define MALLOC_CAP_8BIT         (1 << 2)
#define heap_caps_malloc(size, caps)        malloc(size)
#define heap_caps_calloc(n, size, caps)     calloc(n, size)
#define heap_caps_free(p)                   free(p)
