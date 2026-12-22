/* The pictures of the screen before the first page (st_start.h), read by the P4's own JPEG decoder */
#include <string.h>

#include "driver/jpeg_decode.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "st_start.h"

#define FILE_OF(name)                                          \
    extern const uint8_t name##_start[] asm("_binary_" #name "_jpg_start"); \
    extern const uint8_t name##_end[] asm("_binary_" #name "_jpg_end")
FILE_OF(standard_start);
FILE_OF(claude_start);
FILE_OF(claude_page);
FILE_OF(deepseek_start);
FILE_OF(deepseek_page);
#define OF(name) {name##_start, name##_end}

uint8_t *st_start_pixels(st_skin_t skin, st_start_picture_t which) {
    static const struct {
        const uint8_t *from, *end;
    } FILES[ST_SKINS][2] = {
        [ST_SKIN_STANDARD] = {OF(standard_start), OF(standard_start)},
        [ST_SKIN_CLAUDE] = {OF(claude_start), OF(claude_page)},
        [ST_SKIN_DEEPSEEK] = {OF(deepseek_start), OF(deepseek_page)},
    };
    const uint8_t *file = FILES[skin][which].from;
    const size_t len = (size_t)(FILES[skin][which].end - file), size = ST_W * ST_H * 3;
    const jpeg_decode_memory_alloc_cfg_t in = {.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER};
    const jpeg_decode_memory_alloc_cfg_t out = {.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER};
    size_t got_in = 0, got_out = 0;
    uint8_t *jpg = jpeg_alloc_decoder_mem(len, &in, &got_in), *px = jpeg_alloc_decoder_mem(size, &out, &got_out);
    jpeg_decoder_handle_t decoder = NULL;
    const jpeg_decode_engine_cfg_t engine = {.timeout_ms = 200};
    esp_err_t err = jpg && px ? jpeg_new_decoder_engine(&engine, &decoder) : ESP_ERR_NO_MEM;
    if (err == ESP_OK) {
        memcpy(jpg, file, len);
        const jpeg_decode_cfg_t cfg = {.output_format = JPEG_DECODE_OUT_FORMAT_RGB888,
                                       .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
                                       .conv_std = JPEG_YUV_RGB_CONV_STD_BT601};
        uint32_t made = 0;
        err = jpeg_decoder_process(decoder, &cfg, jpg, len, px, got_out, &made);
        jpeg_del_decoder_engine(decoder);
    }
    heap_caps_free(jpg);
    if (err != ESP_OK) {
        ESP_LOGE("st_start", "the start's picture is not read: %s", esp_err_to_name(err));
        heap_caps_free(px);
        return NULL;
    }
    return px;
}

void st_start_pixels_free(uint8_t *pixels) {
    heap_caps_free(pixels);
}
