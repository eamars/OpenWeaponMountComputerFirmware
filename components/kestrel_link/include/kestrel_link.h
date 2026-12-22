#ifndef KESTREL_LINK_H_
#define KESTREL_LINK_H_

// The Kestrel 5700 LiNK protocol, transport-free (kestrel_5700_connect_library, docs/ICD.md rev 1.18): HDLC
// framing with a CRC-16/X.25, packets, AES-128 link encryption and the authentication (either side), and the
// records this firmware reads, serves and takes. No BLE, no tasks, no allocation: the caller moves the bytes.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Packet types (ICD §4)
#define KL_TYPE_COMMAND  0
#define KL_TYPE_RESPONSE 3
#define KL_TYPE_ACK      4
#define KL_TYPE_NACK     5

// Opcodes this firmware sends or answers (ICD §6.1, §6.3, §14.2): reads and the authentication; as a meter for the
// Kestrel app (ADR-027 step 5) it also answers the app's reads and takes SetGun
#define KL_OP_GET_SERIAL            0x0006
#define KL_OP_GET_NAME              0x000a
#define KL_OP_EOD                   0x0012
#define KL_OP_REQUEST_AUTH          0x007e
#define KL_OP_AUTH_DATA             0x007f
#define KL_OP_GET_PRIVACY_STATUS    0x0081  // the phone link's first command; not on a HUD link
#define KL_OP_GET_SETTINGS          0x0084
#define KL_OP_ERASE_GUNS            0x0086  // from the app: a meter's guns; the unit keeps its rifles
#define KL_OP_SET_GUN               0x0088  // from the app: [u16 target][4 bytes], then the record (ICD §6.4)
#define KL_OP_GET_GUN               0x0087  // [u16 slot]; selects that gun on the Kestrel (ICD B-1): read only the
                                            // selected one
#define KL_OP_GET_ACTIVE_GUN        0x0094  // [00][u16 0]: the selected gun's slot (ICD §7.7, B-2)
#define KL_OP_SET_FULL_SOLN         0x008a  // the Kestrel's reply to CALC_FULL_SOLN
#define KL_OP_CALC_FULL_SOLN        0x0093  // only with the Target Card arguments [t][t][ff][00] (SAFE)
#define KL_OP_START_STOP_STREAMING  0x0092  // from the app: all-zero arguments, as it stops streaming
#define KL_OP_SET_WEZ               0x00d0  // from the app, after each gun it sends: the gun's WEZ setting (ICD §6.6)
#define KL_OP_GET_REMOTE_SOLN       0x00a0  // the live solution; args [type 0][counter] (SAFE, ICD §6.1)
#define KL_OP_SET_REMOTE_SOLN       0x00a1  // the Kestrel's reply to GET_REMOTE_SOLN
#define KL_OP_FREE_TO_COMMUNICATE   0x00a8  // the Kestrel's first frame on a HUD link

// NACK reasons (ICD §8)
#define KL_NACK_UNSUPPORTED         0x03    // no such command
#define KL_NACK_CHECKSUM            0x06    // a received record's checksum is wrong
#define KL_NACK_NOT_AVAILABLE       0x0a    // no function for it on this model
#define KL_NACK_REJECTED            0x0b    // index out of range, a failed check
#define KL_NACK_NO_SOLUTION         0x0c

#define KL_SETTINGS_GUN_TRANSFER    0
#define KL_SETTINGS_TGT_INFO        2
#define KL_SETTINGS_BAL_INFO        3
#define KL_TARGET_COUNT             10      // targets per Target Card sector

#define KL_PACKET_MAX               256     // largest packet this firmware handles (payload + 4)
#define KL_FRAME_MAX                (2 * (KL_PACKET_MAX + 32 + 2) + 2)  // escaped worst case, encrypted

// A decoded packet. `payload` points into the buffer it was parsed from
typedef struct {
    uint16_t type;
    uint16_t len;
    const uint8_t * payload;
} kl_packet_t;

// Turns a byte stream (BLE writes or indications, any chunking) into frame bodies with a good CRC
typedef struct {
    uint8_t body[KL_FRAME_MAX];
    size_t len;
    bool in_frame;
    bool escape;
    uint32_t bad_crc;       // frames dropped for their CRC
    uint32_t overflow;      // frames dropped for their size
} kl_deframer_t;

uint16_t kl_crc_x25(const uint8_t * data, size_t len);

void kl_deframer_reset(kl_deframer_t * d);
/**
 * @brief Feed one byte. Returns true when a frame ended with a good CRC: its body (CRC removed) is in d->body,
 * d->len bytes, valid until the next call.
 */
bool kl_deframer_push(kl_deframer_t * d, uint8_t byte);

/**
 * @brief Build a frame: the packet [type][len][payload], encrypted when `encrypted`, then CRC, escaping and flags.
 * @return the frame's length, or 0 when it does not fit in `out_size`
 */
size_t kl_build_frame(uint16_t type, const uint8_t * payload, uint16_t len, bool encrypted,
                      uint8_t * out, size_t out_size);

/**
 * @brief Parse a frame body: a cleartext packet, or (when `encrypted`) an AES-128-CBC body, decrypted in place.
 * @return ESP_OK with `packet` filled, or ESP_ERR_INVALID_SIZE / ESP_ERR_INVALID_RESPONSE
 */
esp_err_t kl_parse_body(uint8_t * body, size_t len, bool encrypted, kl_packet_t * packet);

/** @brief The host's proof for the Kestrel's 16-byte nonce: 36 bytes (ICD §5.3 step 9) */
esp_err_t kl_auth_response(const uint8_t nonce[16], uint8_t out[36]);

/** @brief True when the Kestrel's reply (at least 32 bytes) proves the key on our nonce (ICD §5.3 step 15) */
bool kl_auth_verify(const uint8_t * reply, size_t len, const uint8_t nonce[16]);

static inline uint16_t kl_u16(const uint8_t * p) {
    return (uint16_t) (p[0] | p[1] << 8);
}

// One Target Card target, from a SetFullSoln record (ICD §7.9). Holds as the Kestrel sends them: mil, negative
// elevation = up, negative windage = right
typedef struct {
    uint32_t range_cm;
    float elevation_mil;
    float wind1_mil;        // at WS1, the average wind
    float wind2_mil;        // at WS2, the maximum wind
} kl_target_t;

/** @brief Decode a SetFullSoln COMMAND payload (opcode included) */
esp_err_t kl_decode_full_solution(const kl_packet_t * packet, kl_target_t * target);

// The live solution for the Kestrel's present target, from a SetRemoteSoln record (ICD §7.8). Units are fixed
// whatever the Kestrel displays: metres, mil, m/s, degrees. Signs as the Kestrel sends them: negative elevation
// = up, negative windage = right. A value is NaN while it is being edited on the Kestrel
#define KL_GUN_NAME_SIZE 13
typedef struct {
    char gun[KL_GUN_NAME_SIZE];     // the selected gun profile's name
    float range_m;
    float direction_of_fire_deg;
    float elevation_mil;
    float wind1_mil;                // at wind_speed1, the average wind
    float wind2_mil;                // at wind_speed2, the maximum wind
    float wind_speed1_ms;
    float wind_speed2_ms;
    float wind_direction_deg;       // relative to the direction of fire
    // The rest of the solver's inputs (ICD §7.8 from offset 55); NaN when the record is too short to hold them
    float latitude_deg;
    float temperature_c;
    float pressure_hpa;             // station pressure
    float humidity_pct;
    float inclination_deg;
} kl_live_t;

/** @brief Decode a SetRemoteSoln COMMAND payload (opcode included) */
esp_err_t kl_decode_remote_solution(const kl_packet_t * packet, kl_live_t * live);

// A gun record (ICD §7.5): GetGun's three RESPONSE parts (219, 219 and 6 bytes) joined, each without its 2-byte
// header. The record's own checksum is in its last two bytes
#define KL_GUN_PARTS_SIZE (219 + 219 + 6)
#define KL_GUN_RECORD_SIZE 438

/**
 * @brief Join GetGun's RESPONSE parts, as received one after the other, into the record
 * @return ESP_OK, or ESP_ERR_INVALID_RESPONSE when they are not parts 0, 1 and 2 of the expected sizes
 */
esp_err_t kl_join_gun_record(const uint8_t * parts, size_t len, uint8_t record[KL_GUN_RECORD_SIZE]);

/**
 * @brief Split a record into GetGun's three RESPONSE parts, each with its 2-byte header, for slot `slot` (the
 * record's own slot field is set to it; its checksum does not cover the field)
 */
void kl_split_gun_record(const uint8_t record[KL_GUN_RECORD_SIZE], uint16_t slot, uint8_t parts[KL_GUN_PARTS_SIZE]);

// A gun sent with SetGun (ICD §6.4 0x0088) comes in RESPONSE parts, each led by its 2-byte part number, in one of
// two forms. The long: three parts of 219, 219 and 28 bytes, together the 430 record bytes, 28 bytes the app adds,
// and a CRC-16/MCRF4XX over both (2026-12-03). The short: two parts, together the 430 record bytes and a
// CRC-16/MCRF4XX over them (2026-12-12)
#define KL_GUN_UPLOAD_SIZE (217 + 217 + 26)
#define KL_GUN_UPLOAD_SHORT_SIZE (430 + 2)

/**
 * @brief The record a gun sent with SetGun is kept as: as GetGun gives it, slot 0, its checksum worked out
 * @param upload the parts joined, each without its 2-byte header: either form
 * @return ESP_OK, ESP_ERR_INVALID_SIZE, or ESP_ERR_INVALID_CRC when the upload's checksum is wrong
 */
esp_err_t kl_gun_record_from_upload(const uint8_t * upload, size_t len, uint8_t record[KL_GUN_RECORD_SIZE]);

/** @brief Another muzzle velocity in a gun record, m/s, its checksum worked out again: a record to solve with */
void kl_gun_record_set_velocity(uint8_t record[KL_GUN_RECORD_SIZE], float velocity_ms);

/** @brief Check the framing, CRC and crypto against the ICD's test vectors; logs and returns the result */
esp_err_t kl_self_test(void);

#ifdef __cplusplus
}
#endif

#endif  // KESTREL_LINK_H_
