/*
 * The link's shared part (components/owmc_link) held to what link.md says, on a PC. Two ends, a station and a rifle, talk
 * through a pipe that cuts their lines anywhere, runs out of room and drops; and every example line of link.md (on stdin,
 * from link_check.py) must read, whole, cut short at every byte, and with a byte changed. Exit 0: all of it held.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "owmc_link.h"
#include "owmc_link_json.h"

static int failed, held;
#define HOLD(what, is) ((is) ? (void)held++ : (void)(failed++, printf("FAILED, line %d: %s\n", __LINE__, what)))

typedef struct side {
    ol_session_t s;
    ol_end_t end;
    struct side *other;
    char pipe[20000];           /* what it sent and the other has not read */
    size_t in_pipe, room;
    ol_stage_t stage;           /* the station's as sent; the rifle's as last told */
    ol_card_t card;
    bool has_stage, has_card, asked_link, was_told_null;
    int met, told, answered_id, ask_id;
    char why[24], heard_link;
    uint32_t clock;
} side_t;

static uint32_t s_ms;
static uint32_t now(void) { return s_ms += 3; }

static bool send_line(void *ctx, const char *line, size_t len) {
    side_t *me = ctx;
    if (me->in_pipe + len > me->room) {
        return false;
    }
    memcpy(me->pipe + me->in_pipe, line, len);
    me->in_pipe += len;
    return true;
}

static size_t thing(void *ctx, ol_thing_t what, char *out, size_t size) {
    side_t *me = ctx;
    if (what == OL_STAGE && me->has_stage) {
        return ol_stage_write(&me->stage, out, size);
    }
    if (what == OL_CARD) {
        return ol_card_write(&me->card, out, size);
    }
    memcpy(out, "null", 4);
    return 4;
}

static void met(void *ctx, const ol_hello_t *o) {
    side_t *me = ctx;
    me->met++;
    me->heard_link = (char)o->link;
}

static void told(void *ctx, ol_thing_t what, const char *is, size_t len, uint32_t at) {
    side_t *me = ctx;
    me->told++;
    me->clock = at;
    me->was_told_null = len == 0;
    if (len && what == OL_STAGE) {
        me->has_stage = ol_stage_read(is, len, &me->stage);
    } else if (len && what == OL_CARD) {
        me->has_card = ol_card_read(is, len, &me->card);
    }
}

static void asked(void *ctx, ol_ask_t what, const char *name, int id, uint32_t at) {
    side_t *me = ctx;
    (void)at;
    (void)name;
    me->asked_link = what == OL_ASK_LINK;
    me->ask_id = id;
    if (what != OL_ASK_LINK) {
        ol_answer(&me->s, id, what == OL_ASK_FORGET ? NULL : "unknown");
    }
}

static void answered(void *ctx, int id, const char *why) {
    side_t *me = ctx;
    me->answered_id = id;
    strcpy(me->why, why ? why : "");
}

static side_t A, B;             /* the station, the rifle */

static void hear(side_t *me, const char *text) {
    ol_take(&me->s, (const uint8_t *)text, strlen(text));
}

static void side(side_t *me, side_t *other, ol_kind_t kind, uint32_t number, uint32_t tells, uint32_t wants) {
    memset(me, 0, sizeof *me);
    me->other = other;
    me->room = sizeof me->pipe;
    me->end = (ol_end_t){.kind = kind, .number = number, .version = "1.7.0", .tells = tells, .wants = wants, .now = now,
                         .send = send_line, .thing = thing, .met = met, .told = told, .asked = asked, .answered = answered};
}

static void connect_(bool bonded) {
    A.in_pipe = B.in_pipe = 0;
    ol_open(&A.s, &A.end, &A);
    ol_open(&B.s, &B.end, &B);
    if (bonded) {
        ol_encrypted(&A.s);
        ol_encrypted(&B.s);
    }
}

static void carry(side_t *from) {
    char data[sizeof from->pipe];
    size_t n = from->in_pipe, at = 0;
    memcpy(data, from->pipe, n);
    from->in_pipe = 0;
    while (at < n) {            /* packets of any size, a line cut anywhere */
        size_t cut = 1 + (size_t)rand() % 240;
        cut = cut > n - at ? n - at : cut;
        ol_take(&from->other->s, (const uint8_t *)data + at, cut);
        at += cut;
    }
}

static void talk(void) {
    for (int i = 0; i < 12; i++) {
        ol_pump(&A.s);
        ol_pump(&B.s);
        carry(&A);
        carry(&B);
    }
}

static ol_stage_t a_stage(uint32_t rev, int rows) {
    ol_stage_t s = {.rev = rev, .match = "PRS Rimfire, \"round\" two \xe2\x80\xa2", .name = "Port holes", .number = 4, .time_s = 120, .n_rows = rows};
    for (int i = 0; i < rows; i++) {
        s.rows[i] = (ol_row_t){.range_m = 50.5f + 97 * i, .up_mil = 1.31f * i, .right_mil = i % 2 ? -0.004f : 0.62f, .gust_right_mil = 0.94f, .has_gust = i % 3 != 0};
    }
    return s;
}

static void conversation(void) {
    side(&A, &B, OL_STATION, 7654321, OL_STAGE | OL_SHOOTER, OL_CARD);
    side(&B, &A, OL_RIFLE, 1234567, OL_CARD | OL_COUNTDOWN | OL_HEADING, OL_STAGE);
    B.card = (ol_card_t){.rows = 12, .letters = true};
    A.stage = a_stage(212, 15);
    A.has_stage = true;

    /* strangers: hello, and nothing else but a request to link */
    connect_(false);
    ol_changed(&A.s, OL_STAGE);
    talk();
    HOLD("both say hello once", A.met == 1 && B.met == 1);
    HOLD("nothing is told before the bond", A.told == 0 && B.told == 0);
    hear(&B, "{\"ask\":\"countdown.start\",\"id\":9,\"now\":5}\n");
    talk();
    HOLD("any other request: not linked", A.answered_id == 9 && strcmp(A.why, "not linked") == 0);
    const char *t = "{\"tell\":\"stage\",\"now\":1,\"is\":{\"rev\":1,\"rows\":[]}}\n";
    hear(&B, t);
    HOLD("a stranger's tell is not taken", B.told == 0);
    int id = ol_ask(&A.s, "link");
    talk();
    HOLD("the rifle is asked", B.asked_link && B.ask_id == id);
    HOLD("no answer before its person gives one", A.answered_id == 9);
    ol_answer(&B.s, B.ask_id, "refused");
    talk();
    HOLD("not now", A.answered_id == id && strcmp(A.why, "refused") == 0);
    id = ol_ask(&A.s, "link");
    talk();
    ol_answer(&B.s, B.ask_id, NULL);
    talk();
    HOLD("linked", A.answered_id == id && A.why[0] == 0);
    ol_encrypted(&A.s);
    ol_encrypted(&B.s);
    talk();
    HOLD("with the bond, each is told what it wants", B.has_stage && A.has_card && B.stage.rev == 212);

    /* the stage as it was sent */
    HOLD("every row", B.stage.n_rows == 15 && B.stage.number == 4 && B.stage.time_s == 120);
    HOLD("its names", strcmp(B.stage.match, A.stage.match) == 0 && strcmp(B.stage.name, "Port holes") == 0);
    for (int i = 0; i < 15; i++) {
        const ol_row_t *a = &A.stage.rows[i], *b = &B.stage.rows[i];
        float up = a->up_mil - b->up_mil, right = a->right_mil - b->right_mil, range = a->range_m - b->range_m;
        HOLD("a row's holds to 0.01", up < 0.0051f && up > -0.0051f && right < 0.0101f && right > -0.0101f && range < 0.06f && range > -0.06f);
        HOLD("a gust only where there is one", a->has_gust == b->has_gust);
    }
    HOLD("a hold too small keeps its side", B.stage.rows[1].right_mil < 0);
    HOLD("and none stays none", B.stage.rows[0].up_mil == 0);

    /* Pull, and the station knows */
    B.card = (ol_card_t){.rows = 12, .letters = true, .has_stage = true, .from = 7654321, .rev = 212};
    ol_changed(&B.s, OL_CARD);
    talk();
    HOLD("on the rifle", A.card.has_stage && A.card.from == 7654321 && A.card.rev == 212);

    /* sent while the link is down: told at the next connection */
    A.stage = a_stage(213, 3);
    connect_(true);
    talk();
    HOLD("a new connection tells it whole again", B.stage.rev == 213 && B.stage.n_rows == 3 && A.card.rev == 212);

    /* dropped in the middle of a line, a hundred times, anywhere */
    for (int k = 0; k < 100; k++) {
        A.stage = a_stage(300 + (uint32_t)k, 1 + k % 15);
        connect_(true);
        for (int i = 0; i < 4; i++) {
            ol_pump(&A.s);
            ol_pump(&B.s);
            A.in_pipe = (size_t)rand() % (A.in_pipe + 1);
            carry(&A);
            carry(&B);
        }
        HOLD("no half of a stage", B.stage.rev < 300 + (uint32_t)k || B.stage.n_rows == 1 + k % 15);
        connect_(true);
        talk();
        HOLD("and whole after it", B.stage.rev == 300 + (uint32_t)k && B.stage.n_rows == 1 + k % 15);
    }

    /* no room: only the newest is sent */
    B.told = 0;
    A.room = 0;
    for (uint32_t r = 500; r < 505; r++) {
        A.stage.rev = r;
        ol_changed(&A.s, OL_STAGE);
        ol_pump(&A.s);
    }
    A.room = sizeof A.pipe;
    talk();
    HOLD("the newest, once", B.told == 1 && B.stage.rev == 504);

    /* nothing sent yet: null */
    A.has_stage = false;
    ol_changed(&A.s, OL_STAGE);
    talk();
    HOLD("nothing to tell", B.was_told_null);

    /* what is not a message is dropped, the connection stays */
    static char longest[3 * OL_LINE_MAX];
    memset(longest, 'x', sizeof longest);
    longest[sizeof longest - 1] = '\n';
    ol_take(&B.s, (const uint8_t *)longest, sizeof longest);
    hear(&B, "\n\n{\"tell\":\n[]\n{\"new\":1}\n{\"tell\":\"moon\",\"is\":1}\n");
    A.has_stage = true;
    A.stage.rev = 600;
    ol_changed(&A.s, OL_STAGE);
    talk();
    HOLD("it goes on after nonsense", B.stage.rev == 600);

    /* another link's number: hello, and nothing more */
    connect_(true);
    hear(&B, "{\"hello\":{\"link\":2,\"kind\":\"station\",\"number\":1,\"version\":\"9\",\"tells\":[\"stage\"],\"now\":1}}\n");
    B.told = 0;
    ol_pump(&B.s);
    HOLD("only its own hello", B.heard_link == 2 && strstr(B.pipe, "hello") != NULL && memchr(B.pipe, '\n', B.in_pipe) == B.pipe + B.in_pipe - 1);
}

static void small_things(void) {
    uint8_t ad[OL_ADVERT_SIZE];
    ol_advert_t a = {.link = 1, .kind = OL_RIFLE, .number = 1234567}, b;
    ol_advert_write(&a, ad);
    HOLD("an advertisement reads back", ol_advert_read(ad, sizeof ad, &b) && b.kind == OL_RIFLE && b.number == 1234567);
    ad[3] ^= 1;
    HOLD("another service's is not one", !ol_advert_read(ad, sizeof ad, &b) && !ol_advert_read(ad, 21, &b));
    HOLD("a moment 130 ms before", ol_moment(5018870, 5019000, 1000) == 870);
    HOLD("a later one is now", ol_moment(5019001, 5019000, 1000) == 1000);
    HOLD("over the clock's end", ol_moment(0xFFFFFFF0u, 10, 5) == (uint32_t)(5 - 26));
    ol_stage_t st;
    char many[1200] = "{\"rev\":1,\"rows\":[";
    for (int i = 0; i < 16; i++) {
        strcat(many, i ? ",{\"range_m\":100,\"up_mil\":1,\"right_mil\":0}" : "{\"range_m\":100,\"up_mil\":1,\"right_mil\":0}");
    }
    strcat(many, "]}");
    HOLD("sixteen rows are no stage", oj_whole(many, strlen(many)) && !ol_stage_read(many, strlen(many), &st));
    const char *no_hold = "{\"rev\":1,\"rows\":[{\"range_m\":100,\"up_mil\":1}]}";
    HOLD("a row without a hold is no stage", !ol_stage_read(no_hold, strlen(no_hold), &st));
}

/* link.md's own lines: each whole; cut short, never one; a byte changed, read or not but never past its end */
static void examples(void) {
    char line[OL_LINE_MAX];
    int n = 0;
    while (fgets(line, sizeof line, stdin)) {
        size_t len = strcspn(line, "\r\n");
        line[len] = 0;
        n++;
        if (!oj_whole(line, len)) {
            failed++;
            printf("FAILED: link.md's example does not read: %.80s\n", line);
            continue;
        }
        held++;
        side(&A, &B, OL_STATION, 1, 0, 0x3F);
        side(&B, &A, OL_RIFLE, 2, 0x3F, 0x3F);
        for (size_t cut = 0; cut <= len; cut++) {
            char *exact = malloc(cut ? cut : 1);        /* no room past it: a read there is caught (/fsanitize=address) */
            memcpy(exact, line, cut);
            HOLD("half a line is not a message", cut == len || !oj_whole(exact, cut));
            free(exact);
        }
        for (int k = 0; k < 400; k++) {
            char bent[OL_LINE_MAX];
            memcpy(bent, line, len);
            bent[(size_t)rand() % len] = (char)rand();
            bent[len] = '\n';
            connect_(true);
            B.s.met = B.s.same = true;
            ol_take(&B.s, (const uint8_t *)bent, len + 1);
        }
    }
    HOLD("link.md has its examples", n >= 15);
    printf("%d example lines of link.md\n", n);
}

int main(void) {
    srand(35);
    small_things();
    conversation();
    examples();
    printf("%d held, %d failed\n", held, failed);
    return failed != 0;
}
