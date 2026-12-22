/*
 * The weather and the wind on the Tab5 (35.4): by hand, or from the Kestrel picked, which the station then stays
 * connected to as the phone app does, one live solution a second (kestrel_service's stream). A search or a read of its
 * guns has the radio first; the readings come back after it.
 */
#include <math.h>
#include <string.h>
#include <sys/lock.h>

#include "esp_timer.h"
#include "kestrel_service.h"

#include "st_air.h"
#include "st_platform.h"
#include "st_weather.h"
#include "st_wind.h"

#define MISSED_MS 10000                     /* answers missed for less than this are not worth a word */
#define FRESH_MS 5000                       /* a wind this new is taken as it is, else the Kestrel is asked */

/* The Kestrel's values and the wind's readings; never held while the Kestrel service is called, which may hold its own */
static _lock_t s_lock;
static struct {
    bool known[ST_W_N];
    double value[ST_W_N];
    bool wind;                              /* the last solution had a wind: its speeds, and its side of the line */
    double speed, gust, relative, line;     /* the line: its direction of fire, a bearing */
    int64_t at;                             /* when it came; 0 never */
    uint32_t winds;                         /* counts new readings of the wind */
    bool pretended;                         /* made up by a test (st_air_pretend): not for the card's weather */
} s_told;
static struct {
    bool wanted;                            /* Read asked the Kestrel: its wind goes on the line below */
    bool refused;                           /* the Kestrel could not be asked */
    bool has_line;                          /* T1 is aimed: its bearing */
    double line;
} s_read;
static volatile bool s_started;             /* the Kestrel service is up; the pages are before it */
static int s_from_kestrel = -1;             /* the source: 1 the Kestrel, 0 by hand, -1 not read yet */

static int64_t now_ms(void) {
    return esp_timer_get_time() / 1000;
}

static double wrap360(double d) {
    d = fmod(d, 360);
    return d < 0 ? d + 360 : d;
}

static bool from_kestrel(void) {
    if (s_from_kestrel < 0) {
        char v[12];
        s_from_kestrel = st_platform_setting("wx_from", v, sizeof v) && strcmp(v, "kestrel") == 0;
    }
    return s_from_kestrel == 1;
}

/* The Kestrel's wind taken as the unit takes it: its side of its own line, put on T1's when T1 is aimed; before, kept
 * with its own line, which T1 is then taken to be on */
static void take_wind(void) {
    const double line = s_read.has_line ? s_read.line : s_told.line;
    st_wind_typed(now_ms(), s_told.speed, s_told.gust, wrap360(line + s_told.relative), !s_read.has_line, line);
}

/* Every live solution, on the Kestrel service's task: the stream's, one asked for, one read with a gun */
static void on_live(const kl_live_t *live, kestrel_live_source_t source) {
    const float v[ST_W_N] = {live->temperature_c, live->pressure_hpa, live->humidity_pct, live->latitude_deg};
    const int64_t now = now_ms();
    _lock_acquire(&s_lock);
    for (int i = 0; i < ST_W_N; i++) {
        s_told.known[i] = isfinite(v[i]);
        s_told.value[i] = isfinite(v[i]) ? v[i] : 0;
    }
    s_told.at = now;
    s_told.pretended = false;
    s_told.wind = isfinite(live->wind_speed1_ms) && isfinite(live->wind_direction_deg);
    if (s_told.wind) {
        s_told.line = isfinite(live->direction_of_fire_deg) ? live->direction_of_fire_deg : 0;
        s_told.speed = live->wind_speed1_ms;
        s_told.gust = isfinite(live->wind_speed2_ms) ? live->wind_speed2_ms : live->wind_speed1_ms;
        s_told.relative = live->wind_direction_deg;
        if (s_from_kestrel == 1) {
            s_told.winds += st_wind_told(now, s_told.speed, s_told.gust, wrap360(s_told.line + s_told.relative),
                                         s_told.line);
        }
        if (s_read.wanted && source == KESTREL_LIVE_ASKED) {
            take_wind();
            s_read.wanted = false;
        }
    }
    _lock_release(&s_lock);
}

void st_air_pretend(double temperature_c, double pressure_hpa, double wind_ms, double gust_ms, double clock_deg) {
    kl_live_t live = {.direction_of_fire_deg = 0, .wind_speed1_ms = (float)wind_ms, .wind_speed2_ms = (float)gust_ms,
                      .wind_direction_deg = (float)clock_deg, .temperature_c = (float)temperature_c,
                      .pressure_hpa = (float)pressure_hpa, .humidity_pct = 50, .latitude_deg = NAN};
    on_live(&live, KESTREL_LIVE_STREAM);
    s_told.pretended = true;
}

void st_air_start(void) {
    kestrel_set_live_listener(on_live);
    kestrel_stream_as_phone(true);
    s_started = true;
    st_air_follow();
}

void st_air_follow(void) {
    if (s_started) {
        kestrel_stream_set(from_kestrel() && st_platform_bluetooth() && st_platform_kestrel_wanted());
    }
}

bool st_platform_kestrel_wanted(void) {
    char v[4];
    return !st_platform_setting("kestrel_on", v, sizeof v) || strcmp(v, "0") != 0;
}

void st_platform_set_kestrel_wanted(bool on) {
    st_platform_set_setting("kestrel_on", on ? "1" : "0");
    st_air_follow();
}

static kestrel_stream_state_t stream_state(void) {
    if (!s_started) {
        return KESTREL_STREAM_OFF;
    }
    const kestrel_stream_t s = kestrel_stream_get();
    const bool missed = s.state == KESTREL_STREAM_BUSY && s.have_reading &&
                        kestrel_stream_now_ms() - s.reading_ms < MISSED_MS;
    return missed ? KESTREL_STREAM_LIVE : s.state;
}

st_weather_t st_platform_weather(void) {
    st_weather_t w = {.age_s = -1, .kestrel = from_kestrel()};
    if (w.kestrel) {
        st_copy(w.device, sizeof w.device, kestrel_settings.peer_name);
        _lock_acquire(&s_lock);
        memcpy(w.known, s_told.known, sizeof w.known);
        memcpy(w.value, s_told.value, sizeof w.value);
        w.age_s = s_told.at ? (int)((now_ms() - s_told.at) / 1000) : -1;
        _lock_release(&s_lock);
        switch (stream_state()) {
        case KESTREL_STREAM_LIVE: break;
        case KESTREL_STREAM_WAITING: st_copy(w.state, sizeof w.state, "looking for the Kestrel"); break;
        case KESTREL_STREAM_LINKING: st_copy(w.state, sizeof w.state, "connecting"); break;
        case KESTREL_STREAM_NO_SOLUTION: st_copy(w.state, sizeof w.state, "the Kestrel has no solution"); break;
        case KESTREL_STREAM_BUSY: st_copy(w.state, sizeof w.state, "the Kestrel does not answer"); break;
        default:
            st_copy(w.state, sizeof w.state, !kestrel_settings.peer_name[0] ? "no Kestrel picked" :
                    !st_platform_bluetooth() ? "Bluetooth is off" : "not connected");
            break;
        }
    }
    for (int i = 0; i < ST_W_N; i++) {
        if (!w.kestrel || (i == ST_W_LATITUDE && !w.known[i])) {
            w.known[i] = w.by_hand[i] = st_weather_by_hand(i, &w.value[i]);
        }
    }
    return w;
}

void st_platform_set_weather_source(bool kestrel) {
    s_from_kestrel = kestrel;
    st_platform_set_setting("wx_from", kestrel ? "kestrel" : "hand");
    st_air_follow();
}

st_wind_t st_platform_wind(void) {
    const int window = st_wind_window();
    _lock_acquire(&s_lock);
    st_wind_t w = st_wind_in_use(now_ms(), window);
    _lock_release(&s_lock);
    return w;
}

void st_platform_set_wind(double speed_ms, double gust_ms, double from_deg, bool has_line, double line_deg) {
    _lock_acquire(&s_lock);
    st_wind_typed(now_ms(), speed_ms, gust_ms, from_deg, has_line, line_deg);
    _lock_release(&s_lock);
}

int st_platform_wind_readings(st_reading_t *out, int max) {
    _lock_acquire(&s_lock);
    int n = st_wind_readings(now_ms(), out, max);
    _lock_release(&s_lock);
    return n;
}

void st_platform_read_wind(bool has_line, double line_deg) {
    _lock_acquire(&s_lock);
    s_read.has_line = has_line;
    s_read.line = line_deg;
    const bool fresh = s_told.wind && s_told.at && now_ms() - s_told.at < FRESH_MS;
    if (fresh) {
        take_wind();
    }
    s_read.wanted = !fresh;
    s_read.refused = false;
    _lock_release(&s_lock);
    if (!fresh && (!s_started || kestrel_request_live() != ESP_OK)) {
        s_read.wanted = false;
        s_read.refused = true;
    }
}

st_read_t st_platform_read_wind_state(void) {
    if (!s_read.wanted) {
        return s_read.refused ? ST_READ_FAILED : ST_READ_IDLE;
    }
    return kestrel_get_status().state == KESTREL_PULL_RUNNING ? ST_READ_WORKING : ST_READ_FAILED;
}

bool st_air_told(st_air_told_t *out) {
    _lock_acquire(&s_lock);
    const bool fresh = s_from_kestrel == 1 && !s_told.pretended && s_told.at && now_ms() - s_told.at < FRESH_MS;
    memcpy(out->known, s_told.known, sizeof out->known);
    memcpy(out->value, s_told.value, sizeof out->value);
    out->wind = s_told.wind;
    out->speed_ms = s_told.speed;
    out->gust_ms = s_told.gust;
    out->from_deg = wrap360(s_told.line + s_told.relative);
    out->winds = s_told.winds;
    _lock_release(&s_lock);
    return fresh;
}

st_link_t st_air_link(void) {
    switch (stream_state()) {
    case KESTREL_STREAM_LIVE: return ST_LINK_LIVE;
    case KESTREL_STREAM_LINKING:
    case KESTREL_STREAM_NO_SOLUTION:
    case KESTREL_STREAM_BUSY: return ST_LINK_QUIET;
    default: return ST_LINK_OFF;
    }
}
