#ifndef WIFI_NETWORKS_H_
#define WIFI_NETWORKS_H_

#include <stdbool.h>
#include <stdint.h>
#include "wifi.h"

// Several networks, on a device that keeps them itself (wifi_port_keeps_networks; ADR-035, board 35.25): hearing them,
// joining one, going back to one it knows when that one is lost. Private to the service: wifi.c calls these on the
// service's task and nothing else does. On a device that does not, wifi_networks_on() is false and none of it runs.

/** @brief This device keeps its networks itself */
bool wifi_networks_on();

/** @brief The kept networks read, at the start, before the radio's station starts. False when there is none yet */
bool wifi_networks_load();

// What the radio reports, the service's events
void wifi_networks_started();                   // the station is up: join one it knows
void wifi_networks_dropped(uint8_t reason);     // WIFI_EVENT_STA_DISCONNECTED
void wifi_networks_addressed();                 // IP_EVENT_STA_GOT_IP
void wifi_networks_heard();                     // WIFI_EVENT_SCAN_DONE
void wifi_networks_timer();                     // the wait asked for with wifi_networks_wait() is over

// The phone's way, while it runs: the network it gave, how joining it went, and that it ended
void wifi_networks_phone_gives();
void wifi_networks_phone_joined();
void wifi_networks_phone_refused(bool password);
void wifi_networks_phone_ended();

/** @brief The Wi-Fi window ran out: whatever was under way is over */
void wifi_networks_expired();

/** @brief A request from another task (wifi_request_join and the others), as it was posted; freed here */
void wifi_networks_asked(void * ask);

// ---- What wifi.c does for it, on the service's task but the last ----------------------------------------------------

void wifi_set_state(wireless_state_e state);
void wifi_set_provisioned(bool provisioned);    // the flag, and what wifi_wait_for_provision() waits for
void wifi_new_window();                         // the time Wi-Fi may stay unconnected starts again, also after it ran out
void wifi_window_runs();                        // it starts, if it is not running: the network was lost
void wifi_networks_wait(uint32_t ms);           // wifi_networks_timer() after ms; 0: no more
esp_err_t wifi_phone_start();                   // the set-up SoftAP and its server
void wifi_phone_stop();
bool wifi_send_ask(void * ask);                 // any task: ask reaches wifi_networks_asked()

#endif  // WIFI_NETWORKS_H_
