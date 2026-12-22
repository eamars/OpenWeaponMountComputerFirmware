#ifndef OWMC_LINK_H_
#define OWMC_LINK_H_

// The OWMC link (docs/developments_plans/ADR-035-planning_station/link.md): one protocol for the rifle's unit, the
// planning station and the shot timer. Here are its lines, its messages and what one end of a connection does with
// them; the device carries the lines (Bluetooth LE) and has the things. Nothing here allocates or blocks.
//
// A session is used from one task.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OL_LINK_NUMBER 1            // rises only for a change an older device would misread
#define OL_LINE_MAX 4096            // a message with its newline

typedef enum { OL_KIND_NONE, OL_RIFLE, OL_STATION, OL_TIMER, OL_SENSOR } ol_kind_t;   // the number in an advertisement

// The things told, each with one owner. A set of them is their bits
typedef enum {
    OL_STAGE = 1 << 0,              // the station's: the rows and the time sent to the rifle
    OL_CARD = 1 << 1,               // the rifle's: its size, its names, the stage it holds
    OL_COUNTDOWN = 1 << 2,          // the rifle's stage timer
    OL_HEADING = 1 << 3,
    OL_RUN = 1 << 4,                // the timer's
    OL_SHOOTER = 1 << 5,
} ol_thing_t;

// ---- What a device advertises: service data of a 128-bit UUID --------------------------------------------------------

#define OL_ADVERT_SIZE 22           // the service's UUID (16, its low byte first), the link's number, the kind, the number
typedef struct {
    uint8_t link;
    ol_kind_t kind;
    uint32_t number;
} ol_advert_t;
extern const uint8_t ol_uuid_service[16], ol_uuid_in[16], ol_uuid_out[16];     // low byte first, as Bluetooth sends them
void ol_advert_write(const ol_advert_t * advert, uint8_t out[OL_ADVERT_SIZE]);
bool ol_advert_read(const uint8_t * data, size_t len, ol_advert_t * advert);    // false: another service's

// ---- The things ----------------------------------------------------------------------------------------------------

#define OL_ROWS_MAX 15
typedef struct {
    float range_m;
    float up_mil;                   // up is positive
    float right_mil;                // right is positive
    float gust_right_mil;
    bool has_gust;
} ol_row_t;

typedef struct {
    uint32_t rev;                   // names this version; never used twice by one station
    char match[48], name[48];       // empty: none (Practice)
    int number;                     // -1: none
    int time_s;                     // -1: the match file gives no one time
    int n_rows;
    ol_row_t rows[OL_ROWS_MAX];
} ol_stage_t;

typedef struct {
    int rows;                       // the card's size: 10, 12 or 15
    bool letters;                   // its rows are named A, B, C; else 1, 2, 3
    bool has_stage;                 // it holds a station's stage as it was taken
    uint32_t from, rev;
} ol_card_t;

// Each as the `is` of a tell. Written: its length, 0 when it does not fit. Read: false when it is not one
size_t ol_stage_write(const ol_stage_t * stage, char * out, size_t size);
bool ol_stage_read(const char * is, size_t len, ol_stage_t * stage);
size_t ol_card_write(const ol_card_t * card, char * out, size_t size);
bool ol_card_read(const char * is, size_t len, ol_card_t * card);

// ---- One end of a connection ---------------------------------------------------------------------------------------

typedef struct {
    int link;                       // its link's number; when it is not ours, hello is all that is said
    ol_kind_t kind;
    uint32_t number;
    char version[24];
    uint32_t tells;
} ol_hello_t;

typedef enum {
    OL_ASK_LINK,                    // link the two, as the person at the device reached says
    OL_ASK_FORGET,
    OL_ASK_OTHER,                   // the name in `name`
} ol_ask_t;

typedef struct {
    // This device
    ol_kind_t kind;
    uint32_t number;
    const char * version;
    uint32_t tells, wants;
    uint32_t (*now)(void);          // ms since its start

    // What the session needs of it
    bool (*send)(void * ctx, const char * line, size_t len);                    // false: no room now, asked again at ol_pump
    size_t (*thing)(void * ctx, ol_thing_t thing, char * out, size_t size);     // the thing's `is` as it is now ("null": none)

    // What it is told
    void (*met)(void * ctx, const ol_hello_t * other);
    // `now`: the other's clock as the line left it; a moment in it is counted from there (ol_moment)
    void (*told)(void * ctx, ol_thing_t thing, const char * is, size_t len, uint32_t now);  // len 0: it has none to tell
    void (*asked)(void * ctx, ol_ask_t what, const char * name, int id, uint32_t now);      // answered with ol_answer, now or later
    void (*answered)(void * ctx, int id, const char * why);                     // why NULL: done
} ol_end_t;

typedef struct {
    const ol_end_t * end;
    void * ctx;
    bool encrypted;                 // the bond held: before it, hello and ask link are all that passes
    bool hello_due, want_due, met, same;
    uint32_t wanted, due;           // what the other wants, and of it what changed since it was told
    struct { char what[12]; int id; } ask;      // one waiting to be sent
    struct { int id; char why[12]; } answer[2];
    int answers, last_id;
    size_t in_len;
    bool in_skip;                   // the rest of a line too long
    char in[OL_LINE_MAX + 1];
    char out[OL_LINE_MAX + 1];
} ol_session_t;

void ol_open(ol_session_t * s, const ol_end_t * end, void * ctx);   // the connection is up
void ol_encrypted(ol_session_t * s);                                // the bond's encryption is on
void ol_take(ol_session_t * s, const uint8_t * data, size_t len);   // bytes from the other, cut anywhere
void ol_changed(ol_session_t * s, ol_thing_t thing);                // tell it, if it is wanted; only its newest is sent
int ol_ask(ol_session_t * s, const char * what);                    // the request's id; 0 while another waits to be sent
void ol_answer(ol_session_t * s, int id, const char * why);         // NULL: done; else why not ("busy", "refused")
void ol_pump(ol_session_t * s);                                     // send what is due: after any of these, and when there is room

/** @brief When, on this device's clock, a moment on the other's clock was: `now` left it with the line that arrived */
uint32_t ol_moment(uint32_t at, uint32_t now, uint32_t arrived);

#ifdef __cplusplus
}
#endif

#endif  // OWMC_LINK_H_
