/* The SD card started, for the station and its loader alike. */
#pragma once

#include "esp_err.h"

/* The card up and its files at BSP_SD_MOUNT_POINT, whatever it was left doing by a restart; an error with no card */
esp_err_t st_sd_start(void);
