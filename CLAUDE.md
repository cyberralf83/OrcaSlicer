@AGENTS.md

# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.
Line 1 above is upstream's entire CLAUDE.md - keep it first so upstream's own edits to this file merge
instead of conflicting (it has conflicted twice: merges 62d7904b39 and 835c044c67). Fork content goes
below it.

## Overview

OrcaSlicer is an open-source 3D slicer application forked from Bambu Studio. Built with C++17, wxWidgets GUI, and CMake. The codebase is 500k+ lines across core slicing engine (`src/libslic3r/`), GUI (`src/slic3r/GUI/`), and bundled dependencies (`deps_src/`).

## This Fork

- Tracks upstream OrcaSlicer (`SoftFever/OrcaSlicer`) nightly builds, merged every few days
- Custom code is limited to nine fork features plus the CI workflows to build them:
  1. **Bambu Connect export plugin** (see below)
  2. **Minimum Chute Flush** — `minimal_chute_flush_length` (see below)
  3. **Seam hide at part interface** — `seam_hide_at_interface`, `seam_interface_depth`, `seam_interface_skip_bottom_layers`; decision logic in `SeamPlacerImpl::seam_point_is_embedded_enough` (SeamPlacer.cpp/hpp)
  4. **Flush-into-infill minimum layer** — `flush_into_infill_min_layer` gate in `ToolOrdering.cpp` (+ PrintConfig/Preset/PrintObject/Tab/ConfigManipulation/GUI_Factories)
  5. **Interlocking beam controls** — `interlocking_boundary_avoidance_z`, `interlocking_beam_bidirectional`, `interlocking_beam_skip_layers`, `interlocking_beam_group_count`, `interlocking_beam_gap` in `Feature/Interlocking/InterlockingGenerator.cpp/hpp`
  6. **BBL prime volume** — `FORK(bbl-prime-volume)`: the Type1 tower primes with `prime_volume` again on single-nozzle Bambu Lab printers (see below)
  7. **Gap fill override** — `FORK(gap-fill-override)`: `gap_fill_target_override`, a per-part override of upstream's `gap_fill_target` with extra "top only" / "bottom only" choices (see below)
  8. **Per-part fill settings** — `FORK(per-part-fill-settings)`: makes upstream's per-part `small_area_infill_flow_compensation` and `filter_out_gap_fill` actually apply per part (see below)
  9. **Per-part wall generator** — `FORK(per-part-wall-generator)`: `wall_generator_override`, a per-part override of upstream's object level `wall_generator` (see below)
- **Do NOT make changes unrelated to these features**
- Keep the diff from upstream as minimal as possible. Fork-only tests go in `tests/libslic3r/test_config_fork.cpp` (registered in that suite's CMakeLists.txt), NEVER in upstream-owned test files — upstream test files must stay byte-identical to upstream so scheduled merges don't conflict. Same rule for `AGENTS.md`: it is upstream's file; fork context lives only in `CLAUDE.md`.
- **Prefer append-only fork changes over in-place edits of upstream lines, and leave at least one unchanged line of separation.** Measured with `git merge-file`: a fork block with **zero** unchanged lines between it and the line upstream edits still conflicts; **one** separator line merges cleanly. So "I didn't touch upstream's line" is necessary but NOT sufficient — a mid-list insertion pressed against upstream's terminating line buys nothing. When a fork feature must change upstream behaviour, leave upstream's statement byte-identical and add a marked `// FORK(<feature>):` block that overrides the result, with a blank line or comment between them.
- **The separator must be an upstream line that already exists. A blank line you add is part of your insertion, not a separator.** Live example (2026-11-05, upstream `1c9f6f9318`): the `FORK(bbl-prime-volume)` block in `_make_wipe_tower` was written as `}` / blank / block / blank / `plan_toolchange(...)`. Upstream had only one blank line there, so git counted the second one as fork-owned and pressed the block against `plan_toolchange`, which upstream then edited. Fix: start the block right after upstream's `}` with no blank line, so upstream's own blank line stays unchanged below it. An insertion always touches the upstream line above and the one below; make both lines that never change (`}`, an existing blank line, `namespace`). Check with `.github/scripts/fork_merge_risk.py [-- <file>...]` (needs the `upstream-nightly` tag fetched). It simulates an upstream edit to each neighbouring line and lists the ones that would conflict. Run it on any fork change before committing. A new entry against a code statement means the block should move.
- **GUI toggles for fork options live in `fork_toggle_print_fff_options()`** at the top of `ConfigManipulation.cpp`, called from one line in `toggle_print_fff_options()`. Never add a fork key to an upstream toggle list or next to upstream toggle lines: upstream rewrote every line there in #16657 and each inline fork line conflicted. Exception: the `FORK(bbl-prime-volume)` override stays next to upstream's `prime_volume` line because it must run after it.
- **A clean merge at an override site is a hazard signal, not a success.** The further a fork override sits from the upstream statement it overrides, the more silently it survives upstream rewriting, deleting, or gating that statement. Live example: upstream's `8dfc7a14b9`/`32f82b64e7` changed the BBL default-button rule to `is_bbl_vendor() || use_printer_agents`; both merge clean and the fork's override discards the new rule for BBL with no signal. Prefer a pinning test over a comment where the divergence would matter.
- **Measuring upstream churn: `git log -L`, `git log -- <file>` and `git blame` are UNRELIABLE in this repo without `--full-history`.** Upstream carries a parentless root commit `3bee58fcab` (2026-07-06) that "adds" all 4.3M lines of every file, which terminates default history simplification. `git log --oneline upstream-nightly -- src/slic3r/GUI/GLToolbar.cpp` returns **1** commit; with `--full-history` it returns **485**. Always pass `--full-history`, and prefer `-G'<pattern>' --full-history` over line-range logs. An earlier churn table built without this was entirely artifact and led to the wrong files being restructured.
- **What has actually caused conflicts** (census of 96 upstream merges: 86 clean, 10 conflicted): merge *topology* (one event, 88 files, caused by committing partial/unresolved merges — never do that, `git merge --abort` instead); upstream-owned meta files the fork rewrote (6 events: `CLAUDE.md`, `AGENTS.md`, `.gitignore`); fork tests inside upstream test files (3 events, fixed); fork insertions *adjacent* to upstream edits (4 events, invisible to any deletion-count metric); in-place line rewrites (2 events). Prioritise accordingly — deletion count is a poor proxy for conflict risk.
- **GitHub fork:** `cyberralf83/OrcaSlicer`, branch `nightly-builds-with-bc`
- Always use `-R cyberralf83/OrcaSlicer` with `gh` CLI commands (workflows, issues, PRs, etc.)
- `.gitignore` carries a few fork-only entries appended after upstream's

### Bambu Connect Plugin

Adds a "Send to BC" button for BBL printers that exports the sliced file and opens it in Bambu Connect via the `bambu-connect://` URL scheme. The custom code touches these files (relative to upstream):

- `src/slic3r/GUI/GLToolbar.cpp/hpp` - Declares/defines `EVT_GLTOOLBAR_SEND_BAMBU_CONNECT` event
- `src/slic3r/GUI/MainFrame.cpp/hpp` - Adds `eSendBambuConnect = 10` to `PrintSelectType` enum, "Send to BC" button label, dropdown menu entry, enable/disable logic, and event dispatch
- `src/slic3r/GUI/Plater.cpp` - Implements `on_action_send_bamcu_conect()` handler: calls `send_gcode()`, gets the 3MF path, URL-encodes parameters, and launches `bambu-connect://import-file?path=...&name=...&version=1.0.0` via `wxLaunchDefaultBrowser`. Also sets default print button to `eSendBambuConnect` for BBL printers.

Flow: Slice -> "Send to BC" button -> export 3MF -> URL-encode path/name -> open `bambu-connect://` URL scheme

### Minimum Chute Flush feature (`minimal_chute_flush_length`)

A custom fork feature (beyond the Bambu Connect plugin) that enforces a **minimum droppable chute "poop"** on BBL AMS colour changes. Process-scoped (Print Settings preset, "Flush options" optgroup), BBL-only, `coFloat` in **mm of filament feed**, default `0` = off. Touches `PrintConfig.cpp/hpp`, `Preset.cpp` (whitelist: in `s_Preset_print_options`), `GCode.cpp`, `Print.cpp` (invalidation), `Tab.cpp`, `ConfigManipulation.cpp`, `Plater.cpp`.

**Why it exists — the starvation regime stock Orca does NOT cover.** On BBL the chute purge volume is decided in `GCode.cpp` (~line 1159), where upstream's line is left byte-identical and the fork raises the result afterwards:
```cpp
float purge_volume = tcr.purge_volume < EPSILON ? 0 : std::max(tcr.purge_volume, g_min_purge_volume); // upstream
// FORK(min-chute-flush):
if (is_real_toolchange && min_chute_purge > EPSILON && gcodegen.is_BBL_Printer())
    purge_volume = std::max({purge_volume, min_chute_purge, g_min_purge_volume});
```
- `g_min_purge_volume = 100.f` (GCode.cpp:94) is the **upstream** Bambu floor (committed 2022, present in stock Orca) — NOT fork code. In upstream's line it applies only in the `≥ EPSILON` branch.
- `min_chute_purge = minimal_chute_flush_length × filament_area` (1.75 mm filament ⇒ `area ≈ 2.405 mm³/mm`).
- `is_real_toolchange = tcr.is_tool_change && tcr.initial_tool != tcr.new_tool`.
- The override is equivalent to the earlier in-place rewrite of upstream's line, case for case; it was restructured purely to stop conflicting on nightly merges.

**Flush-into-infill** (`mark_wiping_extrusions`, ToolOrdering.cpp) diverts purge into object infill *first*, shrinking `tcr.purge_volume`. When it absorbs ~everything, `tcr.purge_volume < EPSILON` → with the feature **off** the top branch returns **`0.f`** — the 100 mm³ floor is **bypassed, not applied**. Result: no real poop, only ooze/stringing (a thin ~30–40 mm × ~0.4 mm wisp ≈ 4–5 mm³) that clings to the nozzle instead of dropping. This is the real-world failure that motivated the feature; the feature is the **only** path that lifts those bypassed-to-0 changes back to a droppable ≥100 mm³ coil.

**Behaviour (three regimes; counterintuitive, by design — not a bug):**
- **0 mm = off:** absorbed changes emit 0 at the chute (lowest waste, but the sticky/non-drop case).
- **~1–41.6 mm = dead zone:** `min_chute_purge < 100`, so `max(setting, 100) = 100` regardless — every value gives the same result. (Below `100/area ≈ 41.6 mm` the slider appears stuck; first nonzero step still flips absorbed changes 0→100 mm³, a visible jump.)
- **> ~41.6 mm = real scaling:** `min_chute_purge` clears 100 and raises EVERY real colour change linearly (~2.4 mm³/mm).
- No value lands a chute purge **between 1 and 99 mm³** on a real change — the hardcoded 100 mm³ floor forbids it. To allow an intermediate droppable poop, the chute path would need to use the user's value as its own floor and bypass `g_min_purge_volume` (do NOT lower `g_min_purge_volume` globally — it floors normal colour-flush purge everywhere).

**Units/intuition:** report chute purge as VOLUME (mm³) or MASS (~0.12 g PLA per 100 mm³). The real ~100 mm³ poop is a ~2 mm-thick coil ~30 mm long with a thin drawn tail — NOT a clean 0.4 mm thread (100 mm³ as a 0.4 mm thread would be ~796 mm, which never physically forms). To inspect per-change chute volumes, slice headless and sum `G1 E` between `; FLUSH_START`/`; FLUSH_END`.


### BBL prime volume (`FORK(bbl-prime-volume)`)

Upstream `407c78fb30` (PR #14800, H2C carousel, 2026-07) made the Type1 tower prime every tool change with
the per-filament `filament_prime_volume` (no GUI field; 30 mm³ in Bambu filament presets) instead of the
process `prime_volume`, for every printer. `da2934d02a` had deliberately kept `prime_volume`, and v2.4.x
uses it. Then upstream's BBL profile sync `edc2f8bf90` (2026-09) dropped `purge_in_prime_tower: 0` (#7808),
which hides the Prime volume row on BBL. The fork restores both on Bambu Lab printers without a multi-nozzle
extruder (all but H2C), keeping upstream behaviour for H2C and non-BBL Type1 (Qidi, also required to keep
upstream's `test_wipe_tower_estimate.cpp` green).
- Rule: `src/libslic3r/GCode/ForkPrimeVolume.hpp` (fork-owned header) — `fork_bbl_prime_volume_applies(is_bbl, extruder_max_nozzle_count)`.
- Call sites, each a marked block after upstream's untouched lines: `GCode/PurgeTower.cpp` (`Type1PurgeTower::build`, `wipe_volume_ec`; upstream moved the tower build out of `Print.cpp` in #18586), `GCode/WipeTowerEstimate.cpp` (after the Type1 purge loop), `GUI/ConfigManipulation.cpp` (re-show the `prime_volume` row).
- `extruder_max_nozzle_count` is nullable: read it as `ConfigOptionVector<int>`, never `ConfigOptionInts` (that cast always fails).
- Default `prime_volume` is 45 mm³ (no BBL process profile sets it), so untouched projects get larger towers than nightly's 30 — same as v2.4.x.
- Tests: `[BblPrimeVolume]` in `test_config_fork.cpp`. The generated tower can only be verified by slicing (prime_volume P after the fix == every filament_prime_volume P before it, byte for byte).
- Docs: `docs/superpowers/specs/2026-10-01-bbl-prime-volume-regression-design.md`, plan + review alongside. Drop the fork blocks once upstream fixes both the tower and the estimate.

### Gap fill override (`FORK(gap-fill-override)`)

Upstream's "Apply gap fill" (`gap_fill_target`: everywhere / top and bottom / nowhere) is a `PrintObjectConfig` option, so it
cannot be set on a part or modifier. The fork leaves it untouched and adds `gap_fill_target_override`, a `PrintRegionConfig`
enum (`ForkGapFillOverride`: `inherit` default, `everywhere`, `topbottom`, `top`, `bottom`, `nowhere`). Region level makes it
settable per object, part, modifier and layer range with no GUI plumbing (`TabPrintPart` takes every region key). On `inherit`
upstream's option decides, so untouched projects slice as upstream does.
- Rule: `src/libslic3r/Fill/ForkGapFill.hpp` (fork-owned header) — `fork_gap_fill_decision(override, surface_type)` returns Inherit / Allow / Deny. `topbottom` is upstream's rule (`!= stInternalSolid`); `top` is `stTop`; `bottom` is `stBottom` or `stBottomBridge`.
- `Fill/FillBase.cpp` (`Fill::_create_gap_fill`): a marked block right above upstream's `gap_fill_target` check. Deny returns; the block's last line is `if (decision == Inherit)` and guards upstream's untouched `if`, so nothing may come between them. A clean merge there needs a look.
- `Fill/Fill.cpp` (`group_fills`): `SurfaceFillParams::fork_gap_fill` holds the decision and is compared in `operator<` only (surfaces are grouped with a `std::set`; `operator==` is not used for grouping and is left as upstream's). Without it, solid areas of two parts that otherwise match are merged into one fill and the first part's choice wins. It is non-zero only when density is 100% and the role is not a bridge (bridges are never gap filled), so sparse infill and bridges still merge across parts; it is assigned for every surface because `params` is reused across the loop.
- Also: `PrintConfig.cpp/hpp`, `Preset.cpp` (fork appender), `Tab.cpp` (row under "Apply gap fill"), `GUI/CalibFlowRate.cpp` (moved out of `Plater.cpp` by upstream #18251; flow-rate calibration forces `gap_fill_target` to nowhere on its objects; the fork line resets the override to inherit there so a preset override cannot bring gap fill back). No invalidation entry: like `gap_fill_target` it falls into the "invalidate all steps" default of `PrintObject::invalidate_state_by_config_options`.
- Projects that store `top` / `bottom` (or any override) lose it in stock Orca, which does not know the key.
- GUI: `ConfigManipulation.cpp` (`fork_toggle_print_fff_options`: greyed out without infill or shells, as `gap_fill_target` is) and `GUI_Factories.cpp` (a start-up appender adds it to `PART_CATEGORY_SETTINGS["Strength"]`, so upstream's initializer stays untouched).
- Tests: `[GapFillOverride]` in `test_config_fork.cpp` (registration, value names, decision table), which CI does not run. The generated gap fill is pinned by `.github/scripts/fork_smoke_test.sh` (see CI Workflows): this is the pinning test for the `FillBase.cpp` override site.

### Per-part fill settings (`FORK(per-part-fill-settings)`)

`small_area_infill_flow_compensation` (SAFC) and `filter_out_gap_fill` are `PrintRegionConfig` options, so upstream's GUI offers
them on every part, modifier and layer range, but they did not apply per part. Measured on the 2026-11-25 nightly: parts that
differ only in one of them shared one solid fill, and every part got the value of the **lowest-numbered region** (so switching
SAFC off on the first part also switched it off on an untouched second part; a modifier's value was always ignored). The fork
adds no option, it makes upstream's two apply.
- `Fill/Fill.cpp` (`group_fills`): `SurfaceFillParams::fork_safc` and `fork_filter_out_gap_fill`, next to `fork_gap_fill` and compared in `operator<` the same way. `group_fills` merges surfaces of regions whose `SurfaceFillParams` compare equal into one `SurfaceFill` owned by the first region; its extrusions are stored in that region's `fills` and `GCode::extrude_infill` applies that region's config before extruding, which is what `GCode::_needSAFC` reads. The gap filter is read from `params.config`, also the first region's.
- The keys are neutral where the option cannot matter, to avoid splitting fills for nothing: `fork_safc` only for `erSolidInfill` / `erTopSolidInfill` / `erBottomSurface` (the roles `SmallAreaInfillFlowCompensator::modify_flow` touches), the filter only for full density non-bridge fills. In `group_fills` use the role, not `is_bridge(...)`: a local `bool is_bridge` shadows the function there.
- `GCode.cpp` (`_do_export`): upstream creates the compensator only when the default region has SAFC on; the fork block below it creates it when any region has.
- Not changed: `small_area_infill_flow_compensation_model` stays print-wide, and its GUI row stays greyed out unless the global checkbox is on (upstream's toggle runs after `fork_toggle_print_fff_options`); the default model applies to a part that turns SAFC on by itself.
- Cost: touching parts with different values no longer share one solid fill, the lines stop at the part boundary.
- Tests: `fork_smoke_test.sh` (filament of the right part vs the left, and gap fill per part). Plan and review: `docs/superpowers/plans/2026-11-25-per-part-small-area-flow-compensation.md`. Drop the blocks if upstream adds both options to `SurfaceFillParams` and fixes the compensator creation.

### Per-part wall generator (`FORK(per-part-wall-generator)`)

Upstream's "Wall generator" (`wall_generator`: classic / Arachne) is a `PrintObjectConfig` option, so every part of an object
gets the same generator. The fork leaves it untouched and adds `wall_generator_override`, a `PrintRegionConfig` enum
(`ForkWallGeneratorOverride`: `inherit` default, `classic`, `arachne`), settable per object, part, modifier and layer range. On
`inherit` upstream's option decides, so untouched projects slice as upstream does. Meant for parts of different filaments.
- Rule: `src/libslic3r/ForkWallGenerator.hpp` (fork-owned header) — `fork_wall_generator_is_arachne(object_config, region_config)` (what a region asks for), `fork_region_uses_arachne(..., spiral_mode)` (what it gets: spiral vase forces classic, as upstream), `fork_layer_uses_arachne(layer)`, `fork_layer_has_wall_generator_override(layer)`, `fork_printable_slices_overridden(...)`.
- These are the only three places the engine reads `wall_generator`; if upstream adds a fourth, it needs a fork block too:
  - `LayerRegion.cpp` (`LayerRegion::make_perimeters`): the dispatch. A marked block right above upstream's `if (... wall_generator ...) process_arachne(); else process_classic();`. Its last line is `} else` and guards upstream's untouched `if`, so nothing may come between them (same construction as the gap fill override in `FillBase.cpp`). A clean merge there needs a look.
  - `LayerRegion.cpp`, a few lines above: upstream's `PerimeterGenerator::printable_slices` filters the layer below by the object's generator. Where any region of that layer has an override, the fork block replaces the result with the lower limit of the two generators (never drops a sliver that was printed).
  - `GCode/SeamPlacer.cpp` (`layer_shift_measurement`): the line after upstream's `measurement.arachne = ...` sets it when any region on the layer is Arachne. Approximation, Precise Seam modifiers only: on a mixed layer classic loops get Arachne's wider accepted depth range and fuzzy window, and a narrow classic loop uses the region's nominal width instead of its own where it is not measured.
- `Layer.cpp` (`Layer::make_perimeters`): regions that `is_perimeter_compatible` accepts are merged and walled by one of them. Different wall filaments already keep parts apart; the fork's `continue` does it for parts that share a filament but not a generator. Without it the first part's generator wins silently.
- Stays object-wide: the Arachne tuning values (`wall_transition_*`, `min_bead_width`, `min_feature_size`, ...). An Arachne part uses the object's values; their GUI rows stay greyed out while the global generator is classic, the stored values still apply. Likewise `detect_thin_wall` stays greyed out under global Arachne though a classic part reads it.
- A classic part ignores the fuzzy skin mode and always displaces (upstream's classic path never reads the mode); upstream's dialog that ties the Extrusion / Combined modes to Arachne only knows `wall_generator`.
- GUI: `Tab.cpp` (last row of the "Wall generator" group), `GUI_Factories.cpp` (fork appender adds it to `PART_CATEGORY_SETTINGS["Quality"]`), `ConfigManipulation.cpp` (`fork_toggle_print_fff_options` hides the row in the global process settings, where it would do nothing `wall_generator` does not; the engine still honours it there, which the smoke test uses). Also `PrintConfig.cpp/hpp`, `Preset.cpp` (fork appender). No invalidation entry: it falls into the "invalidate all steps" default.
- Projects that store an override lose it in stock Orca, which does not know the key.
- Tests: `[WallGeneratorOverride]` in `test_config_fork.cpp` (registration, value names, decision table), which CI does not run. `fork_smoke_test.sh` pins the dispatch and the same-filament guard: classic walls leave gap fill in the tip of the wedge on every layer whatever "Apply gap fill" says, Arachne leaves none. The layer-below filter, the seam placer line and spiral vase are not pinned (spiral vase gives the same output for both generators on that model). Plan and reviews: `docs/superpowers/plans/2026-11-28-per-part-wall-generator.md`.

### CI Workflows

Two macOS workflows, both producing signed + notarized DMGs published to the `nightly-mac-arm64` GitHub release:

**`.github/workflows/build4mac.yml`** — cloud-only build, the source of truth.
- Manual trigger only (scheduled cron temporarily disabled — commented out, easy to restore; the schedule has been moved to `build4mac_local.yml`)
- Fetches and merges upstream `nightly-builds` tag into `nightly-builds-with-bc` branch
- Builds macOS ARM64 on `macos-14` using `build_release_macos.sh`
- Creates a DMG and publishes the release

**`.github/workflows/build4mac_local.yml`** — runs on schedule (every 4 days at 2 AM UTC) or manual trigger; routes to a self-hosted Mac ARM64 runner if one is online + idle, otherwise falls back to `macos-14`. Same final output as the cloud workflow. The `pick-runner` job probes `repos/cyberralf83/OrcaSlicer/actions/runners` via `PAT_TOKEN`. Cache is split into `actions/cache/restore` + `actions/cache/save@v4` with `if: always()` so the 1-hour deps build is preserved even if a later step fails.

**`Fork smoke test` step (both workflows, right after `Build OrcaSlicer`):** runs `.github/scripts/fork_smoke_test.sh <binary>`, which slices a generated wedge headless (standalone presets, no profile bundle) and fails the build, before signing, when a fork feature no longer changes the output. Today it covers the gap fill override, globally and per part, per-part flow compensation and tiny-gap filter, and the wall generator override, globally and per part (it builds a two-part 3MF with `--assemble --export-3mf` and writes the per-part key into `Metadata/model_settings.config`). The expected layers are exact, so an upstream change to gap fill itself also fails it: the first two cases ("stock") tell that apart from a broken override. Run it locally against any built or downloaded app; add a case when adding a fork feature whose effect shows in G-code.

**The `Fetch and merge upstream nightly-builds` step is identical in both workflows — keep them in sync.** Its contract:
- Never auto-resolves (an earlier `git checkout --ours` version silently discarded upstream code and still went green). On conflict it writes a job summary (conflicted files, hunk counts, the upstream commits that touched them, resolve commands), then **falls back to the newest upstream first-parent commit that merges cleanly** (binary search with `git merge-tree`), merges and pushes that, and the build ships. If nothing newer merges cleanly it builds the branch as-is. Either way the `upstream-conflict` job turns the run red until a human resolves the conflict, so the DMG keeps tracking upstream as far as it can without the conflict going unnoticed.
- Verifies the fork's feature markers (`eSendBambuConnect`, `EVT_GLTOOLBAR_SEND_BAMBU_CONNECT`, `on_action_send_bamcu_conect`, `minimal_chute_flush_length`, `seam_hide_at_interface`, `flush_into_infill_min_layer`, `interlocking_beam_bidirectional`, `fork_bbl_prime_volume_applies`, `gap_fill_target_override`, `fork_gap_fill_decision`, `fork_safc`, `per-part-fill-settings`, `wall_generator_override`, `fork_region_uses_arachne`, `fork_wall_generator_is_arachne`, `fork_layer_uses_arachne`) still exist in the merged tree before committing — a clean merge that drops fork code is aborted too. Add a marker here when adding a fork feature.
- Retries the upstream tag fetch (3×) so a network blip doesn't kill the build, clears a stale `MERGE_HEAD` left by a killed run on the self-hosted runner, and redoes the merge on top of the new tip if the push races another push (3 rounds).

### Self-hosted runner setup (Mac ARM64)

The runner lives at `/Users/michael/GitHub/self-hosted-runner-environment/orca-runner/`, registered as `Michaels-Mac-Studio-orca` with labels `[self-hosted, macOS, ARM64]`. It's per-repo (self-hosted runners on personal GitHub accounts can't be org/account-scoped).

**One-time host setup that the workflow itself cannot do:**

1. **Apple Developer ID intermediates → System.keychain.** macOS cloud runners get this from bundled Xcode; a Command-Line-Tools-only Mac does not. Without these in System.keychain, `codesign` returns `errSecInternalComponent` with "unable to build chain to self-signed root" — even with the intermediates imported into a temp keychain via the workflow (codesign on macOS 26.x Tahoe ignores user-domain keychains for chain validation). Fix:
   ```
   curl -fsSL -o /tmp/DeveloperIDCA.cer   https://www.apple.com/certificateauthority/DeveloperIDCA.cer
   curl -fsSL -o /tmp/DeveloperIDG2CA.cer https://www.apple.com/certificateauthority/DeveloperIDG2CA.cer
   sudo security add-certificates -k /Library/Keychains/System.keychain \
     /tmp/DeveloperIDCA.cer /tmp/DeveloperIDG2CA.cer
   ```
   G1 expires Feb 2027, G2 expires Sep 2031. Re-install when refreshed.

2. **git-lfs.** Required by `actions/checkout@v5` with `lfs: true`. Cloud `macos-14` ships it; CLT does not. `brew install git-lfs && git lfs install`.

3. **Full Xcode is NOT required.** Command Line Tools is sufficient for the deps build and the OrcaSlicer build. The workflow's "Free disk space" step (which wipes other Xcode installs on cloud) is gated by `if: runner.environment == 'github-hosted'`, so the runner Mac's `/Applications/Xcode_*.app` is never touched.

**Repo secrets used by the sign + notarize step** (already configured for the cloud workflow, reused here):
- `PAT_TOKEN` — PAT with `repo` + `workflow` scopes (also used to probe the runners API in `pick-runner`)
- `BUILD_CERTIFICATE_BASE64`, `P12_PASSWORD`, `KEYCHAIN_PASSWORD`, `MACOS_CERTIFICATE_ID` — codesign
- `APPLE_DEV_ACCOUNT`, `TEAM_ID`, `APP_PWD` — notarytool (app-specific password from appleid.apple.com)

**Sign-step gotchas (Tahoe-specific):**
- `notarytool store-credentials` defaults to `login.keychain`, which can't be unlocked non-interactively. Workflow passes `--keychain "$KEYCHAIN_PATH"` to store the notarytool profile in the temp keychain instead.
- `security add-trusted-cert` prompts for admin authorization and hangs forever on non-interactive runners. Don't use it; rely on System.keychain trust instead.
- `security list-keychains -d user -s <new>` *replaces* the search list. The workflow captures the original list into a bash array via `mapfile`-style read and restores it via an `EXIT` trap so a failed sign step never strands the host Mac without `login.keychain` in its search path.

**Operating notes:**
- Trigger: `gh workflow run build4mac_local.yml -R cyberralf83/OrcaSlicer --ref nightly-builds-with-bc`
- Test build of a branch (no upstream merge, no push, no release; DMG is a run artifact): `gh workflow run build4mac_local.yml -R cyberralf83/OrcaSlicer --ref <branch> -f build_ref=<branch>` (`build4mac_local.yml` only)
- Runner status: `gh api repos/cyberralf83/OrcaSlicer/actions/runners --jq '.runners[] | {name, status, busy, labels: [.labels[].name]}'`
- A fresh deps cache lives at the cache key `macos-14-cache-orcaslicer_deps-build-<hash of deps/**>`; first run is ~1h, subsequent runs skip Install-build-tools + Build-dependencies entirely.

## Build Commands

### Build System

Two-phase build: dependencies first (`deps/`), then main application. Dependencies are built once and cached.

- CMake minimum 3.13
- Windows: Visual Studio generator
- macOS: Xcode by default, Ninja with `-x` flag
- Linux: Ninja generator
- Tests require `BUILD_TESTS=ON` CMake option

### Building

**Windows:**
```bash
cmake --build . --config %build_type% --target ALL_BUILD -- -m
```

**macOS:**
```bash
cmake --build build/arm64 --config RelWithDebInfo --target all --
```

**Linux:**
```bash
cmake --build build/arm64 --config RelWithDebInfo --target all --
```

Build scripts for CI/release are at the repo root: `build_linux.sh`, `build_release_macos.sh`, `build_release_vs2022.bat`. Use `build_release_macos.sh -sx` for macOS debugging. `scripts/DockerBuild.sh` for reproducible container builds.

### Testing

Tests use Catch2 v3 (`#include <catch2/catch_all.hpp>`). Must be enabled with `BUILD_TESTS=ON`.

```bash
# Run all tests
cd build && ctest --output-on-failure

# Run individual test suites directly
./build/tests/libslic3r/libslic3r_tests --order rand --warn NoAssertions
./build/tests/fff_print/fff_print_tests
./build/tests/sla_print/sla_print_tests

# Run via ctest with labels
cd build && ctest --test-dir tests -L "Http|PlaceholderParser" --output-on-failure -j
```

Test structure:
- `tests/libslic3r/` - Core library tests (35 files): geometry, algorithms, file formats
- `tests/fff_print/` - FFF print tests (16 files): slicing, G-code, fill patterns, supports
- `tests/sla_print/` - SLA tests: support generation, slicing
- `tests/libnest2d/` - 2D nesting algorithm tests
- `tests/data/` - Test models and configs used by tests

## Architecture

### Source Layout

```
src/
├── OrcaSlicer.cpp              # Application entry point
├── libslic3r/                  # Core slicing engine (platform-independent)
│   ├── Print.cpp/hpp           # Slicing pipeline orchestrator
│   ├── PrintConfig.cpp/hpp     # All print/printer/material settings (10k+ lines)
│   ├── GCode/                  # G-code generation pipeline (45+ files)
│   ├── Fill/                   # Infill patterns (30+ algorithms)
│   ├── Support/                # Tree and traditional support generation
│   ├── Arachne/                # Variable-width perimeter generation
│   ├── Format/                 # File I/O: 3MF, STL, AMF, OBJ, STEP
│   ├── Geometry/               # Geometric operations, Voronoi, medial axis
│   ├── SLA/                    # Stereolithography processing
│   └── Algorithm/              # Generic algorithm implementations
├── slic3r/                     # Application framework
│   ├── GUI/                    # wxWidgets GUI (~580 files)
│   │   ├── GUI_App.cpp/hpp     # Application main class
│   │   ├── MainFrame.cpp/hpp   # Primary window
│   │   ├── Plater.cpp/hpp      # 3D model placement interface
│   │   ├── Tab.cpp/hpp         # Settings panels (Print/Filament/Printer)
│   │   ├── GLCanvas3D.cpp/hpp  # OpenGL 3D viewport
│   │   ├── Gizmos/             # 3D manipulation tools
│   │   ├── Jobs/               # Async job processing
│   │   └── Widgets/            # Custom wxWidgets controls
│   ├── Config/                 # Configuration management
│   └── Utils/                  # Utility functions
├── libvgcode/                  # G-code visualization engine
└── deps_src/                   # Bundled dependency sources (clipper2, eigen, imgui, etc.)
```

### Slicing Pipeline

The `Print` class orchestrates slicing via a state machine. Each step is tracked for caching/invalidation.

**Per-object steps** (run in parallel via TBB):
1. `posSlice` - Mesh slicing into layers
2. `posPerimeters` - Wall generation (Arachne variable-width)
3. `posPrepareInfill` - Infill region preparation
4. `posInfill` - Fill pattern generation
5. `posIroning` - Surface ironing
6. `posSupportMaterial` - Support generation
7. `posSimplifyPath/Wall/Infill` - Path optimization

**Print-level steps** (sequential):
1. `psWipeTower` - Tool ordering and wipe tower
2. `psSkirtBrim` - Skirt/brim generation
3. `psGCodeExport` - G-code output
4. `psConflictCheck` - Collision detection

### Configuration System

`PrintConfig.cpp/hpp` defines all settings using a hierarchical model:
- `PrintObjectConfig` - Per-object settings
- `PrintRegionConfig` - Per-region (volumes sharing same extruder) settings
- `PrintConfig` - Overall print settings, inherits from above
- `GCodeConfig` - G-code generation settings
- `DynamicPrintConfig` - Runtime-flexible config used in GUI
- `StaticPrintConfig` - Compile-time typed config used in slicing

Settings are registered with name, type, default value, bounds, label, and tooltip. Filament profiles can override per-extruder settings via `filament_extruder_override_keys`.

### G-Code Generation Pipeline

Key components in `src/libslic3r/GCode/`:
- `GCodeProcessor` - Main engine (~258KB), parses and processes G-code
- `CoolingBuffer` - Fan speed and travel time optimization
- `AvoidCrossingPerimeters` - Safe travel path planning
- `ToolOrdering` / `WipeTower` / `WipeTower2` - Multi-tool sequencing
- `SeamPlacer` - Layer seam positioning
- `PressureEqualizer` / `AdaptivePAProcessor` - Pressure advance
- `FanMover` - Dynamic fan speed ramping
- `ConflictChecker` - Nozzle/build volume collision detection

### Profile System

Profiles in `resources/profiles/` organized by manufacturer (64+ vendors):
```
resources/profiles/
├── BBL.json                    # Vendor manifest with machine/process/filament lists
├── [Manufacturer]/
│   ├── machine/                # Printer definitions
│   ├── process/                # Print profiles (speed, quality settings)
│   └── filament/               # Material definitions
```

Profiles use JSON with an inheritance system (`"inherits": "base_profile_name"`). The top-level vendor JSON (e.g., `BBL.json`) is a manifest referencing individual profile files via `sub_path`.

### GUI Structure

The GUI uses wxWidgets with OpenGL for 3D rendering:
- `GUI_App` - Application lifecycle and initialization
- `MainFrame` - Window management, menu bar, status bar
- `Plater` - Central workspace: model loading, arrangement, plate management
- `Tab` / `Page` / `ConfigOptionsGroup` - Dynamic settings UI generated from config definitions
- `GLCanvas3D` - 3D viewport with camera, selection, gizmos
- `GCodeViewer` - G-code visualization and analysis (uses `libvgcode/`)

### Key Dependencies

Built externally (`deps/`): Boost 1.83+, TBB, wxWidgets, OpenSSL, CURL, CGAL, OpenVDB 5.0+, NLopt 1.4+, Eigen 3.3+

Bundled (`deps_src/`): clipper2, libigl, imgui, libnest2d, admesh, cereal, eigen, expat

## Code Conventions

- C++17, PascalCase for classes, snake_case for functions/variables, SCREAMING_CASE for constants
- `#pragma once` for header guards
- `.clang-format` enforces 4-space indents, 140-column limit, brace wrapping for classes/functions. Run `clang-format -i <file>` before committing.
- Parallelization via TBB (not raw threads)
- Translation macros: `L()`, `_L()`, `_u8L()` for translatable strings
- Translations in `localization/i18n/` (.po files), compiled to `resources/i18n/` (.mo files)
- Generate translations: `scripts/run_gettext.sh`
- Commit style: concise sentence-style subjects with optional issue refs, e.g. `Fix grid lines origin for multiple plates (#10724)`
- Do not modify vendored code in `deps/` or `deps_src/` without mirroring upstream tags

## Key CMake Options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_TESTS` | OFF | Build unit tests |
| `SLIC3R_GUI` | ON | Build GUI components |
| `SLIC3R_STATIC` | ON | Static linking |
| `SLIC3R_PCH` | ON | Precompiled headers |
| `SLIC3R_ASAN` | OFF | AddressSanitizer |
| `SLIC3R_BUILD_SANDBOXES` | OFF | Development sandboxes |
