#ifndef OWMC_LINK_JSON_H_
#define OWMC_LINK_JSON_H_

// Reading and writing the link's JSON in place, for owmc_link's own files: one line, no allocation. A value is a part of
// the line; a key that is not known is never looked at, so a newer device can say more to an older one.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char * at;
    size_t len;                     // 0: there is none
} oj_t;

bool oj_whole(const char * text, size_t len);                   // one JSON value and nothing after it
oj_t oj_get(oj_t object, const char * key);
oj_t oj_item(oj_t array, int index);
bool oj_is(oj_t value, char first);                             // '{', '[', '"' or 'n' (null)
bool oj_number(oj_t value, double * out);
bool oj_uint(oj_t value, uint32_t * out);
bool oj_string(oj_t value, char * out, size_t size);            // cut to size at a letter's edge

typedef struct {
    char * at;
    size_t size, len;
    bool full;
} ow_t;
void ow_text(ow_t * w, const char * format, ...);
void ow_string(ow_t * w, const char * text);                    // quoted

#endif  // OWMC_LINK_JSON_H_
