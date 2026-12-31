/*
 * What the station reads from its device: the card, the clock, the links, the battery, the wind as read, its own
 * settings. The Tab5 implements it in st_platform_esp.c; a PC (tools/sim) with its stand-ins, so the screens built on
 * it run on both unchanged.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "st_compass.h"

/* A large static no interrupt touches: on the Tab5 in the external memory, its internal one being the radio's and DMA's */
#ifdef ESP_PLATFORM
#include "esp_attr.h"
#define ST_LARGE EXT_RAM_BSS_ATTR
#else
#define ST_LARGE
#endif
#include <string.h>

/* Copies words into a field of `size`, cut to fit on purpose (a long name shown short), never mid-character */
static inline void st_copy(char *dst, size_t size, const char *src) {
    size_t n = src ? strlen(src) : 0;
    if (n >= size) {
        n = size - 1;
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) {
            n--;                    /* back to the start of a UTF-8 character */
        }
    }
    if (n > 0) {
        memcpy(dst, src, n);
    }
    dst[n] = 0;
}

/* A held key steps on after ST_KEY_REPEAT_AFTER_MS, then every ST_KEY_REPEAT_MS: the keyboard's and the screen's */
#define ST_KEY_REPEAT_AFTER_MS 400
#define ST_KEY_REPEAT_MS 80

typedef enum { ST_LINK_OFF, ST_LINK_QUIET, ST_LINK_LIVE } st_link_t;
typedef enum { ST_LINK_RIFLE, ST_LINK_KESTREL } st_link_which_t;

typedef struct {
    bool known;
    double speed_ms, gust_ms, from_deg;     /* the wind in use: its average, its gust, where it comes from */
    int readings;                           /* how many readings it is the average of */
    int window_min;                         /* over the last 2, 5 or 10 minutes */
    bool has_line;                          /* the line its direction was read against: the Kestrel's direction of */
    double line_deg;                        /* fire, or T1's; a target not aimed is on it (T1's line, as the unit) */
    unsigned aimed_run;                     /* not 0: given with the station, both in its yaw's degrees since that start
                                             * of its motion sensor (st_attitude_t's run). st_aim.h tells it for a stage */
} st_wind_t;

/* The card's folder: "/sdcard" on the Tab5 */
const char *st_platform_card(void);

/* The time of day as "08:42", or "" while the clock is not set */
void st_platform_clock(char out[8]);

st_link_t st_platform_link(st_link_which_t which);

/* Offer the rifle a stage: it waits there until its Pull is pressed, and st_platform_rifle_took() then says so. A new
 * offer takes the last one's place; it is kept across a restart. False when the rifle is not connected. NULL: the
 * stage offered is taken back; one already on the rifle's card stays there */
#define ST_OFFER_ROWS_MAX 15
typedef struct {
    double range_m, up_mil, right_mil, gust_right_mil;      /* the sides signed: right positive */
} st_offer_row_t;
typedef struct {
    char match[48], name[48];
    int number, time_s;                     /* -1: none */
    int n_rows;
    st_offer_row_t rows[ST_OFFER_ROWS_MAX];
} st_offer_t;
bool st_platform_rifle_offer(const st_offer_t *offer);

/* What became of the stage on the rifle since this was last asked: each once */
typedef enum {
    ST_TOOK_NOTHING,
    ST_TOOK_OFFER,                          /* Pull put the stage offered on its card */
    ST_TOOK_LEFT,                           /* its card holds something else now */
    ST_TOOK_BACK,                           /* and the stage pulled last again */
} st_took_t;
st_took_t st_platform_rifle_took(void);

/* The rifle's card, as it last told it (12 rows, letters until then) */
typedef struct {
    int rows;
    bool letters;                           /* A, B, C; else 1, 2, 3 */
} st_card_size_t;
st_card_size_t st_platform_rifle_card(void);

/* The rifle's unit linked with this station (35.27): once, with a yes on the unit */
typedef struct {
    bool linked, connected;
    bool forgotten;                         /* it forgot this station while they were apart: to be linked again */
    bool needs_update;                      /* the two speak different versions of the link */
    char name[16];                          /* "HUD-1234567" */
    char stage[80];                         /* on its card, as sent: "Stage 4, Port holes"; "" none of this station's */
    char taken_at[8];                       /* when; "" when not known */
} st_rifle_link_t;
st_rifle_link_t st_platform_rifle(void);
void st_platform_rifle_forget(void);

/* Counts what changes in it, in the rifles near, and in how asking goes */
uint32_t st_platform_rifle_news(void);

/* The rifles ready to be linked, the nearest first, while the page that lists them is open */
#define ST_RIFLES_NEAR 6
void st_platform_rifles_look(bool on);
int st_platform_rifles_near(char names[ST_RIFLES_NEAR][16]);

/* Asks one to be linked, and how that goes */
typedef enum { ST_ASK_NONE, ST_ASK_WAITING, ST_ASK_BUSY, ST_ASK_REFUSED, ST_ASK_FAILED, ST_ASK_DONE } st_asking_t;
void st_platform_rifle_ask(const char *name);
st_asking_t st_platform_rifle_asking(char name[16]);

/* The battery in percent, or -1 when not known */
int st_platform_battery(void);

/* The wind in use */
st_wind_t st_platform_wind(void);

/* The wind by hand (the stage's Wind, 35.3: typed, picked on the ring or aimed into): it is the wind in use, as on the
 * unit, until the shooter gives another, asks the Kestrel (Read), or picks it on Weather */
void st_platform_set_wind(const st_wind_t *w);

/* Where the station points, from its motion sensor: yaw in its own frame (degrees clockwise, its zero wherever it
 * started) and the inclination of its back (up positive). North turns the yaw into a bearing. `run` is another number
 * each time the sensor starts, and the yaw with it from a new zero; never 0 */
typedef struct {
    bool known;
    unsigned run;
    double yaw_deg, inclination_deg;
} st_attitude_t;
st_attitude_t st_platform_attitude(void);

/* The compass of the GNSS module (ADR-038): fitted only with that module on; without it nothing else here is meant */
typedef struct {
    bool fitted;
    bool upright;               /* its back is not so far up or down that it has no heading */
    bool calibrated;            /* the routine passed once, and its strength then */
    double calibrated_ut;
    double field_ut;            /* the strength now */
    int accuracy;               /* as the unit's: 3 High, 2 Medium, less Low */
    bool bearing_known;
    double bearing_deg;         /* its back's, from magnetic north, averaged over the last second */
} st_compass_t;
st_compass_t st_platform_compass(void);

/* The satellite receiver of the same module (ADR-039): its switch, on at first and kept, and how it stands */
typedef enum {
    ST_GNSS_OFF,
    ST_GNSS_SILENT,             /* on, and nothing comes: the module's own switches are off, as it is delivered */
    ST_GNSS_SEARCHING,
    ST_GNSS_FIX,                /* a good position; only then is anything under `seen` meant */
} st_gnss_state_t;
typedef struct {
    bool fitted, on;
    st_gnss_state_t state;
    int seen, used;             /* satellites heard, and in the position */
    double latitude_deg, longitude_deg, height_m, error_m;      /* shown on its page; never to the card, a log or an agent */
    char time[10];              /* "10:42:07", in the station's time zone; "" not known */
} st_gnss_t;
st_gnss_t st_platform_gnss(void);
void st_platform_set_gnss(bool on);

/* North, given to the station since its motion sensor started: the bearing of its yaw's zero, how it was given
 * ("rifle", "typed", or by the module's "compass") and when ("08:36") */
#define ST_NORTH_TYPED "typed"
#define ST_NORTH_COMPASS "compass"
typedef struct {
    bool set;
    double offset_deg;
    char how[16];
    char at[8];
} st_north_t;
st_north_t st_platform_north(void);
void st_platform_set_north(double offset_deg, const char *how);

/* Whether the keyboard answers; when it does not, the screen's keypad takes its place */
bool st_platform_keyboard(void);

/* The next key typed on the keyboard (LV_KEY_* or a character, as st_nav_key takes it), a held arrow's repeats
 * included; false when none waits */
#define ST_KEY_HELD 0x80000000u     /* with a key: it is held, and this is a repeat of it */
bool st_platform_key(uint32_t *key);

/* The colour of the keyboard's first light while it has nothing to say of the power: the skin's, 0xRRGGBB; 0: dark */
void st_platform_keyboard_light(uint32_t rgb);

/* The weather in use (35.4): from a Kestrel set up as a weather station, or typed by hand */
typedef enum { ST_W_TEMPERATURE, ST_W_PRESSURE, ST_W_HUMIDITY, ST_W_LATITUDE, ST_W_N } st_weather_value_t;
typedef struct {
    bool kestrel;               /* the source: the Kestrel; else by hand */
    char device[24];            /* the Kestrel's name */
    char state[32];             /* from the Kestrel: why no reading comes now ("connecting"), "" while they do */
    int age_s;                  /* since its last reading; -1 never */
    bool meter;                 /* the wind from a wind meter, a reading each second */
    bool known[ST_W_N];
    double value[ST_W_N];       /* degrees C, hPa (station pressure), %, degrees (south negative) */
    bool by_hand[ST_W_N];       /* typed while the Kestrel gives the rest */
    bool by_module[ST_W_N];     /* from the GNSS module: neither the Kestrel nor the shooter gave it */
} st_weather_t;
st_weather_t st_platform_weather(void);
void st_platform_set_weather_source(bool kestrel);

/* A value the GNSS module gives (ADR-039): the pressure by its barometer, the latitude by its receiver; false else */
bool st_platform_module_value(st_weather_value_t which, double *out);

/* The wind read from the Kestrel for a stage (Read, 35.3), in place of the one in use; the Kestrel's next readings then
 * change it. At once while readings come, else the Kestrel is asked once */
typedef enum { ST_READ_IDLE, ST_READ_WORKING, ST_READ_FAILED } st_read_t;
void st_platform_read_wind(void);
st_read_t st_platform_read_wind_state(void);

/* The wind's readings of the last ten minutes, oldest first: how long ago, its speed, where it came from (a Kestrel's
 * reading may have no bearing) */
typedef struct {
    double ago_min, speed_ms;
    bool has_bearing;
    double from_deg;
} st_reading_t;
int st_platform_wind_readings(st_reading_t *out, int max);

/* Today's date, "2027-03-06", or "" while the clock is not set */
void st_platform_date(char out[11]);

/* A moment, in seconds since 1970 UTC, in the station's time zone: its date as above, and "15:20" */
void st_platform_when(int64_t utc, char date[11], char clock[6]);

/* The card's folders, for st_card: each name in a folder (files or folders, not "." and ".."), and making one */
void st_platform_each(const char *folder, void (*fn)(const char *name, void *ctx), void *ctx);
bool st_platform_mkdir(const char *folder);

/* An empty folder removed; true when it is gone */
bool st_platform_rmdir(const char *folder);

/* True when the path is a folder */
bool st_platform_is_folder(const char *path);

/* The station's name on the network, "owmc-station-1234567.local", or "" while it is not on Wi-Fi */
void st_platform_host(char out[64]);

/* A large block that lives as long as the station runs (a picture made once): in PSRAM on the Tab5. NULL when none */
void *st_platform_big(size_t size);

/* What the screen shows now, 1280 x 720 in RGB565, into px from st_platform_big; false when it can't be had */
bool st_platform_shown(uint16_t *px);

/* The same where it stands, to read a part or a mean of it: the pixel at x, y is at [x * right + y * down] from what is
 * returned, as the panel may be turned; NULL when it can't be had. Good until something is drawn */
const uint16_t *st_platform_screen(int *right, int *down);

/* The station's own settings, kept off the card: a short string by name; false when not set */
bool st_platform_setting(const char *name, char *out, size_t len);
void st_platform_set_setting(const char *name, const char *value);

/* ---- the station's own hardware: its supply, clock, motion sensor, sound and screen (Settings, 35.12) ---------- */

/* The supply: the battery (NP-F550, two cells) as its monitor reads it, and what the station does with power */
typedef struct {
    bool known;                 /* the monitor answers */
    int percent;                /* the battery's charge, from its voltage */
    int pack_mv;                /* the battery's voltage */
    int current_ma;             /* into the battery: > 0 charging, < 0 running from it */
    bool charging;              /* charging now: the current in is more than a trickle */
    bool on_battery;            /* the battery runs the station: nothing plugged in */
    bool fast_charge;           /* charging at 1 A, else 0.5 A */
    bool usb_out;               /* 5 V on the USB-A port (the keyboard's) */
} st_power_t;
st_power_t st_platform_power(void);
void st_platform_set_fast_charge(bool on);
void st_platform_set_usb_out(bool on);
/* Why the station is switched off, for its log at the next start */
typedef enum { ST_OFF_SETTINGS, ST_OFF_UNUSED, ST_OFF_BATTERY, ST_OFF_MENU, ST_OFF_REMOTE } st_off_t;
void st_platform_switch_off(st_off_t why);
/* For a test, until -1: the supply reads as a battery at this charge with nothing plugged in, and switching off only
 * says so in the log */
void st_platform_power_pretend(int percent);
/* The supply's registers as read now, for the remote control (reads only): the monitor's and the charger's pins */
void st_platform_power_regs(char *out, size_t len);

/* The clock: set from a source ("typed", "Kestrel", "Wi-Fi", "GNSS") as local time; how it was last set, "" never */
bool st_platform_set_time(int year, int month, int day, int hour, int minute, const char *how);
void st_platform_time_source(char out[16]);

/* The motion sensor: where its readings come from ("the station", or "the GNSS module", which also has a compass); what
 * keeps the GNSS module from giving them ("its compass does not answer"), "" while nothing does or none is there;
 * hold-still calibration of the gyroscope's zero, false with no sensor */
void st_platform_motion_source(char out[24]);
void st_platform_motion_problem(char out[32]);
bool st_platform_motion_calibrate(void);

/* The compass's calibration (st_compass.h): where its routine is; and it begins, keeps what it found in a strong field,
 * or ends with nothing kept */
st_cal_t st_platform_cal(void);
void st_platform_cal_begin(void);
void st_platform_cal_save(void);
void st_platform_cal_end(void);

/* The sound: a beep (volume as set), and the volume in percent, 0 silent */
void st_platform_beep(int hz, int ms);
void st_platform_set_volume(int percent);

/* The screen: its brightness in percent; it fades to it */
void st_platform_set_brightness(int percent);

/* The screen lit (as bright as set) or dark, for the start and Settings' Sleep after: it fades there, from wherever a
 * fade under way has got to, and the pages go on meanwhile */
void st_platform_screen_on(bool on);

/* The screen turned over, for a stand or a cable on the other side; kept across restarts */
bool st_platform_upside_down(void);
void st_platform_set_upside_down(bool on);

/* Whether agents on the network may use the station's interface; off until its owner switches it on */
bool st_platform_agents(void);
void st_platform_set_agents(bool on);

/* The firmware's version, "v1.5.0-140-g68dfcb3" */
void st_platform_version(char out[40]);

/* The card's room in GB; false with no card */
bool st_platform_card_space(double *free_gb, double *total_gb);

/* The applications on the card, for the loader to start in the station's place (ADR-035, step 9): how many, their names
 * in `names`, "M5Stack demo, Planning station". -1 when no loader is in the flash */
int st_platform_apps(char *names, size_t len);

/* The station closed, the loader's list opened in its place */
void st_platform_open_apps(void);

/* The Bluetooth switch, for what uses it by itself: the rifle's link and the Kestrel's weather. On at first, kept. A
 * search or a read asked for on a page has the radio all the same */
bool st_platform_bluetooth(void);
void st_platform_set_bluetooth(bool on);

/* The Kestrel let go, for the phone's app or to save its battery: the weather stays as last read. On at first, kept */
bool st_platform_kestrel_wanted(void);
void st_platform_set_kestrel_wanted(bool on);

/* ---- Wi-Fi and the update (the unit's, shared: components/wifi_service, components/ota_update) ------------------ */

/* Wi-Fi as Settings shows it. state: "off", "setting up" (the phone's app gives it a network), "connecting",
 * "connected", "not connected", "no radio" */
typedef struct {
    char state[16];
    bool on;                /* the user's switch; off too while it rests */
    bool rests;             /* off by itself: no network for 10 minutes, or unused on the battery. On again with the
                             * switch, when the station is plugged in, and at the next start */
    bool set_up;            /* a network is known */
    char name[33];          /* the network joined, or being joined */
    char host[32];          /* owmc-station-<n>, its name on the network (.local) */
    char address[16];       /* while connected */
    char setup_name[24];    /* while setting up: the network the station opens, and its proof of possession */
    char pop[12];
} st_wifi_t;

st_wifi_t st_platform_wifi(void);

/* Wi-Fi off until it is needed, the user's switch left as it is (rests), or on again from it */
void st_platform_wifi_rest(bool rest);
void st_platform_wifi_on(bool on);

/* The networks: those the station hears, and those it joined before. The one joined first, then the strongest; the ones
 * not heard now last */
#define ST_NETWORKS_MAX 40
typedef struct {
    char name[33];
    int strength;           /* 1 to 3; 0: not heard now */
    bool locked;            /* it asks for a password */
    char security[16];      /* "WPA2"; empty while it is not heard */
    bool known;             /* joined before: its password is kept, in the station only */
    bool by_itself;         /* joined whenever it is heard */
    bool joined;            /* now */
} st_network_t;
int st_platform_networks(st_network_t *out, int max);

/* Listens again, unless it did in the last seconds: asked for while the list is in view */
void st_platform_networks_hear(void);

/* Joins a network: with a password typed, or NULL for the one kept (none for an open one). hidden: it does not say its
 * name, so it need not be heard first. Kept once it is joined; if it is not, the station goes back to one it knows. */
void st_platform_network_join(const char *name, const char *password, bool by_itself, bool hidden);

/* How the last join asked for went, and which network it was for */
typedef enum {
    ST_JOIN_NONE, ST_JOIN_WORKING, ST_JOIN_DONE,
    ST_JOIN_PASSWORD,       /* not let in: its password */
    ST_JOIN_NOT_HEARD,
    ST_JOIN_FAILED,         /* no answer, or no address given */
} st_join_t;
st_join_t st_platform_network_joining(char name[33]);

void st_platform_network_by_itself(const char *name, bool on);
void st_platform_network_forget(const char *name);

/* The phone's way: while it is on the station opens a network of its own (state "setting up"), where the phone's app
 * gives it one; it leaves the network it is on meanwhile */
void st_platform_wifi_phone(bool on);

/* The update as Settings shows it. state: "waiting" (for Wi-Fi), "checking", "none" (up to date), "no answer",
 * "offered", "installing", "installed" (restart to run it), "failed" */
typedef struct {
    char state[16];
    char version[32];       /* offered */
    char step[16];          /* installing: connecting, preparing, downloading, checking */
    int read, size;         /* installing: bytes read of the firmware's */
    char error[32];         /* failed: why */
    bool critical;          /* the offer is important */
    char fell_back[32];     /* the version that did not start, so the station came back to this one; else empty */
} st_update_t;

st_update_t st_platform_update(void);
void st_platform_update_check(void);
void st_platform_update_install(void);

/* The remote control over Wi-Fi (components/rc_net), for tests: anyone on the network may then press its buttons and
 * read its log, which is kept across a restart. Off at first */
bool st_platform_remote(void);
void st_platform_set_remote(bool on);

/* Restarted as asked: a firmware still proving itself is kept first when it may be (ADR-030) */
void st_platform_restart(void);
