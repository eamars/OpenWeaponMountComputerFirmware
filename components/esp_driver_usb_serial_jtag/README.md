# esp_driver_usb_serial_jtag (patched copy)

Copy of the ESP-IDF v6.1 component of the same name (`components/esp_driver_usb_serial_jtag`, without
`test_apps`). v6.1.1's component has the same source (only its `test_apps` changed; checked 2026-12-06), so the
copy serves v6.1.1 unchanged. A project component with an IDF component's name replaces the IDF one in the build.

One change, in `src/usb_serial_jtag_connection_monitor.c` (`usb_serial_jtag_sof_tick_hook`): the
"no SOF" tolerance (3 ticks) is refilled on every tick that sees a SOF while connected. Upstream (v5.5.2,
v6.1, v6.1.1, and master as of 2026-11-06) refills it only on a disconnected-to-connected transition, so after three
delayed FreeRTOS ticks every later delayed tick marks the port disconnected for one tick.
`usb_serial_jtag_write()` returns -1 for a write made in that tick and newlib drops the rest of the
`printf`: console lines and remote-control replies vanish with the host attached.
Measured 2026-11-06 on v5.5.2: about 10 lost lines and replies in the first 5 minutes of a `state_change`
run before the patch; none in 3,595 once-a-second lines over 1 h, or in 23 of 23 `stats` replies, after it.

When upgrading ESP-IDF: if the new release refills the tolerance while connected, delete this
directory; otherwise copy the new release's component here again and reapply the change (ADR-003 did this
for v6.1).
