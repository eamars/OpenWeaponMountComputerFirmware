#include <string.h>

#include "owmc_link.h"
#include "owmc_link_json.h"

static const char * const kinds[] = {"", "rifle", "station", "timer", "sensor"};
static const struct {
    ol_thing_t thing;
    const char * name;
} things[] = {{OL_STAGE, "stage"}, {OL_CARD, "card"}, {OL_COUNTDOWN, "countdown"}, {OL_HEADING, "heading"},
              {OL_RUN, "run"}, {OL_SHOOTER, "shooter"}};
#define THINGS (sizeof(things) / sizeof(things[0]))
#define KINDS (sizeof(kinds) / sizeof(kinds[0]))


static uint32_t thing_named(oj_t value) {
    char name[16];
    if (oj_string(value, name, sizeof(name))) {
        for (size_t i = 0; i < THINGS; i++) {
            if (strcmp(name, things[i].name) == 0) {
                return things[i].thing;
            }
        }
    }
    return 0;                       // a newer device's: skipped
}


static uint32_t things_in(oj_t list) {
    uint32_t set = 0;
    oj_t one;
    for (int i = 0; (one = oj_item(list, i)).len > 0; i++) {
        set |= thing_named(one);
    }
    return set;
}


static void write_things(ow_t * w, uint32_t set) {
    ow_text(w, "[");
    const char * comma = "";
    for (size_t i = 0; i < THINGS; i++) {
        if (set & things[i].thing) {
            ow_text(w, "%s\"%s\"", comma, things[i].name);
            comma = ",";
        }
    }
    ow_text(w, "]");
}


void ol_open(ol_session_t * s, const ol_end_t * end, void * ctx) {
    memset(s, 0, offsetof(ol_session_t, in));
    s->end = end;
    s->ctx = ctx;
    s->hello_due = true;            // the first line each way, on every connection
}


void ol_encrypted(ol_session_t * s) {
    s->encrypted = true;
    s->want_due = s->end->wants != 0;
}


void ol_changed(ol_session_t * s, ol_thing_t thing) {
    s->due |= s->wanted & thing;
}


int ol_ask(ol_session_t * s, const char * what) {
    if (s->ask.id != 0 || strlen(what) >= sizeof(s->ask.what)) {
        return 0;
    }
    strcpy(s->ask.what, what);
    s->ask.id = ++s->last_id;
    return s->ask.id;
}


void ol_answer(ol_session_t * s, int id, const char * why) {
    if (s->answers == (int) (sizeof(s->answer) / sizeof(s->answer[0]))) {
        return;                     // the asker follows what the owner tells
    }
    s->answer[s->answers].id = id;
    s->answer[s->answers].why[0] = '\0';
    if (why != NULL) {
        strncat(s->answer[s->answers].why, why, sizeof(s->answer[0].why) - 1);
    }
    s->answers++;
}


static bool put(ol_session_t * s, ow_t * w) {
    ow_text(w, "\n");
    return !w->full && s->end->send(s->ctx, w->at, w->len);
}


// One message, the first that is due. False when there is none, or no room for it now
static bool pump_one(ol_session_t * s) {
    const ol_end_t * e = s->end;
    ow_t w = {.at = s->out, .size = sizeof(s->out)};
    const unsigned long now = e->now();
    if (s->hello_due) {
        ow_text(&w, "{\"hello\":{\"link\":%d,\"kind\":\"%s\",\"number\":%lu,\"version\":", OL_LINK_NUMBER, kinds[e->kind],
                (unsigned long) e->number);
        ow_string(&w, e->version);
        ow_text(&w, ",\"tells\":");
        write_things(&w, e->tells);
        ow_text(&w, ",\"now\":%lu}}", now);
        return put(s, &w) ? !(s->hello_due = false) : false;
    }
    if (!s->met || !s->same) {
        return false;               // the other's hello first; with another link's number, nothing more
    }
    if (s->answers > 0) {
        if (s->answer[0].why[0] == '\0') {
            ow_text(&w, "{\"ok\":%d}", s->answer[0].id);
        }
        else {
            ow_text(&w, "{\"no\":%d,\"why\":", s->answer[0].id);
            ow_string(&w, s->answer[0].why);
            ow_text(&w, "}");
        }
        if (!put(s, &w)) {
            return false;
        }
        s->answers--;
        memmove(&s->answer[0], &s->answer[1], (size_t) s->answers * sizeof(s->answer[0]));
        return true;
    }
    if (s->ask.id != 0 && (s->encrypted || strcmp(s->ask.what, "link") == 0)) {
        ow_text(&w, "{\"ask\":\"%s\",\"id\":%d,\"now\":%lu}", s->ask.what, s->ask.id, now);
        if (!put(s, &w)) {
            return false;
        }
        s->ask.id = 0;
        return true;
    }
    if (!s->encrypted) {
        return false;
    }
    if (s->want_due) {
        ow_text(&w, "{\"want\":");
        write_things(&w, e->wants);
        ow_text(&w, "}");
        return put(s, &w) ? !(s->want_due = false) : false;
    }
    for (size_t i = 0; i < THINGS; i++) {
        if (!(s->due & things[i].thing)) {
            continue;
        }
        ow_text(&w, "{\"tell\":\"%s\",\"now\":%lu,\"is\":", things[i].name, now);
        const size_t n = e->thing(s->ctx, things[i].thing, w.at + w.len, w.size - w.len - 3);
        if (n == 0) {
            s->due &= ~(uint32_t) things[i].thing;      // too long to tell: the one before stands
            return true;
        }
        w.len += n;
        ow_text(&w, "}");
        if (!put(s, &w)) {
            return false;           // told as it is then, not as it is now
        }
        s->due &= ~(uint32_t) things[i].thing;
        return true;
    }
    return false;
}


void ol_pump(ol_session_t * s) {
    while (pump_one(s)) {
    }
}


static void take_hello(ol_session_t * s, oj_t hello) {
    ol_hello_t o = {0};
    double link = 0;
    char kind[12] = "";
    oj_number(oj_get(hello, "link"), &link);
    oj_string(oj_get(hello, "kind"), kind, sizeof(kind));
    for (size_t i = 1; i < KINDS; i++) {
        o.kind = strcmp(kind, kinds[i]) == 0 ? (ol_kind_t) i : o.kind;
    }
    o.link = (int) link;
    oj_uint(oj_get(hello, "number"), &o.number);
    oj_string(oj_get(hello, "version"), o.version, sizeof(o.version));
    o.tells = things_in(oj_get(hello, "tells"));
    s->met = true;
    s->same = o.link == OL_LINK_NUMBER;
    s->end->met(s->ctx, &o);
}


static void take_line(ol_session_t * s, const char * line, size_t len) {
    const ol_end_t * e = s->end;
    const oj_t m = {line, len};
    oj_t v;
    if (!oj_whole(line, len) || !oj_is(m, '{')) {
        return;                     // not a message: dropped, the connection stays
    }
    if ((v = oj_get(m, "hello")).len > 0) {
        take_hello(s, v);
        return;
    }
    if (!s->met || !s->same) {
        return;
    }
    double id = 0;
    char word[24] = "";
    uint32_t now = 0;
    oj_uint(oj_get(m, "now"), &now);
    if ((v = oj_get(m, "ask")).len > 0) {
        if (!oj_number(oj_get(m, "id"), &id) || !oj_string(v, word, sizeof(word))) {
            return;
        }
        const ol_ask_t what = strcmp(word, "link") == 0 ? OL_ASK_LINK : strcmp(word, "forget") == 0 ? OL_ASK_FORGET : OL_ASK_OTHER;
        if (!s->encrypted && what != OL_ASK_LINK) {
            ol_answer(s, (int) id, "not linked");
        }
        else {
            e->asked(s->ctx, what, word, (int) id, now);
        }
        return;
    }
    if ((v = oj_get(m, "ok")).len > 0 || (v = oj_get(m, "no")).len > 0) {
        const bool no = oj_get(m, "no").len > 0;
        if (oj_number(v, &id)) {
            oj_string(oj_get(m, "why"), word, sizeof(word));
            e->answered(s->ctx, (int) id, no ? word : NULL);
        }
        return;
    }
    if (!s->encrypted) {
        return;                     // before the bond nothing else is said, or listened to
    }
    if ((v = oj_get(m, "want")).len > 0) {
        s->wanted = things_in(v) & e->tells;
        s->due = s->wanted;         // each at once, as it is now
    }
    else if ((v = oj_get(m, "tell")).len > 0) {
        const uint32_t thing = thing_named(v) & e->wants;
        const oj_t is = oj_get(m, "is");
        if (thing != 0 && is.len > 0) {
            e->told(s->ctx, (ol_thing_t) thing, is.at, oj_is(is, 'n') ? 0 : is.len, now);
        }
    }
}


void ol_take(ol_session_t * s, const uint8_t * data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        const char c = (char) data[i];
        if (c == '\n') {
            if (!s->in_skip && s->in_len > 0) {
                s->in[s->in_len] = '\0';
                take_line(s, s->in, s->in_len);
            }
            s->in_len = 0;
            s->in_skip = false;
        }
        else if (s->in_len >= OL_LINE_MAX - 1) {
            s->in_skip = true;      // longer than a message may be: dropped to its newline
        }
        else if (!s->in_skip) {
            s->in[s->in_len++] = c;
        }
    }
}
