# Remote-node pause/resume protocol

Status: implemented in firmware (round-2 cue-policy workstream, branches
`muse/round2-cue-policy-firmware` / `muse/round2-cue-policy-website`).
Completes the remote half of AUD-H24 — the P4-local pause freeze was
done in the HIGHs pass; this spec covers the nodes. **Not bench-tested:
no hardware was available. Every behaviour below still needs the §12
bench tests listed at the end.**

## 1. The show clock

The P4 Show Engine is the clock authority. Nodes track **show time**
(milliseconds since `SHOW:START`), never wall-clock, so a pause freezes
them at the same show moment the P4 froze at.

- Show time is the P4 timeline's `CurrentTime()` — the position in the
  running show, not `millis()`.
- Nodes keep a `ShowClock` (`protocol/showduino_show_clock.h`):
  `now()` (current show time), `pause()` / `resume()` (freeze / continue
  from the frozen time), `sync()` / `apply()` (re-base to a P4 time),
  `onEmergency()` / `onEmergencyCleared()` (the lockout latch, §4).
- A node's clock is re-based, never stepped: on `CLOCK` / `RESUME` the
  node adopts the P4 time; while paused the node holds the frozen time
  and its engines do not advance.

## 2. Wire format

P4 broadcasts use the same three verbs for every family, with the
family prefix:

| Family | P4 sends | Example |
| --- | --- | --- |
| Audio Node | `AUDIO:NODE:SHOW:<kind>:<showMs>` | `AUDIO:NODE:SHOW:PAUSE:42300` |
| Pixel nodes (C3) | `PIXEL:SHOW:<kind>:<showMs>` (broadcast per online known node) | `PIXEL:SHOW:RESUME:42300` |
| MOSFET node | `MOSFET:SHOW:<kind>:<showMs>` (broadcast) | `MOSFET:SHOW:CLOCK:42800` |
| Lamp nodes (C3 + S3) | `LAMP:NODE:<id>:SHOW:<kind>:<showMs>`, or bare `LAMP:SHOW:<kind>:<showMs>` | `LAMP:NODE:LAMP-01:SHOW:PAUSE:42300` |
| Audio-node pixel line | `PIXEL:SHOW:<kind>:<showMs>` | `PIXEL:SHOW:CLOCK:42800` |

`<kind>` is `CLOCK`, `PAUSE` or `RESUME`; `<showMs>` is the P4 show
time in milliseconds. Show-clock commands carry **no receipt tracking**
— they are idempotent broadcasts (a repeated `PAUSE` at the same show
time is a no-op, a repeated `CLOCK` just re-bases). A node that was
offline misses them and re-bases on the next periodic `CLOCK` (§3).

Node replies (per family prefix; `<ms>` is the show time the node
recorded):

| Reply | Meaning |
| --- | --- |
| `<FAMILY>:SHOW:PAUSED:<ms>` | Engine frozen at `<ms>`. |
| `<FAMILY>:SHOW:RESUMED:<ms>` | Engine continuing from `<ms>`. |
| `<FAMILY>:SHOW:PAUSE:REJECTED:EMERGENCY` | Pause refused — emergency active. |
| `<FAMILY>:SHOW:RESUME:REJECTED:EMERGENCY` | Resume refused — emergency active. |
| `<FAMILY>:SHOW:RESUME:REJECTED:ESTOP_INTERRUPTED_PAUSE` | Resume refused — ESTOP fired while paused (§4). |
| `<FAMILY>:SHOW:CLOCK:REJECTED:EMERGENCY` | Clock sync refused — emergency active. |
| `PIXEL:SHOW:PAUSE:REJECTED:SAFETY_LINE` | ESTOP pixel line only: it never pauses (§5). |
| `PIXEL:SHOW:PAUSE:RECORDED:<ms>` | Audio-node pixel line only: clock recorded, engine **not** frozen (§6). |

`CLOCK` is silent on success (it arrives every 5 s while running;
acknowledging it would flood the link).

## 3. When the P4 broadcasts

Implemented in `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino`
(`broadcastShowClock()`):

| P4 event | Broadcast |
| --- | --- |
| `SHOW:START`, fresh show | `CLOCK:0` — every node (and the ESTOP-interrupted-pause latch) resets. |
| `SHOW:START` as a resume of a paused show | `RESUME` at `CurrentTime()` — never `CLOCK:0` mid-show. |
| `SHOW:PAUSE` (after the P4-local freeze) | `PAUSE` at `CurrentTime()`. |
| `SHOW:RESUME` | `RESUME` at `CurrentTime()`. |
| Main loop, while `SHOW_STATE_RUNNING`, every 5 s | `CLOCK` at `CurrentTime()` — re-bases any node that missed a `PAUSE`/`RESUME` or drifted. Paused shows do not sync: the frozen time is the truth, and the resume broadcast re-bases instead. |

`SHOW:PAUSE` / `SHOW:RESUME` are refused by the P4 while
`emergencyLocked` (`SHOW:PAUSE:REJECTED:EMERGENCY` /
`SHOW:RESUME:REJECTED:EMERGENCY`).

## 4. Emergency lockout and the ESTOP-interrupted-pause latch

- While emergency is active, a node refuses `PAUSE` / `RESUME` /
  `CLOCK` (`REJECTED:EMERGENCY`). Emergency always wins over a pause:
  the emergency white / all-off state is what shows, never a frozen
  frame. A node's `onEmergency()` also clears its paused state.
- **The latch.** If ESTOP fires while a show is paused, the node
  records `estopWhilePaused`. After the emergency is cleared, `RESUME`
  stays refused (`REJECTED:ESTOP_INTERRUPTED_PAUSE`) until a fresh
  show (`SHOW:CLOCK:0`, which clears the latch). The P4 runtime mirrors
  this: `ShowRuntimeOwner` latches `estopInterruptedPause` only when
  the show was *already* paused when ESTOP fired, and `handleResume()`
  refuses with `REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE`. A running show
  that ESTOP pauses keeps the normal clear-then-resume recovery — the
  latch only covers a pause that ESTOP interrupted.
- `EMERGENCY_CLEAR` deliberately does **not** clear the latch, on the
  P4 or on any node. Only a fresh show does.

## 5. What each node freezes

| Node | On `PAUSE` | On `RESUME` |
| --- | --- | --- |
| C3 Pixel Node (`firmware/c3-pixel-node/.../PixelProtocol.cpp`, shared pixel engine `firmware/shared-pixel/ShowduinoPixelEngine.cpp`) | `pixelEngineService()` returns early — holds the last frame. | Segment `startedMs` / `lastStepMs` (plus test/locate starts) shift by the paused duration, so effects continue from the frozen frame. |
| Audio Node (`firmware/audio-node-esp32-a1s/.../AudioCommand.cpp`) | `audioPlaybackPause()` if playing; playback state becomes PAUSED. | `audioPlaybackResume()` if paused; state restores to PLAYING / LOOPING. |
| MOSFET node (`firmware/mosfet-node-esp32/.../MosfetProtocol.cpp`, `MosfetOutputEngine.cpp`) | Engine `tick()` no-ops while paused; `showPaused` / `pausedSinceMs` recorded. | `fadeStartMs` / `pulseDeadlineMs` shift by the paused duration, so a fade or pulse continues where it froze. |
| C3 Lamp (`firmware/c3-lamp-node/.../LampProtocol.cpp`, `LampEngine.cpp`) | `lampEngineService()` returns early — holds the last frame. | `sLastTick` re-bases to resume time. |
| S3 Lamp (`firmware/s3-lamp-node/.../LampProtocol.cpp`, `LampEngine.cpp`) | `lampEngineService()` returns early — holds the last frame. | `sMach.nowMs` re-bases to resume time. |
| ESTOP pixel line (`firmware/c3-emergency-node/.../EstopPixelProtocol.cpp`) | **Never pauses.** `PIXEL:SHOW:PAUSE` is refused with `PIXEL:SHOW:PAUSE:REJECTED:SAFETY_LINE`. Emergency white always wins; the P4 never sends it a pause. | N/A. |

Show-clock commands are handled **before** the ownership gate on
every node, so a pause freezes an engine even without a fresh grant.

## 6. Known limitations (PARTIAL)

- **Audio-node pixel line — PARTIAL.** `AudioPixelProtocol.cpp`
  records the show clock and honours the ESTOP-interrupted-pause
  latch, but the `AudioPixelEngine` has no pause freeze yet. A
  `PIXEL:SHOW:PAUSE` is therefore acknowledged as
  `PIXEL:SHOW:PAUSE:RECORDED:<ms>`, never as `PAUSED`, so no sender
  can mistake it for a frozen frame. Freezing that engine is a
  follow-up; it needs the engine's step timer re-based the same way
  the shared pixel engine does.
- **Lamp flame phase jumps on resume (C3 and S3).** The flame
  random walk is driven by wall-clock `now` in the lamp service, so
  while paused the frame is frozen, but on resume the flame phase
  advances by the paused duration — the frame is held, the exact
  frozen phase is not preserved. Fixing it means driving the flame
  walk from show time instead of `millis()`; that is a bigger change
  to the carbide machine and was left out of this pass.
- **C3 lamp IGNITE/EXTINGUISH were silently dropped (fixed in this
  pass).** `LAMP:NODE:<id>:IGNITE` parsed to a command the C3 lamp
  protocol never handled — the compiler emits IGNITE as the first lamp
  cue of a show and the node ignored it with no reply. IGNITE now
  starts the carbide flame (mirroring the S3 lamp node) and
  EXTINGUISH goes idle, both deduplicated like every other lamp cue.

## 7. Bench tests still required (§12)

- **B-CUE-6** — pause freezes every remote engine (pixel, audio,
  MOSFET, lamp) at the same show time; resume continues from there.
- **B-CUE-7** — pause/resume during ESTOP: pause refused while
  emergency is active; ESTOP fired while paused latches and RESUME
  stays refused after the clear until a fresh show.
- **B-LGT-1** — lamp freeze/resume, including the flame phase-jump
  behaviour in §6 (confirm the jump is acceptable on the real lamp).
- **B-EMG-1 / B-EMG-2 / B-EMG-6** — emergency overrides a paused
  show; ESTOP pixel line never pauses; clear-then-resume recovery
  for a running show ESTOP still works.
- **B-CUE-1 / B-CUE-2** — periodic `CLOCK` re-bases a node that
  missed a broadcast (e.g. briefly offline); fresh `SHOW:START`
  resets every node's clock to 0.
