#ifndef DOPE_VIEW_H_
#define DOPE_VIEW_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <lvgl.h>
#include "esp_err.h"
#include "settings_ui.h"

// The dope card (ADR-007): 10, 12 or 15 targets (the Card Size setting), named A, B, C... or 1, 2, 3... as the
// Kestrel's Target Card. Holds are in mil x 10, signed: elevation + up / - down, wind + right / - left. Filled by
// hand on the dope tile, or pulled from a Kestrel, whose Target Card holds 10: a pull fills only the first 10.

#define DOPE_TARGET_MAX 15                  // the card always stores this many; the setting says how many are used
#define DOPE_TARGET_COUNT_OLD 10            // the card as saved before the Card Size setting
#define DOPE_HOLD_NONE INT16_MIN            // a hold that is not known (the gust, until a Kestrel gives one)

#define DOPE_TARGET_SET (1 << 0)            // the target has an elevation; an empty target is not shown on the level
#define DOPE_TARGET_FROM_KESTREL (1 << 1)
// The side of a Kestrel wind or gust hold that rounded to 0.0 (0.02 L shows "L0.0"); a non-zero hold's sign wins
#define DOPE_TARGET_WIND_LEFT (1 << 2)
#define DOPE_TARGET_WIND_RIGHT (1 << 3)
#define DOPE_TARGET_GUST_LEFT (1 << 4)
#define DOPE_TARGET_GUST_RIGHT (1 << 5)
#define DOPE_TARGET_FROM_RESOLVER (1 << 6)  // sent from the stage card (ADR-023)

typedef struct {
    int16_t elevation_x10;
    int16_t wind_x10;
    int16_t gust_x10;       // DOPE_HOLD_NONE when not known
    uint16_t range_m;       // 0 when not known
    uint8_t flags;
    uint8_t reserved;
} dope_target_t;

typedef struct {
    dope_target_t target[DOPE_TARGET_MAX];  // appended to as it grew, so an older saved card still loads
} dope_card_t;

extern dope_card_t dope_card;

esp_err_t load_dope_config();
esp_err_t save_dope_config();

// How targets are named, as the Kestrel's Target Card offers (same values as its designator setting)
typedef enum {
    DOPE_TARGET_NAMES_LETTERS = 0,  // A, B, C...
    DOPE_TARGET_NAMES_NUMBERS = 1,  // 1, 2, 3...
} dope_target_names_t;

// The Dope settings page. Fields are only appended, so older saved settings still load
typedef struct {
    uint8_t target_names;           // dope_target_names_t
    bool next_target_on_recoil;     // the level shows the next target after a shot (off: unreliable with .22LR and
                                    // heavy rifles, owner 2026-11-07)
    uint8_t pull_count;             // how many Kestrel targets the last Pull took; the next starts from it
    uint8_t target_count;           // the card's size: 10, 12 (default: PRS stages, owner 2026-11-07) or 15
} dope_settings_t;

extern dope_settings_t dope_settings;

esp_err_t load_dope_settings();
esp_err_t save_dope_settings();

#define DOPE_TARGET_NAME_SIZE 12

/** @brief How many targets the card uses (the Card Size setting); targets past it are kept but not shown */
static inline int dope_target_count(void) {
    return dope_settings.target_count;
}

/** @brief Whether a shot moves the level to the next target: the setting, on a card of more than one */
static inline bool dope_next_target_on_shot(void) {
    return dope_settings.next_target_on_recoil && dope_settings.target_count > 1;
}

/** @brief "A" or "1" for target 0, as the Target Names setting says */
void dope_target_name(char * buf, size_t size, int index);

/** @brief Settings › Stage: the card's names and size, the next target on a shot; their part of Reset Stage (the
 * targets stay) */
void dope_settings_add_rows(settings_page_t * page);
void dope_settings_reset(void);

static inline bool dope_target_is_set(const dope_target_t * target) {
    return (target->flags & DOPE_TARGET_SET) != 0;
}

// The current target (ADR-018): the one position every foreground of the level shows and steps. RAM only, so
// stepping on every shot never writes NVS. LVGL lock held for all four

/** @brief The first set target at `from` or beyond it in `direction` (+1 or -1); -1 when there is none */
int dope_find_set_target(int from, int direction);
/**
 * @brief The current target, or -1 when no target is set. One that was cleared, or lies past a smaller card, gives
 * way to the first set target
 */
int dope_current_target(void);
/**
 * @brief One set target on (+1) or back (-1), and the listener is told. `wrap` goes round the card (after the last
 * the first); without it the step stops at the end: recoil, so a further shot or a false trigger at the last target
 * does not bring back the first target's dope during the stage
 */
void dope_step_target(int direction, bool wrap);
/**
 * @brief Who shows the card on the level, called when the card, the target names or the current target changed.
 * One at a time (the level's foreground); NULL when nothing shows it
 */
void dope_set_card_listener(void (*listener)(void));

/**
 * @brief A Kestrel solution's holds as a set target, in the card's signs (the Kestrel's are negative up and negative
 * right) and to its 0.1 mil; a wind that rounds to 0.0 keeps its side. No range and no name
 */
void dope_target_from_kestrel(dope_target_t * target, float elevation_mil, float wind1_mil, float wind2_mil);

/**
 * @brief Replace the targets the card shows (the first dope_target_count() of `targets`, DOPE_TARGET_MAX long) at
 * once, as Send from the target card does (ADR-023): saved once, and the level shows it. The targets past the Card
 * size, the names and the size stay, as a pull keeps them (ADR-027). The current target stays when these are the
 * card's targets at the same ranges; others start at their first
 */
void dope_card_replace(const dope_target_t * targets);

/** @brief "U8.5" (up), "D0.3" (down), "0.0" */
void dope_format_elevation(char * buf, size_t size, int32_t elevation_x10);
/** @brief A wind value: "R0.4", "L0.4", "0.0" */
void dope_format_wind(char * buf, size_t size, int32_t wind_x10);
/** @brief A target's wind, with the Kestrel's side when it rounded to 0.0: "R0.4", "L0.0", "0.0" */
void dope_format_target_wind(char * buf, size_t size, const dope_target_t * target);
/** @brief A target's gust after its wind: "0.7" on the wind's side, "R0.7" when the sides differ or the wind has none */
void dope_format_target_gust(char * buf, size_t size, const dope_target_t * target);

/**
 * @brief Whether holds a station sent wait for Pull, which nobody has pulled: the card on show is not the newest
 * (ADR-035, board 35.31). LVGL lock held
 */
bool dope_holds_waiting(void);

/** @brief Show the dope tile, Pull in view. LVGL task */
void dope_show_pull(void);

void create_dope_config_view(lv_obj_t * parent);
void enable_dope_config_view(bool enable);
void dope_config_view_rotation_event_callback(lv_event_t * e);

#endif // DOPE_VIEW_H_
