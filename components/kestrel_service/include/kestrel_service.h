#ifndef KESTREL_SERVICE_H_
#define KESTREL_SERVICE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "kestrel_link.h"

// The Kestrel pull (ADR-007): a stateless, one-off read of the Kestrel's Target Card over BLE. Bluetooth is off
// except during a pull: Pull starts the stack, the Kestrel connects (HUD mode: the unit advertises as the
// Kestrel's HUD), the unit authenticates and reads the targets, then disconnects and stops the stack. Its own task;
// no LVGL. Every phase is timed and logged.

#define KESTREL_SERVICE_TASK_STACK 6144
#define KESTREL_SERVICE_TASK_PRIORITY 3

typedef enum {
    KESTREL_MODE_OFF = 0,
    KESTREL_MODE_HUD = 1,       // the Kestrel in Bluetooth > Conct = Device, this unit paired as its HUD
    KESTREL_MODE_PHONE = 2,     // the Kestrel in its normal mode; this unit connects to it, as the phone app does
} kestrel_mode_t;

#define KESTREL_NAME_SIZE 24

typedef struct {
    uint8_t mode;               // kestrel_mode_t
    // Phone mode: the Kestrel picked on the Kestrel page (a firing line has many)
    uint8_t peer_addr_type;
    uint8_t peer_addr[6];
    char peer_name[KESTREL_NAME_SIZE];  // empty: none picked yet
} kestrel_settings_t;

extern kestrel_settings_t kestrel_settings;

esp_err_t load_kestrel_settings(void);
esp_err_t save_kestrel_settings(void);
/** @brief The defaults, in memory: Kestrel off, no Kestrel picked */
void kestrel_settings_reset(void);

#define KESTREL_FOUND_MAX 6

typedef enum {
    KESTREL_PULL_IDLE,
    KESTREL_PULL_RUNNING,
    KESTREL_PULL_DONE,
    KESTREL_PULL_FAILED,
} kestrel_pull_state_t;

// The phases of a pull, timed
typedef enum {
    KESTREL_PHASE_START,        // the BLE stack up
    KESTREL_PHASE_CONNECT,      // advertising until the Kestrel connects
    KESTREL_PHASE_SUBSCRIBE,    // until it subscribes to the LiNK channel
    KESTREL_PHASE_OPEN,         // its FreeToCommunicate
    KESTREL_PHASE_AUTH,         // the mutual authentication
    KESTREL_PHASE_INFO,         // the Target Card settings (designator)
    KESTREL_PHASE_TARGETS,      // the targets
    KESTREL_PHASE_RIFLE,        // a rifle read: the selected gun and one live solution (ADR-023)
    KESTREL_PHASE_LIVE,         // one live solution: after a pull's targets, or a read of it alone (ADR-023)
    KESTREL_PHASE_STOP,         // disconnect and the BLE stack down
    KESTREL_PHASE_COUNT,
} kestrel_phase_t;

typedef struct {
    kestrel_pull_state_t state;
    uint32_t sequence;          // counts status changes, so a reader redraws only on a change
    char message[64];           // what is going on, or why the pull failed
    // The last pull that read all the targets it was asked for (the Kestrel fills unused targets with defaults, so
    // the user says how many: targets 0 to target_count - 1)
    bool have_result;
    uint32_t result_id;         // counts complete pulls, so the card takes each result once
    bool numbered;              // the Kestrel names its targets 1 to 10 (else A to J); can change between cards
    uint8_t target_count;
    kl_target_t targets[KL_TARGET_COUNT];
    // The last pull's timing, ms
    uint32_t phase_ms[KESTREL_PHASE_COUNT];
    uint32_t total_ms;
    uint32_t target_max_ms;     // the slowest single target
    // The last search for Kestrels (phone mode)
    uint32_t received_id;       // counts guns received from the Kestrel app (ADR-027 step 5)
    char received_name[KL_GUN_NAME_SIZE];   // the last one's name
    // The Kestrel 5700's guns, read for picking on the unit (ADR-027 step 6); kestrel_gun_list_record() gives each
    uint32_t guns_id;           // counts changes to the list, so a reader redraws only on a change
    uint8_t guns_count;         // slots 0 to guns_count - 1: the Kestrel's guns known so far
    uint32_t guns_read;         // a bit for each slot read whole
    int8_t guns_selected;       // the slot selected on the Kestrel; -1 when not known
    bool guns_reading;          // the read has reached the guns (connected and authenticated)
    bool guns_all;              // every gun on the Kestrel was read
    bool guns_more;             // the Kestrel has more guns than the list holds
    bool guns_restored;         // the Kestrel is left on the gun it had
    uint32_t kept_id;           // counts Keeps
    uint8_t kept_count;         // the last Keep's rifles
    uint32_t found_id;          // counts finished searches
    uint8_t found_count;
    struct {
        uint8_t addr_type;
        uint8_t addr[6];
        int8_t rssi;
        char name[KESTREL_NAME_SIZE];
    } found[KESTREL_FOUND_MAX];
} kestrel_status_t;

/** @brief Start the service's task. Needs NVS and the settings loaded */
esp_err_t kestrel_service_init(void);

/**
 * @brief Start a pull of the first `count` targets (1 to 10). Returns at once: ESP_OK, ESP_ERR_INVALID_ARG, or
 * ESP_ERR_INVALID_STATE when Kestrel is off, a pull is running, Wi-Fi is being set up (BLE and a phone on the
 * unit's access point are an unstable mix) or the unit is updating
 */
esp_err_t kestrel_request_pull(int count);

// Where a gun came from
typedef enum {
    KESTREL_GUN_FROM_5700 = 0,  // read from a Kestrel 5700
    KESTREL_GUN_FROM_APP = 1,   // sent from the Kestrel app (ADR-027 step 5)
} kestrel_gun_source_t;

/**
 * @brief A gun received, given to the listener on the service's task: its record (KL_GUN_RECORD_SIZE bytes, as GetGun
 * gives it), where it came from, and for a rifle read (ADR-023) the Kestrel's live solution read on the same link,
 * for comparing its holds with the unit's (`live` NULL when the Kestrel had none to give, and for a gun from the app).
 * `replace_kept`: the app sends its guns in place of the meter's (its Override), and this is the first to arrive
 * whole: the kept rifles are cleared before it is kept; false for its Append and for the guns after the first.
 * Returns ESP_OK when the gun was taken (kept, and in use); the service says a gun was received or kept only then
 */
typedef esp_err_t (*kestrel_rifle_listener_t)(const uint8_t * record, size_t len, const kl_live_t * live,
                                              kestrel_gun_source_t source, bool replace_kept);

/** @brief Who takes a gun received, read from a Kestrel 5700 or sent from the app; one listener */
void kestrel_set_rifle_listener(kestrel_rifle_listener_t listener);

/**
 * @brief The unit's kept rifles, for the Kestrel app to read as a meter's guns: the `position`th kept rifle (0 first,
 * in the list's order) as its record; false past the last. `in_use` says whether it is the rifle in use. Called on the
 * service's task
 */
typedef bool (*kestrel_gun_lookup_t)(int position, uint8_t record[KL_GUN_RECORD_SIZE], bool * in_use);
void kestrel_set_gun_lookup(kestrel_gun_lookup_t lookup);

/**
 * @brief Receive guns from the Kestrel app (ADR-027 step 5): the unit shows itself to the phone as a Kestrel 5700
 * under kestrel_receive_name() until kestrel_stop_receive(), five minutes with no phone connected, or the app leaving
 * after it sent a gun. Each gun sent goes to the rifle listener (received_id counts them); the status says how it
 * goes. Returns at once, ESP_ERR_INVALID_STATE when another job runs or the radio may not be used
 */
esp_err_t kestrel_request_receive(void);

/** @brief End a receive; returns at once, the status follows. Nothing when none runs */
void kestrel_stop_receive(void);

// The guns the list holds: a Kestrel 5700 has room for 30 (ICD §6.1); at most 32, a bit each in guns_read
#define KESTREL_GUN_LIST_MAX 30

/**
 * @brief Read every gun on the Kestrel 5700 for picking (ADR-027 step 6): the selected one first, then each slot in
 * order until the Kestrel has no more, then the selected one again so the Kestrel is left on it (a read selects the
 * gun it reads, ICD B-1), then one live solution. Returns as kestrel_request_rifle(); the status says how it goes
 */
esp_err_t kestrel_request_guns(void);

/** @brief Stop a read of the guns: after the gun being read, the selected one is read again, then it ends */
void kestrel_stop_guns(void);

/** @brief Slot `slot`'s record from the last read of the guns; false when it was not read */
bool kestrel_gun_list_record(int slot, uint8_t record[KL_GUN_RECORD_SIZE]);

/**
 * @brief Keep the guns read in `slots` (a bit each) as rifles, `in_use` (one of them) last so it is in use; its
 * holds are checked against the Kestrel's live solution when it is the gun selected on the Kestrel. Runs on the
 * service's task: ESP_OK, or ESP_ERR_INVALID_ARG / ESP_ERR_INVALID_STATE (a job runs)
 */
esp_err_t kestrel_keep_guns(uint32_t slots, int in_use);

/** @brief Each gun read for picking, given on the service's task as it arrives: its slot and record */
typedef void (*kestrel_gun_listed_t)(int slot, const uint8_t * record);
void kestrel_set_gun_listed_listener(kestrel_gun_listed_t listener);

/** @brief The name the unit shows the Kestrel app while it receives */
void kestrel_receive_name(char * buf, size_t size);

/**
 * @brief Read the gun selected on the Kestrel, as a pull is run: the same connection and the same refusals. Only the
 * selected gun is read, since reading a gun selects it on the Kestrel (ICD B-1). Returns at once; the status says how
 * it went and the listener gets the result
 */
esp_err_t kestrel_request_rifle(void);

// Where a live solution came from
typedef enum {
    KESTREL_LIVE_READ,          // read with something else: after a pull's targets, with a rifle
    KESTREL_LIVE_ASKED,         // a live read, kestrel_request_live()
    KESTREL_LIVE_STREAM,        // one of Stream's readings
} kestrel_live_source_t;

/**
 * @brief Who takes every live solution the unit reads (ADR-023: the weather and the stage's wind), on the service's
 * task: a pull's (one after its targets), a rifle read's, a live read's and each of Stream's. One listener
 */
typedef void (*kestrel_live_listener_t)(const kl_live_t * live, kestrel_live_source_t source);
void kestrel_set_live_listener(kestrel_live_listener_t listener);

/**
 * @brief Start a live read (ADR-023): connect, read the Kestrel's current solution once, disconnect, as a pull
 * does. The solution goes to the live listener. Returns at once, as kestrel_request_pull()
 */
esp_err_t kestrel_request_live(void);

// The stream (ADR-020): the Kestrel's live solution for its present target, read about once a second over the HUD
// link while the level's Stream foreground is shown and the unit is awake. It never touches the dope card
typedef enum {
    KESTREL_STREAM_OFF,             // not running; the message says why
    KESTREL_STREAM_WAITING,         // advertising, waiting for the Kestrel to connect
    KESTREL_STREAM_LINKING,         // connected, authenticating
    KESTREL_STREAM_LIVE,            // readings are arriving
    KESTREL_STREAM_NO_SOLUTION,     // linked; the Kestrel has no solution to give (its gun is off, a value is edited)
    KESTREL_STREAM_BUSY,            // linked; the Kestrel did not answer in time
} kestrel_stream_state_t;

typedef struct {
    kestrel_stream_state_t state;
    uint32_t sequence;              // counts changes, so a reader redraws only on a change
    char message[48];
    bool have_reading;
    kl_live_t reading;              // the last one read: the Kestrel's units and signs (kestrel_link.h)
    uint32_t reading_ms;            // when it was read, on kestrel_stream_now_ms()'s clock
    uint32_t readings;              // since start-up
    uint32_t drops;                 // links lost while reading
} kestrel_stream_t;

/**
 * @brief Say whether the stream is wanted (the Stream foreground is shown). Wanted, it runs whenever it may: in HUD
 * mode, the unit awake, no pull or search running, no Wi-Fi set-up and no update; while it may not, its message says
 * why and it tries again by itself. While it runs a pull and a search are refused. Returns at once; any task
 */
void kestrel_stream_set(bool wanted);

/**
 * @brief Let the stream run in phone mode too: connected to the Kestrel picked, as the phone app is. A pull, a search
 * or any other job is then not refused while it runs: the stream gives the radio up for it and comes back after it.
 * Off unless a device asks for it at start (the planning station, ADR-035)
 */
void kestrel_stream_as_phone(bool allowed);

/**
 * @brief The unit goes idle (true) or wakes (false): Bluetooth is off while idle, and a wanted stream starts again at
 * the wake. Going idle, it returns once Bluetooth is off; not with the LVGL lock held
 */
void kestrel_stream_suspend(bool suspended);

/** @brief A copy of the stream's state and last reading; callable from any task */
kestrel_stream_t kestrel_stream_get(void);

/** @brief The clock of kestrel_stream_t.reading_ms, in ms */
uint32_t kestrel_stream_now_ms(void);

/** @brief Phone mode: search for Kestrels for a few seconds; the status lists what was found. Returns at once */
esp_err_t kestrel_request_search(void);

/** @brief Phone mode: pull from the `index`th Kestrel the last search found from now on; saves the choice */
esp_err_t kestrel_choose(int index);

/**
 * @brief Call after changing kestrel_settings: a running pull or search started with other settings (the mode, or for
 * a pull the picked Kestrel) ends at once, its status saying it was cancelled
 */
void kestrel_settings_changed(void);

/** @brief A copy of the status; callable from any task */
kestrel_status_t kestrel_get_status(void);

/** @brief The name this unit advertises as a HUD, "HUD-" and 7 digits from its Bluetooth address */
void kestrel_hud_name(char * buf, size_t size);

const char * kestrel_phase_name(kestrel_phase_t phase);

#endif  // KESTREL_SERVICE_H_
