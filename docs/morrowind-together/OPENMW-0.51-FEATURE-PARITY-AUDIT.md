# OpenMW 0.51 feature parity and mod compatibility audit

Date: 2026-12-15. Audited source: [RC4.9.2, 85dd1ecb8c9e](https://github.com/roxas458/OpenMW-Multiplayer/commit/85dd1ecb8c9e49f3da3850e529c8f22dd2387f55). Official comparison reference: [OpenMW/openmw, openmw-0.51.0](https://github.com/OpenMW/openmw/tree/openmw-0.51.0), not the historical upstream master branch in this repository. Official [0.51.0 release notes](https://openmw.org/2026/openmw-0-51-0-released/) and [modding documentation](https://openmw.readthedocs.io/en/openmw-0.51.0/reference/modding/differences.html) define the baseline.

## Verified build

[Windows validation #82](https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49436469335) completed successfully, including protocol expectations, transport tests, server, client, launcher, runtime, long-session and persistence checks, browser and manifest comparison, graphical fixture and package integrity. The uploaded [Windows x64 artifact](https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49436469335/artifacts/16833003312) is 65,867,665 bytes according to GitHub. Protocol 71, MTW v20, native save format 38.

The graphical test uses the upstream example-suite, Mesa software rendering, a remote test peer and a minimum 60 rendered frames. It verifies remote avatar appearance, animation, equipment, cell visibility and clean disconnect. This is not a full campaign test or a third-party mod certification. The workflow disables the upstream BUILD_COMPONENTS_TESTS and BUILD_OPENMW_TESTS suites; its own transport/runtime tests are not a substitute for them.

## Complete tracked-blob comparison (expanded audit)

The original 25-file sample below is supplemented by a complete recursive Git tree comparison, using the exact Windows validation source commit `85dd1ecb8c9e49f3da3850e529c8f22dd2387f55` and official release commit `f4bec41444214a7903bebd178389ca22ca13f646`. Both GitHub recursive tree responses reported `truncated: false`. Match tracked blob paths case-sensitively and compare blob SHA values; directories and submodule entries are not counted. This measures file identity, not feature coverage, file permissions, runtime equivalence or test pass percentage.

| Classification | Count |
|---|---:|
| Official tracked blobs | 3,700 |
| Identical paths and blob hashes | 3,624 |
| Same path, different hash | 76 |
| Missing upstream blob paths | 0 |
| Fork-only blob paths | 962 |
| Total fork blobs | 4,662 |

97.95% of the official tracked blobs have identical hashes. The later documentation-only main snapshot `f9cecf4c4dd47035048271fdd014438199926e07` independently has the same 3,624 / 76 / 0 baseline classification and 963 fork-only blobs. Do not mix the later snapshot with the build artifact.

| Path prefix | Upstream blobs | Identical | Modified | Missing |
|---|---:|---:|---:|---:|
| apps/openmw/ | 804 | 744 | 60 | 0 |
| apps/openmw/mwlua/ | 116 | 114 | 2 | 0 |
| components/lua/ | 29 | 29 | 0 | 0 |
| components/esm* | 406 | 402 | 4 | 0 |
| components/settings/ | 41 | 41 | 0 | 0 |
| apps/openmw/mwrender/ | 89 | 87 | 2 | 0 |
| apps/openmw/mwphysics/ | 33 | 26 | 7 | 0 |
| apps/openmw/mwmechanics/ | 113 | 106 | 7 | 0 |
| apps/openmw/mwworld/ | 98 | 85 | 13 | 0 |
| apps/openmw/mwscript/ | 42 | 42 | 0 | 0 |
| apps/openmw/mwdialogue/ | 18 | 17 | 1 | 0 |
| apps/openmw/mwinput/ | 19 | 19 | 0 | 0 |
| apps/openmw/mwsound/ | 24 | 24 | 0 | 0 |
| apps/openmw/mwstate/ | 8 | 5 | 3 | 0 |
| apps/opencs/ | 468 | 468 | 0 | 0 |
| files/shaders/ | 65 | 65 | 0 | 0 |
| files/data/ | 233 | 233 | 0 | 0 |
| apps/components_tests/ | 80 | 80 | 0 | 0 |

Subsets overlap with the apps/openmw total and must not be summed. Reproduce using the [fork tree](https://api.github.com/repos/roxas458/OpenMW-Multiplayer/git/trees/85dd1ecb8c9e49f3da3850e529c8f22dd2387f55?recursive=1) and [official tree](https://api.github.com/repos/OpenMW/openmw/git/trees/f4bec41444214a7903bebd178389ca22ca13f646?recursive=1), or local `git ls-tree -r --full-tree <commit>` in each repository, filtering type `blob`.

### Additional findings and validation priorities

- Graphics: all tracked shader files and settings component blobs are identical, but the animation renderer and shared resource/stereo code differ. Existing software-rendering smoke test is evidence only for the fixture; real GPU, postprocessing, texture formats and graphics mods remain unverified.
- Lua: the API resource CMake list preserves upstream entries and adds openmw/multiplayer.lua. The Lua manager skips script startup on presentation replicas; third-party scripts that expect every actor to execute locally can behave differently in multiplayer. Native API presence is not transparent script-state replication.
- Mods: ModCompatibility.hpp classifies ESM/OMWGAME, ESP/OMWADDON and OMWSCRIPTS and validates ordered content manifests. Loose assets and referenced Lua modules are not fully covered. Treat matching content as a connection prerequisite, not a gameplay certification.
- Build scope: the successful workflow explicitly disables BUILD_OPENCS, BUILD_COMPONENTS_TESTS, BUILD_OPENMW_TESTS and BUILD_OPENCS_TESTS. It also disables ESS importer, BSA/ESM/NIF/navigation/Bullet tools and benchmarks. Their absence from this validation package is not evidence that their source was removed.
- P0: run the existing upstream component and engine test targets in a separate validation build; retain the verified multiplayer artifact and record exact pass/fail results. P0: two-client vanilla save/reload and multiplayer actor/transaction tests on disposable worlds. P1: real GPU parity and separate Tamriel Rebuilt / Project Tamriel profiles. P1: representative Lua UI and gameplay fixtures, with load, offline behavior and multiplayer synchronization tracked independently.

This expansion is a static audit and a verification of existing CI evidence. No new binaries, retail game runs or third-party mod test results were produced.

## Source comparison

25 selected files were fetched at both exact refs and compared by Git blob SHA. 15 identical; 10 different. This is a sample, not the percentage of all features that work. An attempted scriptmanager.cpp lookup did not resolve and is excluded.

| File (relative to apps/openmw unless stated) | Status | Official blob prefix | Fork blob prefix |
|---|---|---|---|
| mwrender/renderingmanager.cpp | Identical | 1bd2c76f | 1bd2c76f |
| mwrender/postprocessor.cpp | Identical | 1787163b | 1787163b |
| mwrender/camera.cpp | Identical | 9a224091 | 9a224091 |
| mwrender/terrainstorage.cpp | Identical | 0e752701 | 0e752701 |
| mwphysics/physicssystem.cpp | Modified | 3c2238ba | 2f8320fd |
| mwlua/magicbindings.cpp | Identical | f8b7ab0f | f8b7ab0f |
| mwlua/magictypebindings.cpp | Identical | a20ba93e | a20ba93e |
| mwlua/camerabindings.cpp | Identical | f557cdc8 | f557cdc8 |
| mwlua/postprocessingbindings.cpp | Identical | 788e6060 | 788e6060 |
| mwlua/luabindings.cpp | Modified | dc20205c | bc1c00b9 |
| mwlua/luamanagerimp.cpp | Modified | c9c39344 | 5974a547 |
| mwinput/inputmanagerimp.cpp | Identical | fa241303 | fa241303 |
| mwinput/bindingsmanager.cpp | Identical | ac5d9b57 | ac5d9b57 |
| mwdialogue/dialoguemanagerimp.cpp | Modified | 07b1f67f | a38ac204 |
| mwmechanics/aisequence.cpp | Identical | a532f55c | a532f55c |
| mwmechanics/actors.cpp | Modified | 61a148b7 | fa6e7229 |
| mwmechanics/spelllist.cpp | Identical | d7ad7c3a | d7ad7c3a |
| mwmechanics/magiceffects.cpp | Identical | 4d1c27eb | 4d1c27eb |
| mwworld/worldimp.cpp | Modified | c6cb28ae | 5ed58ed4 |
| mwgui/inventorywindow.cpp | Modified | 9c50d410 | 54ec012c |
| mwgui/settingswindow.cpp | Identical | 1d407fda | 1d407fda |
| mwsound/soundmanagerimp.cpp | Identical | 8471dbe0 | 8471dbe0 |
| mwstate/statemanagerimp.cpp | Modified | a39f7392 | 1ce95e43 |
| components/esm3/objectstate.cpp | Modified | b0c23815 | e9354ad5 |
| components/esm3/formatversion.hpp | Modified | c94c90e4 | 1b37d8f4 |

Selected modified paths reviewed: physics bypasses local movement/gravity for remotely controlled NPCs; dialogue adds reward observation hooks; the Lua manager suppresses local automatic scripts on transient replicas; Lua package registration retains all registrations found in the baseline file and adds openmw.multiplayer. Save management adds structural preflight, transaction-based writes and multiplayer guards. Official save format is 37, fork format 38; back up originals and do not assume reverse compatibility. Identical source files do not guarantee identical runtime behavior when dependencies, call sites or neighboring subsystems differ. DDS BC6H/BC7 driver and dependency support, Russian MRK topic highlighting and all new UI controls still need dedicated validation. OpenMW-CS is not built by the current Windows workflow.

## Mod support boundaries

- ESM, ESP, OMWGAME, OMWADDON and OMWSCRIPTS are supported content manifest types; ordered filenames and CRC checks detect missing/extra/changed files. The live comparison fixture passed. Matching the manifest is necessary, not sufficient, for compatible gameplay.
- Texture/mesh replacements, graphics settings, shaders and Lua modules outside the manifest are not fully fingerprinted. Use equivalent gameplay assets and compatible shader/UI versions. Local cosmetic mods may differ, but this is not certified for arbitrary packages.
- Native OpenMW Lua bindings remain present; arbitrary local script state is not replicated. The opt-in shared-variable/event API requires mod adaptation. Generated scripted/Lua actors are excluded from supported replica capture/recovery; dense rosters can become incomplete at 96 NPCs. Do not equate loading a mod with synchronizing it.
- Tamriel Rebuilt, Project Tamriel and full quest campaigns have not been tested with their actual data. MWSE/MGE XE dependencies are outside native OpenMW compatibility. Dynamic item exchange is preflight only; Activate replay and seamless actor migration remain unfinished.
- Use matching versions, expansions, dependencies and load order on both clients and a separate server world for each mod profile.

## Next manual parity checks (not executed)

Compare official 0.51.0 and the audited package on separate profiles with identical content, settings and disposable copies of saves. Run in single-player first, then two clients and a server. Record exact mod versions, logs, settings, and expected versus actual results; mark load and synchronization independently.

| ID | Scenario | Pass condition |
|---|---|---|
| P01 | Vanilla Morrowind + Tribunal + Bloodmoon | Both versions start; menus, movement, travel, dialogue, journal and reload work |
| P02 | Shadows, water, terrain, postprocessing, camera, DDS BC6H/BC7 | Same settings produce expected rendering without new failures; check GPU/dependency support |
| P03 | Controller, keyboard, mouse, audio, localized dialogue including Russian MRK | Controls and sound work, topic highlighting and activation match baseline |
| P04 | Lua magic, camera, postprocessing, UI and ordinary local scripts | Documented APIs load; compare behavior offline and connected |
| P05 | Physics, NPC AI, combat and cell transitions | No duplicated movement/AI, stale replicas or regressions on disconnect |
| P06 | Official v37 save import and fork v38 save/reload | Use copies; inventory, quests and actor state persist; record any rejection; never overwrite baseline |
| M01 | One asset replacement and one non-scripted plugin | Load succeeds; same content and expected visible behavior in both clients |
| M02 | OpenMW Lua UI mod and gameplay script fixture | Local UI remains usable; shared effects only where synchronization is supported |
| M03 | Tamriel Rebuilt with exact required dependencies | Explore interior/exterior and dense cells; verify doors, dialogue, quests, NPC handoff and server restart |
| M04 | Project Tamriel content profile | Repeat M03 on a separate world with matching files |
| M05 | Mismatched plugin order, file hash, missing/extra plugin | Explicit connection rejection, no mutation of existing saves/world |
| M06 | Reconnect and recovery during supported inventory operations | No duplication/loss; unsupported actions refused or reported |

No engine changes or new validation runs were requested by this audit. Preserve the verified RC4.9.2 package while following up on actual failing cases.
