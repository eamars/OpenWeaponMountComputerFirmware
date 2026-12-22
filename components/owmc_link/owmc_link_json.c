#include "owmc_link_json.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEPTH_MAX 8                 // the link's own go four deep


static const char * space(const char * p, const char * end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
        p++;
    }
    return p;
}


static const char * past_string(const char * p, const char * end) {
    for (p++; p < end; p++) {
        if (*p == '\\') {
            p++;
        }
        else if (*p == '"') {
            return p + 1;
        }
        else if ((unsigned char) *p < 0x20) {
            return NULL;
        }
    }
    return NULL;
}


// Past one value; NULL when it is not one
static const char * past(const char * p, const char * end, int depth) {
    if (p >= end || depth > DEPTH_MAX) {
        return NULL;
    }
    if (*p == '"') {
        return past_string(p, end);
    }
    if (*p == '{' || *p == '[') {
        const char close = *p == '{' ? '}' : ']';
        p = space(p + 1, end);
        if (p < end && *p == close) {
            return p + 1;
        }
        while (p < end) {
            if (close == '}') {
                p = *p == '"' ? past_string(p, end) : NULL;
                p = p != NULL ? space(p, end) : NULL;
                if (p == NULL || p >= end || *p != ':') {
                    return NULL;
                }
                p = space(p + 1, end);
            }
            p = past(p, end, depth + 1);
            if (p == NULL) {
                return NULL;
            }
            p = space(p, end);
            if (p < end && *p == close) {
                return p + 1;
            }
            if (p >= end || *p != ',') {
                return NULL;
            }
            p = space(p + 1, end);
        }
        return NULL;
    }
    static const char * const words[] = {"true", "false", "null"};
    for (int i = 0; i < 3; i++) {
        const size_t n = strlen(words[i]);
        if ((size_t) (end - p) >= n && memcmp(p, words[i], n) == 0) {
            return p + n;
        }
    }
    const char * from = p;
    bool digit = false;
    for (; p < end && strchr("+-.eE0123456789", *p) != NULL && *p != '\0'; p++) {
        digit |= *p >= '0' && *p <= '9';
    }
    return digit && *from != '+' ? p : NULL;
}


bool oj_whole(const char * text, size_t len) {
    const char * end = text + len;
    const char * p = past(space(text, end), end, 0);
    return p != NULL && space(p, end) == end;
}


oj_t oj_get(oj_t object, const char * key) {
    const oj_t none = {0};
    const char * end = object.at + object.len;
    if (!oj_is(object, '{')) {
        return none;
    }
    const size_t key_len = strlen(key);
    const char * p = space(object.at + 1, end);
    while (p < end && *p == '"') {
        const char * name = p + 1;
        p = past_string(p, end);
        const bool it = (size_t) (p - 1 - name) == key_len && memcmp(name, key, key_len) == 0;
        p = space(space(p, end) + 1, end);      // the colon
        const char * value = p;
        p = past(p, end, 0);
        if (it) {
            return (oj_t) {value, (size_t) (p - value)};
        }
        p = space(p, end);
        p = p < end && *p == ',' ? space(p + 1, end) : end;
    }
    return none;
}


oj_t oj_item(oj_t array, int index) {
    const oj_t none = {0};
    const char * end = array.at + array.len;
    if (!oj_is(array, '[')) {
        return none;
    }
    const char * p = space(array.at + 1, end);
    while (p < end && *p != ']') {
        const char * value = p;
        p = past(p, end, 0);
        if (index-- == 0) {
            return (oj_t) {value, (size_t) (p - value)};
        }
        p = space(p, end);
        p = p < end && *p == ',' ? space(p + 1, end) : end;
    }
    return none;
}


bool oj_is(oj_t value, char first) {
    return value.len > 0 && value.at[0] == first;
}


bool oj_number(oj_t value, double * out) {
    char text[32];
    if (value.len == 0 || value.len >= sizeof(text) || strchr("-0123456789", value.at[0]) == NULL) {
        return false;
    }
    memcpy(text, value.at, value.len);
    text[value.len] = '\0';
    *out = strtod(text, NULL);
    return true;
}


bool oj_uint(oj_t value, uint32_t * out) {
    double v;
    if (!oj_number(value, &v) || v < 0 || v > UINT32_MAX) {
        return false;
    }
    *out = (uint32_t) v;
    return true;
}


static int hex4(const char * p, const char * end) {
    int v = 0;
    for (int i = 0; i < 4; i++, p++) {
        const char c = p < end ? *p : ' ';
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) {
            return -1;
        }
        v = v * 16 + d;
    }
    return v;
}


static int utf8(uint32_t c, char out[4]) {
    if (c < 0x80) {
        out[0] = (char) c;
        return 1;
    }
    const int n = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for (int i = n - 1; i > 0; i--, c >>= 6) {
        out[i] = (char) (0x80 | (c & 0x3F));
    }
    out[0] = (char) ((0xF00 >> n) | c);
    return n;
}


bool oj_string(oj_t value, char * out, size_t size) {
    if (!oj_is(value, '"') || size == 0) {
        return false;
    }
    const char * p = value.at + 1, * end = value.at + value.len - 1;
    size_t n = 0;
    while (p < end) {
        char letter[4];
        int len = 1;
        if (*p != '\\') {
            const unsigned char c = (unsigned char) *p;
            len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
            len = len > end - p ? (int) (end - p) : len;
            memcpy(letter, p, (size_t) len);
            p += len;
        }
        else {
            const char c = p[1];
            p += 2;
            if (c == 'u') {
                int v = hex4(p, end);
                p += 4;
                if (v < 0) {
                    return false;
                }
                uint32_t code = (uint32_t) v;
                if (v >= 0xD800 && v < 0xDC00 && p + 6 <= end && p[0] == '\\' && p[1] == 'u') {
                    const int low = hex4(p + 2, end);
                    if (low >= 0xDC00 && low < 0xE000) {
                        code = 0x10000 + (((uint32_t) v - 0xD800) << 10) + ((uint32_t) low - 0xDC00);
                        p += 6;
                    }
                }
                len = utf8(code == 0 ? '?' : code, letter);
            }
            else {
                static const char from[] = "nrtbf", to[] = "\n\r\t\b\f";
                const char * at = c != '\0' ? strchr(from, c) : NULL;
                letter[0] = at != NULL ? to[at - from] : c;
            }
        }
        if (n + (size_t) len >= size) {
            break;
        }
        memcpy(out + n, letter, (size_t) len);
        n += (size_t) len;
    }
    out[n] = '\0';
    return true;
}


void ow_text(ow_t * w, const char * format, ...) {
    if (w->full) {
        return;
    }
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(w->at + w->len, w->size - w->len, format, args);
    va_end(args);
    if (n < 0 || (size_t) n >= w->size - w->len) {
        w->full = true;
        return;
    }
    w->len += (size_t) n;
}


void ow_string(ow_t * w, const char * text) {
    ow_text(w, "\"");
    for (; *text != '\0'; text++) {
        const unsigned char c = (unsigned char) *text;
        ow_text(w, c == '"' || c == '\\' ? "\\%c" : c < 0x20 ? "\\u%04x" : "%c", c);
    }
    ow_text(w, "\"");
}
