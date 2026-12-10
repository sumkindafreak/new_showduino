# Showduino V1 — verified build and bench readiness, 10 December 2026

**Verdict: compiled, packaged bench candidate available; physical acceptance and final release remain OPEN.** This evidence refresh supersedes obsolete compilation and integration statements in the 7–8 December handover documents, not their item-by-item findings. It does not authorize live use or certify the emergency input.

## Exact source provenance

- Firmware PR [#101](https://github.com/sumkindafreak/new_showduino/pull/101) merged into main: merge commit `bc72a2501e3d0716c8fee21bf96ae364ffe0651a`.
- Compiled and packaged candidate: `8faac6b3c79519cffb16fd1a7946f6924323f495` (9 December).
- Firmware main observed 10 December: `34f860954e2c8ebc23647dfc471a6fe8e23516ea`. GitHub comparison against the candidate lists only the generated Comms WebAssets header and tools/embed-webui/last-build.json as changed (3 commits ahead, 0 behind). This is not byte-identical source; do not relabel candidate packages as current-main builds.
- Candidate package builder pins Studio to `a3801d1f13a1bf9caa1690b6b6fc865aad0336f7` and regenerates Comms assets against that commit. Website [PR #104](https://github.com/sumkindafreak/showduino.com/pull/104) is open/draft, mergeable, 20 commits ahead of website main, 0 behind. Its [Studio validation](https://github.com/sumkindafreak/showduino.com/actions/runs/48055426351), [browser tests](https://github.com/sumkindafreak/showduino.com/actions/runs/48055426007), [static smoke](https://github.com/sumkindafreak/showduino.com/actions/runs/48055426060) and [database tests](https://github.com/sumkindafreak/showduino.com/actions/runs/48055426028) passed on that candidate. Public website main remains `06820c8fffb48cf96aacbdb8554bfefb3f3b595f`. Do not merge/deploy before its stated combined CI, parity and bench gates.

## CI evidence: the three previously reported failures are superseded

| Workflow | Verified result | Run |
|---|---|---|
| Active Arduino firmware builds | PASS: P4, Director, Director-FastLED | [48299750224](https://github.com/sumkindafreak/new_showduino/actions/runs/48299750224) |
| Remaining active node reference builds | PASS: Emergency, Audio-FastLED-Frame, Comms, Audio, MOSFET, Pixel | [48299750141](https://github.com/sumkindafreak/new_showduino/actions/runs/48299750141) |
| S3 Lamp optional FastLED | PASS: both backends and renderer parity | [48299750560](https://github.com/sumkindafreak/new_showduino/actions/runs/48299750560) |
| USB bench packages | PASS: 10 artifacts | [48299750166](https://github.com/sumkindafreak/new_showduino/actions/runs/48299750166) |

All above refer to the exact candidate SHA. The merged firmware commit also passed [active Arduino](https://github.com/sumkindafreak/new_showduino/actions/runs/48352402446), [host checks](https://github.com/sumkindafreak/new_showduino/actions/runs/48352402269), [SHDO host tests](https://github.com/sumkindafreak/new_showduino/actions/runs/48352402345) and [bundle regeneration](https://github.com/sumkindafreak/new_showduino/actions/runs/48352402376). There is no evidence here of a complete new USB packaging run for the later main SHA. The packaging workflow is scoped to the named integration PR; do not assume main pushes automatically generate these packages.

## Downloadable package inventory

Download the matching archives from the [successful package run](https://github.com/sumkindafreak/new_showduino/actions/runs/48299750166). GitHub artifact metadata confirms all ten are unexpired as of this review. These are GitHub-reported archive SHA-256 digests; contents have not been independently downloaded or inspected. Check the downloaded archive and the internal manifest before selecting the correct hardware profile. Do not use a package with a mismatch or missing evidence.

| Target | Artifact ID | GitHub SHA-256 (archive) |
|---|---:|---|
| P4 | 16283765092 | a9b95aff73b9bdc06d5c6b6baf1993ff90507df7cb94ec46b154516fba3c397d |
| Director | 16283521278 | 54d4760667c998e3b1f7b345be664426c343d7bd195b3b6d9fabe2a3a0586fac |
| Director FastLED | 16284276526 | 403eaeec8d1d6968a196c8028671e76acf4e98ce64ab2dd72f05775f11cfc85c |
| Comms | 16282123091 | 76182f060eb6d942721ffc32c2ca5d509b7d44f1e033eb454b6e99da35a96cc9 |
| Audio | 16281468280 | 58829b040e41aece4ad9e94a117176073a5d20a543e62ddbadeb2929b867c1d8 |
| Pixel | 16283090819 | b8ba2326b1113c4b318cdaa13e6f0ab21e811c8307785dea81cb814fb636e714 |
| MOSFET | 16283215656 | 0b1207612219f83833fb5940c0a87df5cd4be864a1e22235a0387e6961eebf98 |
| Emergency | 16282826881 | 6a93c22b8d0f8da4db2f34d57397733dc5ae917c444ded92fb320bd46b0c62d3 |
| Lamp S3 | 16282403434 | fa43371ddc3b49d597a2e6b631c13b602f894c8d7ede0b9dd7fd54c0a61eb681 |
| Lamp C3 (evaluation) | 16281612917 | 71d1d1b71a067750951d392c733f662362d995f8b07dcb212ea1aa51a00012ae |

## Remaining gates, in order

1. Preserve laptop source, SD contents, board settings, NVS configuration and rollback images. The current laptop source is not available in this review; do not claim reconciliation. Compare that snapshot against the pinned candidate, including board/pin assignments, library versions, local fixes, FastLED backends and audio assets. Classify each difference as preserve-local, bring-in-candidate, already-equivalent or needs decision. No blind overwrite.
2. Confirm actual fitted emergency wiring with power isolated. Candidate documentation specifies normally-open momentary GPIO25 active LOW; a broken wire is indistinguishable from release. If the installed wiring differs, STOP and reconcile before flashing. Independent appropriate hardware safety protection is required; no hazardous loads for initial tests.
3. Verify downloaded package hashes and internal manifest, select fitted board, flash via USB only with isolated low-voltage loads. Do not erase NVS to clear an emergency; use authorized clear procedure. Test boot, assertion, persistence after reboot, refusal to resume, fail-safe outputs, and node loss before show playback.
4. Verify embedded Studio hash via GET /api/comms against the package report, then deploy the persisted all-nodes bench production with verified assets. Log firmware SHA, Studio SHA, board, SD hashes, cue counts/fingerprints, timings, output observations and serial traces. Test normal playback, interrupted delivery, emergency and repeat playback with associated nodes.
5. Re-verify individual audit items against actual integrated source; green builds do not prove all 77 fixes. Keep M08 reconciliation, M21 real Time Machine audio inventory, OTA security, full FastLED migration, outstanding Studio parity/authoring and unpublished branch work open unless evidence resolves them. STOMP remains separately scoped. Existing individual historical bench passes do not qualify this candidate.
6. Record release gate only after physical acceptance and cross-system parity. OTA installation is excluded from this USB candidate. Do not merge website PR #104 or deploy it merely because CI is green.

Use [consolidated bench checklist](BENCH_TEST_CHECKLIST.md), [bench build instructions](../BENCH_CANDIDATE_BUILD.md), and [physical result record](../manual/SHOWDUINO_BENCH_RESULT_RECORD.md). Historical findings remain traceable in [audit tracker](AUDIT_TRACKER.md). No firmware, workflow, or safety code modified in this evidence refresh.
