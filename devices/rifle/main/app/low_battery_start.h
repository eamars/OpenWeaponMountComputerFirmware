#ifndef LOW_BATTERY_START_H_
#define LOW_BATTERY_START_H_

#ifdef __cplusplus
extern "C" {
#endif

// Whether a nearly flat unit starts after a power-on (ADR-034, boards 34.1 and 34.2): a press starts it from 10%; on
// a charger it waits on the boot screen and starts by itself at 30%; on its battery under 10% it stays off

typedef enum {
    LOW_BATTERY_START_GO,           // start as always
    LOW_BATTERY_START_WAIT,         // on a charger: wait on the boot screen for a press from 10%, or for 30%
    LOW_BATTERY_START_TOO_FLAT,     // on its battery under 10%: say so, then power off
} low_battery_start_e;

/** @brief After the PMIC, before the display: what this start does. Main task. */
low_battery_start_e low_battery_start_decide(void);

/**
 * @brief After the display, for WAIT or TOO_FLAT: wait until the unit may start, then the boot screen goes on to
 * start it; or power the unit off and never return. Main task.
 */
void low_battery_start_run(low_battery_start_e decision);

#ifdef __cplusplus
}
#endif

#endif  // LOW_BATTERY_START_H_
