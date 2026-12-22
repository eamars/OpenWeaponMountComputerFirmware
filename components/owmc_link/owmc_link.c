#include "owmc_link.h"

#include <math.h>
#include <string.h>

#include "owmc_link_json.h"

// 6f776d63-000N-4c69-6e6b-f849f583cca2, the low byte first
#define UUID(n) {0xa2, 0xcc, 0x83, 0xf5, 0x49, 0xf8, 0x6b, 0x6e, 0x69, 0x4c, (n), 0x00, 0x63, 0x6d, 0x77, 0x6f}
const uint8_t ol_uuid_service[16] = UUID(0);
const uint8_t ol_uuid_in[16] = UUID(1);
const uint8_t ol_uuid_out[16] = UUID(2);


void ol_advert_write(const ol_advert_t * advert, uint8_t out[OL_ADVERT_SIZE]) {
    memcpy(out, ol_uuid_service, 16);
    out[16] = advert->link;
    out[17] = (uint8_t) advert->kind;
    for (int i = 0; i < 4; i++) {
        out[18 + i] = (uint8_t) (advert->number >> (8 * i));
    }
}


bool ol_advert_read(const uint8_t * data, size_t len, ol_advert_t * advert) {
    if (len < OL_ADVERT_SIZE || memcmp(data, ol_uuid_service, 16) != 0) {
        return false;
    }
    advert->link = data[16];
    advert->kind = (ol_kind_t) data[17];
    advert->number = data[18] | (uint32_t) data[19] << 8 | (uint32_t) data[20] << 16 | (uint32_t) data[21] << 24;
    return true;
}


uint32_t ol_moment(uint32_t at, uint32_t now, uint32_t arrived) {
    const int32_t before = (int32_t) (now - at);
    return arrived - (uint32_t) (before > 0 ? before : 0);      // a moment later than now is taken as now
}


// A hold to 0.01 mil. One too small for it is given as 0.01 on its side: which way the wind blows is kept, and 0.00 is
// no wind at all
static void write_hold(ow_t * w, const char * name, float mil) {
    if (mil != 0.0f && fabsf(mil) < 0.01f) {
        mil = copysignf(0.01f, mil);
    }
    ow_text(w, ",\"%s\":%.2f", name, (double) mil);
}


size_t ol_stage_write(const ol_stage_t * stage, char * out, size_t size) {
    ow_t w = {.at = out, .size = size};
    ow_text(&w, "{\"rev\":%lu", (unsigned long) stage->rev);
    if (stage->match[0] != '\0') {
        ow_text(&w, ",\"match\":");
        ow_string(&w, stage->match);
    }
    if (stage->number >= 0) {
        ow_text(&w, ",\"number\":%d", stage->number);
    }
    if (stage->name[0] != '\0') {
        ow_text(&w, ",\"name\":");
        ow_string(&w, stage->name);
    }
    if (stage->time_s >= 0) {
        ow_text(&w, ",\"time_s\":%d", stage->time_s);
    }
    ow_text(&w, ",\"rows\":[");
    for (int i = 0; i < stage->n_rows; i++) {
        const ol_row_t * r = &stage->rows[i];
        ow_text(&w, "%s{\"range_m\":%.1f", i > 0 ? "," : "", (double) r->range_m);
        write_hold(&w, "up_mil", r->up_mil);
        write_hold(&w, "right_mil", r->right_mil);
        if (r->has_gust) {
            write_hold(&w, "gust_right_mil", r->gust_right_mil);
        }
        ow_text(&w, "}");
    }
    ow_text(&w, "]}");
    return w.full ? 0 : w.len;
}


static bool read_float(oj_t object, const char * key, float * out) {
    double v;
    if (!oj_number(oj_get(object, key), &v) || !isfinite(v)) {
        return false;
    }
    *out = (float) v;
    return true;
}


static int read_int(oj_t object, const char * key, int otherwise) {
    double v;
    return oj_number(oj_get(object, key), &v) && fabs(v) < 1e6 ? (int) v : otherwise;
}


bool ol_stage_read(const char * is, size_t len, ol_stage_t * stage) {
    const oj_t o = {is, len};
    memset(stage, 0, sizeof(*stage));
    if (!oj_is(o, '{') || !oj_uint(oj_get(o, "rev"), &stage->rev) || !oj_is(oj_get(o, "rows"), '[')) {
        return false;
    }
    oj_string(oj_get(o, "match"), stage->match, sizeof(stage->match));
    oj_string(oj_get(o, "name"), stage->name, sizeof(stage->name));
    stage->number = read_int(o, "number", -1);
    stage->time_s = read_int(o, "time_s", -1);
    const oj_t rows = oj_get(o, "rows");
    oj_t row;
    // A row without its range or a hold, or one more than the largest card has: not a stage to shoot from, no part of it
    for (int i = 0; (row = oj_item(rows, i)).len > 0; i++) {
        if (i == OL_ROWS_MAX) {
            return false;
        }
        ol_row_t * r = &stage->rows[i];
        if (!read_float(row, "range_m", &r->range_m) || !read_float(row, "up_mil", &r->up_mil) ||
            !read_float(row, "right_mil", &r->right_mil)) {
            return false;
        }
        r->has_gust = read_float(row, "gust_right_mil", &r->gust_right_mil);
        stage->n_rows = i + 1;
    }
    return true;
}


size_t ol_card_write(const ol_card_t * card, char * out, size_t size) {
    ow_t w = {.at = out, .size = size};
    ow_text(&w, "{\"rows\":%d,\"names\":\"%s\"", card->rows, card->letters ? "letters" : "numbers");
    if (card->has_stage) {
        ow_text(&w, ",\"stage\":{\"from\":%lu,\"rev\":%lu}", (unsigned long) card->from, (unsigned long) card->rev);
    }
    ow_text(&w, "}");
    return w.full ? 0 : w.len;
}


bool ol_card_read(const char * is, size_t len, ol_card_t * card) {
    const oj_t o = {is, len};
    memset(card, 0, sizeof(*card));
    char names[12];
    card->rows = read_int(o, "rows", 0);
    if (card->rows <= 0 || !oj_string(oj_get(o, "names"), names, sizeof(names))) {
        return false;
    }
    card->letters = strcmp(names, "numbers") != 0;
    const oj_t stage = oj_get(o, "stage");
    card->has_stage = oj_uint(oj_get(stage, "from"), &card->from) && oj_uint(oj_get(stage, "rev"), &card->rev);
    return true;
}
