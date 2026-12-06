# ADR-023 progress

## Set up (2026-12-06)

- **The unit:** the turret unit (`owmc-8626470`), updated over the air with the worktree's `scripts/ota_host.py --force --importance 1`.
- **The branch** starts from `main` after ADR-022 and ADR-024 were merged.

## Step 1a: a build with and without the resolver

- **`components/resolver`:** the interface (`resolver.h`: a rifle as the Kestrel sends it, the weather and one shot in; the holds out, signed as the Kestrel sends them, so the dope card takes them as it takes a Pull) and the stand-in (`resolver_none.c`), compiled only when `OWMC_RESOLVER_DIR` is not set.
- **The switch:** the project's `CMakeLists.txt` reads `OWMC_RESOLVER_DIR`. Set, it must name a component folder called `resolver_impl` (otherwise the configure step stops with that message); the folder is added as a component, main requires it, and the version gains `+resolver`. The configure step prints `Building WITH the resolver` or `Building without the resolver`. A changed variable needs `idf.py reconfigure` (AGENTS.md).
- **A line at boot:** `App: Resolver: present` or `not in this build`. It is logged before the Wi-Fi log starts, so it is read on the USB console.
- **Builds:** without the variable, `components/resolver` builds `resolver_none.c` and no warning comes from our code (11 from ESP-IDF's FreeRTOS, as on main); `dependencies.lock` unchanged. With it, the configure step printed `Building WITH the resolver, version v1.4.1-36-g0586cd9-dirty+resolver` and `resolver_impl` was built and linked. In that build `components/resolver` compiles nothing, so the link itself shows the computing part is in.
- **The version is cut to 31 characters.** An app image holds 31 characters of version; `v1.4.1-36-g0586cd9-dirty+resolver` is 33, so the image holds `v1.4.1-36-g0586cd9-dirty+resolv`. A build from a clean tree fits whole (`v1.4.1-36-g0586cd9+resolver`, 27).
- **Found on the unit: the local update host declared a version the image does not hold.** `ota_host.py` put the build's full version in the manifest; the unit reads the manifest's version into 32 bytes, refused it (`Failed to extract version`) and fell back to GitHub. The host now declares the version the image itself holds (its app description), which is what the unit compares after the download. Units in the field keep their 32-byte field, so the fix is on the host's side.
- **On the unit:** offered as an important update, installed, restarted. `rc_run.py find` shows `owmc-8626470.local 192.168.2.110 v1.4.1-36-g0586cd9-dirty+resolv`; `lastreset reason=SW uptime_s=42`.

Not yet: a build without the resolver on a unit. It differs from main only by the stand-in, which nothing calls but the boot line; it is checked on a unit once the stage card exists (step 1c), where the two builds differ.
