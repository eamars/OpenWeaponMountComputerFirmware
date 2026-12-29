# xero

A Garmin Xero C1 Pro's sessions, read over Bluetooth
([ADR-040](../../../../docs/developments_plans/ADR-040-garmin_xero/README.md)):

- `xero_link`: the opening exchange, the list of sessions and a session's file. The service that connects, pairs and encrypts
  gives it a port of three functions (`devices/station/main/services/st_xero_esp.c`).
- `xero_session`: a session from its file, and what its shots say: average, spread, and what the average is sure to.

It is written from the owner's own
[interface document](https://github.com/eamars/garmin_connect_library) (`docs/ICD.md`, revision 0.8) and Garmin's public FIT
format. No code is taken from Garmin's app, nor from the open projects that read Garmin watches (their licence is not ours).

**It only reads.** It sends a Xero nothing but the opening's answers, "list" and "pull". Do not add the document's restricted or
forbidden messages: some delete sessions, and one resets the Xero to its factory settings.

Every file has the Xero's serial number in it. This component does not read it, and a real session is never put into this
repository.

`tools/xero/xero_check.py` runs it on a PC against a pretend Xero and made-up sessions.
