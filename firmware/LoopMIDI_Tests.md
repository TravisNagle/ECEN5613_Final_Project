# loopMIDI tests: the board against Reaper with no other test gear

| Field | Value |
|---|---|
| File name | `LoopMIDI_Tests.md` |
| Course | ECEN 5613 Embedded System Design, Fall 2026, Final Project |
| Revision | 5, 2026-11-23: firmware revision 5 (panel F1/F2 mute tracks 1/2); L5 rewritten for mute; L7 result recorded (a second Play pauses). 4, 2026-11-23: firmware revision 4 (LED4 lit from start-up; status LED blinks at 5 Hz if a byte from Reaper was lost); L3, L4, L13 and L15 corrected from the first capture (Reaper does not resend the transport LEDs after the MCU hello). 3, 2026-11-23: firmware revision 3 (footswitch board with LEDs, MCU hello at start-up). 2: firmware revision 2 (D-pad, F1/F2, two faders, touch sensors). 1: first version |
| Covers | Firmware revision 5 in [src/](src/), the KB2040 bridge [kb2040/code.py](kb2040/code.py), and the PC monitor [tools/mcu_bridge_monitor.py](../tools/mcu_bridge_monitor.py) (revision 4) |
| Needs | The board with the footswitch daughter board, a PC with loopMIDI, Reaper and Python 3. No MIDI-OX, logic analyzer or multimeter |
| Status | **DRAFTED.** No test has been run yet; the monitor script has only been checked with simulated messages |
| AI use | Drafted with AI assistance (Anthropic Claude); reviewed by the student. This is a working procedure, not report text |

These tests put a small Python monitor between the board and Reaper. It forwards every message unchanged through two loopMIDI ports and prints it with a timestamp and its Mackie Control (MCU) meaning:

```
board (KB2040 USB-MIDI) --> monitor --> loopMIDI "Board_to_Reaper" --> Reaper MCU surface input
board (KB2040 USB-MIDI) <-- monitor <-- loopMIDI "Reaper_to_Board" <-- Reaper MCU surface output
```

Reaper's surface stays set to the two loopMIDI ports, so its settings never change between runs. Because Reaper is attached to the loopMIDI ports and not to the KB2040, resetting or unplugging the board does not disturb Reaper; only the monitor needs restarting.

**Using the board without the monitor (normal use, demos):** set the Mackie surface's MIDI input **and** output to `CircuitPython Audio`. Both must change together. A mixed setting half-works: on 2026-11-23 the input was `CircuitPython Audio` and the output `Reaper_to_Board`, so the buttons worked without the monitor but the LEDs only worked while the monitor was forwarding `Reaper_to_Board` to the board. Switch both back to the loopMIDI ports before running these tests.

## What firmware revision 5 does

| Control | Sends | Reaper does | Shown on |
|---|---|---|---|
| Footswitch SW1 | `90 00 7F` press, `90 00 00` release | Toggles track 1 rec-arm | LED1 on while track 1 is armed |
| Footswitch SW2 | `90 5F` | Record | LED2 on while recording |
| Footswitch SW3 | `90 5E` when stopped or paused; `PAUSE_NOTE` when playing (Play until L7 decides) | Play / Pause | LED3 on while playing, blinking while paused |
| Footswitch SW4 | `90 5D` | Stop | LED4 on while stopped |
| Panel F1 / F2 | `90 10` / `90 11` | Toggles track 1 / 2 mute | Reaper's mute button on the track |
| D-pad UP / CENTER / DOWN | `90 5F` / `90 5E` / `90 5D` | Record / Play / Stop | |
| Fader 1 / 2 | touch `90 68` / `90 69`, position `E0` / `E1` | Volume of track 1 / 2 | |
| Start-up | MCU hello SysEx `F0 00 00 66 14 01 ... F7` | Resets the surface and resends its track state (not the transport state) | LED1 shows track 1 at once; LED4 is lit because the firmware assumes "stopped" until the first Play, Stop or Record |
| Class board status LED (D8) | | | 1 Hz blink: running. 5 Hz blink: a byte from Reaper was lost since reset (receive buffer full), so an LED may be wrong |

The LEDs show **what Reaper reports**, not what was pressed: the firmware reads Reaper's LED notes (rec-arm `90 00`, Record `90 5F`, Play `90 5E`, Stop `90 5D`). Reaper's Play LED is on while playing or paused and its Stop LED while stopped or paused, so both on means paused ([csurf_mcu.cpp](https://github.com/justinfrankel/reaper-sdk/blob/main/reaper-plugins/reaper_csurf/csurf_mcu.cpp) lines 1309-1327).

The monitor marks anything the board sends outside this table as `UNEXPECTED`, and a fader move with no touch-on before it as a `WARNING`. Ctrl+C prints a summary.

## How to use this file

- Run the tests **in order** and stop at the first failure.
- Every test has **Firmware**, **Setup**, **Steps**, **Pass** and **If it fails**. "Pass" is the only acceptance criterion.
- Times in the expected output are the monitor's timestamp column (seconds since it started).
- Record results in the [log](#results-log) at the end.
- What Reaper sends back is taken from its MCU source code and has not been checked on hardware yet.

## Before you start

The hardware passed Nathan's bench test ([bench_test/README.md](bench_test/README.md), Hardware_Map Rev 13.9), including the button board on its page 1. Settings for all tests:

| Item | Setting |
|---|---|
| Footswitch board | Connected to J11 by its patch cable **before power-up** (the bus is not hot-plug safe, Hardware_Map 3.10) |
| `JP_BUS` (JP3) | **Installed**: it powers the daughter bus |
| `JP_VM` (JP1) | Either. The firmware keeps the motors off (PWM low, U14 = 0) |
| `JP_RX` (JP2) | 1-2 (KB) |
| U1 | Firmware revision 5 (`make` then `make flash` in `firmware/`) |
| KB2040 | CircuitPython with `kb2040/code.py`, USB to the PC |
| MIDI-OX | Closed |

---

### L0. One-time setup

**Firmware:** Not needed.

**Steps:**
1. In loopMIDI, create two ports named exactly `Board_to_Reaper` and `Reaper_to_Board` (type the name, press +). Skip if they already exist.
2. In a terminal: `py -3 -m pip install mido python-rtmidi`.
3. In Reaper, Options, Preferences, Audio, MIDI Devices: **disable the KB2040's input and output.** Windows lets only one program open a MIDI port, and the monitor needs the KB2040.
4. Preferences, Control/OSC/Web: the Mackie Control Universal surface uses MIDI input `Board_to_Reaper` and MIDI output `Reaper_to_Board`, surface offset 0. Add it if it is not there.
5. Open a Reaper project with at least three tracks. Put a looping instrument or audio file on track 1 and give it an input (an audio input or the Virtual MIDI Keyboard), so playback is audible and recording has something to record.

**Pass:** Both loopMIDI ports exist, mido installs without errors, and the surface is set as in step 4.

### L1. Check Reaper's settings

**Firmware:** Not needed; the board is not used.

**Steps:**
1. In loopMIDI, check both ports are listed.
2. In Reaper, Preferences, Audio, MIDI Devices: the KB2040's input and output show as disabled; `Board_to_Reaper` and `Reaper_to_Board` are listed.
3. Preferences, Control/OSC/Web: the list has one Mackie Control Universal entry, with input `Board_to_Reaper`, output `Reaper_to_Board` and offset 0. If there are two Mackie entries, remove the extra one.

**Pass:** All three as described.

**If it fails:** Fix the setting (L0 steps 1, 3 and 4) before involving the board; the board's messages cannot reach the surface otherwise.

### L2. Start the monitor

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** Run `py -3 tools/mcu_bridge_monitor.py --log loopmidi_run1.txt`.

**Pass:** It prints a board input, a board output, `Board_to_Reaper` and `Reaper_to_Board`, then waits with no error.

**If it fails:** "Could not find a board input/output": rerun with `--board` and part of the KB2040's name from the list it prints. "Could not open a port": Reaper or MIDI-OX still has the KB2040 open (L0 step 3).

### L3. Start-up

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** With Reaper stopped, track 1 disarmed and hands off the faders, press SW2 on the class board (reset).

**Pass:**
1. First `BOARD -> REAPER  F0 00 00 66 14 01 ...  MCU hello`.
2. Then `REAPER -> BOARD` lines: Reaper resends its track state, including `90 00 00  Rec strip 1 LED off`, but **no** Play/Stop/Record LED lines (seen in the 2026-11-23 capture). Reaper's LCD text and fader positions are hidden unless `--verbose` is on.
3. Then the fader messages: `Fader 1 touch press`, `Fader 1 = ...`, `Fader 2 touch press`, `Fader 2 = ...`, and both touch releases about 0.25 s later.
4. On the footswitch board, **LED4 lights** (the firmware assumes stopped) and the others are off.
5. The class board's status LED blinks at **1 Hz**, not 5 Hz.
6. No `UNEXPECTED` or `WARNING`.

**If it fails:** No MCU hello: U1 is not running revision 5. Hello but no `REAPER -> BOARD` lines at all: the surface's MIDI **output** is not `Reaper_to_Board` (on 2026-11-23 it had been left on "Microsoft GS Wavetable Synth"); check L1 step 3. LED4 stays off: the footswitch board was not found; check `JP_BUS`, the patch cable, and Nathan's bench test page 1. Status LED at 5 Hz: the board lost bytes from Reaper's reset burst; report it with the log.

### L4. Footswitches: Play, Stop, Record

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:**
1. Press and release SW3. Wait 3 s.
2. Press and release SW4.
3. Arm track 1 with the mouse. Press and release SW2, wait 3 s, press SW4.

**Pass:**
- SW3: `90 5E 7F  Play press`, `90 5E 00  Play release`. Reaper plays and replies `Play LED on`, `Stop LED off`. **LED3 on, LED4 off.**
- SW4: `90 5D 7F  Stop press` / `release`. Reaper stops. **LED4 on, LED3 off.**
- SW2: `90 5F 7F  Record press` / `release`. Reaper records on track 1 and replies `Record LED on`, `Play LED on`. **LED2 and LED3 on.** SW4 stops; LED2 and LED3 go off, LED4 on, and a new item appears on track 1.
- One press line and one release line per press; record the time from press to Reaper's first LED reply (15-50 ms in the 2026-11-23 capture).
- Each LED changes within about 0.1 s of Reaper's LED line.

**If it fails:** No board line when a footswitch is pressed: the board is not being read; check Nathan's bench test page 1 shows the switch. Two press lines per press: switch bounce longer than 20 ms; raise `DEBOUNCE_READS` in [src/footswitch.c](src/footswitch.c). Lines appear but an LED is wrong: compare the `REAPER -> BOARD` LED lines with the table above, and check the status LED is not at 5 Hz. LED4 slow after stopping a **recording**: look at the log between the Stop press and `Stop LED on`. If there are no `REAPER -> BOARD` lines at all in that gap (not even meters), Reaper itself was busy (4.4 s on 2026-11-23), for example showing a dialog about the recorded files; that is not the board.

### L5. Arm (SW1) and mute (F1, F2)

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:**
1. Disarm and unmute all tracks in Reaper.
2. Press and release SW1 twice, a second apart.
3. Press and release panel F1 twice, then F2 twice.

**Pass:**
- Each SW1 press: `90 00 7F  Rec strip 1 press`, then Reaper toggles track 1's arm and replies `Rec strip 1 LED on` (armed) or `off`. **LED1 follows**: on after the first press, off after the second.
- Each F1 press: `90 10 7F  Mute strip 1 press`, then Reaper toggles track 1's mute button and replies `Mute strip 1 LED on` (muted) or `off`. Track 1's arm does not change.
- F2 does the same for track 2 with `90 11` and `Mute strip 2`.
- No footswitch LED changes for F1 or F2.

**If it fails:** The wrong track arms or mutes: the surface offset is not 0, or the bank has moved. F1 still arms track 1: U1 is running revision 4 or older.

### L6. LEDs follow changes made in Reaper

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:**
1. In Reaper, start playback with the spacebar, then stop it with the spacebar.
2. Arm and disarm track 1 with the mouse.

**Pass:** The LEDs change with Reaper even though no footswitch was pressed: LED3 on while playing, LED4 on when stopped, LED1 on while track 1 is armed. This shows the receive parser works.

### L7. Pause (decides `PAUSE_NOTE`)

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

Reaper's MCU code has no Pause button. SW3 sends `PAUSE_NOTE` while playing; it is set to Play (`0x5E`).

**Result so far (2026-11-23 capture):** while **recording**, a second SW3 press paused: Reaper replied `Record LED on`, `Play LED on`, `Stop LED on` and the timecode stopped. So `PAUSE_NOTE` stays Play. Still to check with this test: pausing plain playback (not recording), and resuming with a third press.

**Steps:**
1. Press SW3 (Play). Let it play 3 s.
2. Press SW3 again. Note what the play cursor does, the LED lines and LED3.
3. Press SW3 a third time.

**Pass (record the result):**
- **If step 2 pauses** (the cursor stops in place, Reaper replies `Play LED on` and `Stop LED on`, LED3 blinks) and step 3 resumes: done, leave `PAUSE_NOTE` as it is.
- **If step 2 does nothing or restarts:** in [src/surface.c](src/surface.c) set `PAUSE_NOTE` to `0x66` (a note Reaper's MCU code ignores) and rebuild. In Reaper: Preferences, MIDI Devices, enable `Board_to_Reaper`'s input for control messages; then Actions, find "Transport: Pause", Add shortcut, and press SW3 while Reaper is playing to learn the note. Add `0x66` to `MVP_NOTES` in the monitor. Repeat this test. `VERIFY:` that Reaper accepts the same port for both the surface and the action.

### L8. Panel transport still works

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** Press D-pad CENTER, wait 2 s, press DOWN. Then press UP with track 1 armed, wait 2 s, press DOWN.

**Pass:** The same messages, Reaper behavior and LEDs as SW3, SW4 and SW2 in L4 (CENTER always sends Play; it does not toggle Pause).

### L9. Touch sensors

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:**
1. Touch fader 1's knob without moving it for 2 s, then let go. Repeat on fader 2.
2. Touch fader 1's knob and hold it for 70 s without moving it.

**Pass:**
- Step 1: `Fader n touch press` within about 0.2 s of touching, `release` within about 0.2 s of letting go, no fader lines.
- Step 2: after roughly 60 s a `touch release` appears while your hand is still on the knob. That is the AT42QT1010's maximum on-time (Hardware_Map 3.5), not a firmware fault. Record the time.

**If it fails:** No touch lines: check `T1:HELD` / `T2:HELD` on Nathan's bench test page 0.

### L10. Faders control track volumes

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** Move each fader slowly bottom to top over about 3 s, let go, then quickly top to bottom. Watch tracks 1, 2 and 3.

**Pass:**
- Each move starts with `Fader n touch press` before the first `Fader n = ...` line and ends with its release after you let go and the fader is still for 0.25 s.
- Values rise as the fader rises. Consecutive fader lines for one fader are at least 0.010 s apart.
- Reaper echoes `REAPER -> BOARD  Fader n = ...` lines (normal: it reports every volume change back).
- Fader 1 moves track 1 only, fader 2 track 2 only; track 3 never changes. No `WARNING` or `UNEXPECTED`.

### L11. No messages at rest

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** Leave everything untouched for 60 s with Reaper stopped.

**Pass:** No `BOARD -> REAPER` lines during the 60 s.

**If it fails:** Fader lines with no one touching: raise `FADER_DEADBAND` to 6-8 or `FADER_SAMPLES` to 8 in [src/fader.c](src/fader.c).

### L12. Fader ends (calibration check)

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** Push each fader to its bottom stop, then its top stop; note the last `Fader n =` value at each.

**Pass:** Bottom reads `= 0` and top `= 16383` on both faders.

**If it fails:** Set `FADERn_ADC_MIN` to 0 and `FADERn_ADC_MAX` to 1023 in [src/fader.c](src/fader.c), reflash, note the "ADC about" value at each stop, then set MIN to the highest bottom value + 2 and MAX to the lowest top value - 2. If the top reads low, set `FADER_INVERT` to 1.

### L13. Reaper's traffic to the board

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Setup:** Restart the monitor with `--verbose --log loopmidi_run2.txt`.

**Steps:** Start playback with SW3 and let it play for 5 minutes, pressing footswitches and moving faders now and then. Press Ctrl+C.

**Pass:** Meter and timecode lines stream past; the footswitches, LEDs and faders keep working; the status LED stays at 1 Hz; the summary's peak Reaper-to-board rate is well under 3,125 bytes/s (749 bytes/s on 2026-11-23). Record it.

**If it fails:** The board stops responding during playback: note the time and report it. Status LED at 5 Hz: the receive buffer filled at some point; note what was pressed just before.

### L14. Footswitch board absent

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:**
1. Turn the board off, unplug the footswitch board's patch cable, turn the board on.
2. Use the D-pad, F1 and both faders.
3. Turn the board off, plug the patch cable back in, turn it on.

**Pass:** Step 2 works normally without the footswitch board. After step 3, L3's LED4 behavior is back.

### L15. Board reset and KB2040 replug

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:**
1. Arm track 1 and start playback, then press SW2 on the class board (reset).
2. Press SW4, then SW3.
3. Unplug the KB2040's USB for 5 s and plug it back in; restart the monitor if needed; press SW3.

**Pass:** After the reset, LED1 is back on within about 1 s (Reaper resends the track state). LED4 is on and LED3 off even though Reaper is still playing: this is the known limit, since Reaper does not resend the transport state and the firmware assumes "stopped". After step 2 the transport LEDs are right again. After the replug, restarting the monitor is enough.

### L16. 30-minute run

**Firmware:** Required: revision 5 on U1. Required: the bridge on the KB2040.

**Steps:** Run the monitor with `--log loopmidi_30min.txt`, loop playback, and every few minutes use each footswitch and both faders. After 30 minutes press Ctrl+C.

**Pass:** Everything keeps working, the LEDs always match Reaper, and the summary shows `UNEXPECTED: 0   warnings: 0`. Keep the log (outside the repository, or uncommitted).

---

## Results log

| Test | Date | By | Result | Measured / notes |
|---|---|---|---|---|
| L0 | | | | |
| L1 | | | | |
| L2 | | | | KB2040 port name: |
| L3 | | | | |
| L4 | | | | Press to LED reply: s |
| L5 | | | | |
| L6 | | | | |
| L7 | | | | Second SW3 press: pauses / nothing / restarts. `PAUSE_NOTE` used: |
| L8 | | | | |
| L9 | | | | Touch delay: s; on-time limit: s |
| L10 | | | | Minimum spacing between fader lines: s |
| L11 | | | | |
| L12 | | | | Fader 1 ends: / ; fader 2 ends: / |
| L13 | | | | Peak Reaper -> board: bytes/s |
| L14 | | | | |
| L15 | | | | |
| L16 | | | | Summary line: |
