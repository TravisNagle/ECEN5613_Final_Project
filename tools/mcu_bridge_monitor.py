"""
File        : mcu_bridge_monitor.py
Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
Revision    : 4, 2026-11-23: expects firmware revision 5 (F1/F2 send mute 0x10/0x11;
              nothing sends rec-arm strip 2, 0x01, any more).
              3, 2026-11-23: expects firmware revision 3 (MCU hello SysEx at start).
              2, 2026-11-23: firmware revision 2 (buttons, two faders).
              1, 2026-11-23: first version
Project     : ECEN 5613 final project, PC-side test tool
Description : Pass-through monitor between the board's KB2040 USB-MIDI port
              and Reaper's Mackie Control (MCU) surface, over two loopMIDI
              ports. Every message is forwarded unchanged and printed with a
              timestamp and its MCU meaning, so the board can be tested
              against Reaper without MIDI-OX.
                KB2040 in  -> print -> loopMIDI "Board_to_Reaper" -> Reaper MCU input
                Reaper MCU output -> loopMIDI "Reaper_to_Board" -> print -> KB2040 out
              Reaper's surface stays on the two loopMIDI ports, so its settings
              do not change between runs.
              Checks against firmware revision 5: the board should only send
              the MCU hello SysEx at start-up, rec-arm for strip 1 (note 0x00),
              mute for strips 1-2 (0x10/0x11), Record/Play/Stop (0x5F/0x5E/0x5D), fader touch
              (0x68/0x69) and pitch bend on channels 1-2; anything else is
              flagged UNEXPECTED, and a fader move without a touch-on before it
              is flagged. If PAUSE_NOTE in firmware/src/surface.c is changed to
              a spare note, add that note to MVP_NOTES.
Status      : DRAFTED, not yet run
Leveraged   : port lookup by name hint and hex formatting follow an earlier
              loopMIDI demo script by the same author (not part of the
              project); uses the mido library. MCU message meanings from
              Reaper's csurf_mcu.cpp (reaper-sdk, lines 12-106, 1161-1182, 1320-1327)
Usage       : py -3 -m pip install mido python-rtmidi
              py -3 tools/mcu_bridge_monitor.py [--board NAME] [--verbose] [--log FILE]
              Ctrl+C prints a summary and closes the ports.
"""

import argparse
import sys
import threading
import time

try:
    import mido
except ImportError:
    sys.exit("Missing packages. Run:  py -3 -m pip install mido python-rtmidi")

BOARD_HINTS = ["KB2040", "CircuitPython"]   # tried in order unless --board is given
TO_REAPER_HINT = "Board_to_Reaper"
FROM_REAPER_HINT = "Reaper_to_Board"

# What firmware revision 5 sends (firmware/src/surface.c, fader.c)
MVP_NOTES = {0x00, 0x10, 0x11, 0x5D, 0x5E, 0x5F, 0x68, 0x69}
MVP_PITCH_CHANNELS = {0, 1}
MCU_HELLO_PREFIX = [0x00, 0x00, 0x66, 0x14, 0x01]   # F0 00 00 66 14 01 ... F7 (csurf_mcu.cpp:16)

MCU_NOTE_NAMES = {0x5B: "Rewind", 0x5C: "Fast forward", 0x5D: "Stop", 0x5E: "Play",
                  0x5F: "Record", 0x2E: "Bank left", 0x2F: "Bank right",
                  0x30: "Channel left", 0x31: "Channel right", 0x70: "Master touch"}

start = time.monotonic()
print_lock = threading.Lock()
log_file = None
verbose = False

stats = {"board_msgs": 0, "board_bytes": 0, "reaper_msgs": 0, "reaper_bytes": 0,
         "reaper_hidden": 0, "unexpected": 0, "warnings": 0, "peak_board_per_s": 0,
         "peak_reaper_bytes_per_s": 0}
window = {"t": 0, "board": 0, "reaper_bytes": 0}
touch_on = {}       # fader index -> True while the board says it is touched


def find_port(names, hints, kind):
    for hint in hints:
        for n in names:
            if hint.lower() in n.lower():
                return n
    with print_lock:
        print(f"\nCould not find a {kind} port containing any of {hints}.")
        print(f"Available {kind} ports:")
        for n in names:
            print("   ", n)
    sys.exit("Create the loopMIDI ports, plug in the KB2040, or pass --board with part of its name.")


def hexs(msg):
    return " ".join(f"{b:02X}" for b in msg.bytes())


def mcu_meaning(msg, from_reaper=False):
    """Short description of a message in MCU terms. Reaper's notes set LEDs (csurf_mcu.cpp:22)."""
    if msg.type == "note_on":
        n, v = msg.note, msg.velocity
        labels = {127: "LED on", 0: "LED off", 1: "LED blink"} if from_reaper else {127: "press", 0: "release"}
        state = labels.get(v, f"vel {v}")
        if n <= 0x07:
            name = f"Rec strip {n + 1}"
        elif n <= 0x0F:
            name = f"Solo strip {n - 0x08 + 1}"
        elif n <= 0x17:
            name = f"Mute strip {n - 0x10 + 1}"
        elif n <= 0x1F:
            name = f"Select strip {n - 0x18 + 1}"
        elif 0x68 <= n <= 0x6F:
            name = f"Fader {n - 0x68 + 1} touch"
        else:
            name = MCU_NOTE_NAMES.get(n, f"note 0x{n:02X}")
        return f"{name} {state}"
    if msg.type == "pitchwheel":
        value = msg.pitch + 8192                # mido gives -8192..8191
        fader = "master" if msg.channel == 8 else str(msg.channel + 1)
        adc = round(value * 1023 / 16383)       # valid with the default calibration
        return f"Fader {fader} = {value} ({value * 100 / 16383:.0f} %, ADC about {adc})"
    if msg.type == "aftertouch":
        return "meter"
    if msg.type == "control_change":
        if 0x40 <= msg.control <= 0x4B:
            return "timecode digit"
        if 0x30 <= msg.control <= 0x37:
            return "V-pot ring"
        return f"CC {msg.control}"
    if msg.type == "sysex":
        data = msg.data
        if len(data) > 5 and list(data[:5]) == [0x00, 0x00, 0x66, 0x14, 0x12]:
            text = bytes(b for b in data[6:] if 32 <= b < 127).decode("ascii")
            return f"LCD text at {data[5]}: '{text[:40]}'"
        if list(data[:5]) == MCU_HELLO_PREFIX:
            return "MCU hello (surface started; Reaper resends its state)"
        return f"SysEx ({len(data)} bytes)"
    return msg.type


def is_noise(msg):
    return (msg.type in ("aftertouch", "sysex", "clock", "active_sensing")
            or (msg.type == "control_change" and 0x30 <= msg.control <= 0x4B))


def emit(line):
    with print_lock:
        print(line)
        if log_file:
            log_file.write(line + "\n")
            log_file.flush()


def tick_rates(now, board_inc=0, reaper_bytes_inc=0):
    if now - window["t"] >= 1.0:
        stats["peak_board_per_s"] = max(stats["peak_board_per_s"], window["board"])
        stats["peak_reaper_bytes_per_s"] = max(stats["peak_reaper_bytes_per_s"], window["reaper_bytes"])
        window.update(t=now, board=0, reaper_bytes=0)
    window["board"] += board_inc
    window["reaper_bytes"] += reaper_bytes_inc


def check_board_msg(msg):
    """Return a list of flags for a message the board sent."""
    flags = []
    if msg.type == "note_on" and msg.channel == 0 and msg.note in MVP_NOTES:
        if 0x68 <= msg.note <= 0x6F:
            touch_on[msg.note - 0x68] = msg.velocity >= 0x7F
    elif msg.type == "pitchwheel" and msg.channel in MVP_PITCH_CHANNELS:
        if not touch_on.get(msg.channel, False):
            flags.append("WARNING: fader move without touch-on")
    elif msg.type == "sysex" and list(msg.data[:5]) == MCU_HELLO_PREFIX:
        pass
    else:
        flags.append("UNEXPECTED for firmware revision 2")
    return flags


def make_board_handler(to_reaper):
    def handler(msg):
        now = time.monotonic()
        to_reaper.send(msg)
        stats["board_msgs"] += 1
        stats["board_bytes"] += len(msg.bytes())
        tick_rates(now, board_inc=1)
        flags = check_board_msg(msg)
        stats["unexpected"] += sum("UNEXPECTED" in f for f in flags)
        stats["warnings"] += sum("WARNING" in f for f in flags)
        line = f"{now - start:9.3f}  BOARD  -> REAPER  {hexs(msg):<12} {mcu_meaning(msg)}"
        emit(line + ("   <-- " + "; ".join(flags) if flags else ""))
    return handler


def make_reaper_handler(to_board):
    def handler(msg):
        now = time.monotonic()
        to_board.send(msg)
        n = len(msg.bytes())
        stats["reaper_msgs"] += 1
        stats["reaper_bytes"] += n
        tick_rates(now, reaper_bytes_inc=n)
        if not verbose and is_noise(msg):
            stats["reaper_hidden"] += 1
            return
        emit(f"{now - start:9.3f}  REAPER -> BOARD   {hexs(msg)[:36]:<12} {mcu_meaning(msg, from_reaper=True)}")
    return handler


def main():
    global log_file, verbose
    ap = argparse.ArgumentParser(description="KB2040 <-> loopMIDI <-> Reaper MCU pass-through monitor")
    ap.add_argument("--board", help="part of the KB2040's MIDI port name (default: tries KB2040, CircuitPython)")
    ap.add_argument("--verbose", action="store_true", help="also print meters, timecode, V-pot and LCD SysEx")
    ap.add_argument("--log", help="append every printed line to this file")
    args = ap.parse_args()
    verbose = args.verbose
    hints = [args.board] if args.board else BOARD_HINTS

    ins, outs = mido.get_input_names(), mido.get_output_names()
    board_in_name = find_port(ins, hints, "board input")
    board_out_name = find_port(outs, hints, "board output")
    to_reaper_name = find_port(outs, [TO_REAPER_HINT], "loopMIDI output")
    from_reaper_name = find_port(ins, [FROM_REAPER_HINT], "loopMIDI input")

    try:
        board_out = mido.open_output(board_out_name)
        to_reaper = mido.open_output(to_reaper_name)
        board_in = mido.open_input(board_in_name, callback=make_board_handler(to_reaper))
        from_reaper = mido.open_input(from_reaper_name, callback=make_reaper_handler(board_out))
    except Exception as e:      # mido raises IOError, python-rtmidi its own error types
        sys.exit(f"Could not open a port ({e}). Only one program can open the KB2040 at a time: "
                 "disable it in Reaper's MIDI Devices and close MIDI-OX.")

    if args.log:
        log_file = open(args.log, "a", encoding="utf-8")
    emit(f"Board in:  {board_in_name}\nBoard out: {board_out_name}\n"
         f"To Reaper: {to_reaper_name}\nFrom Reaper: {from_reaper_name}\n"
         f"Meters, timecode and LCD text are {'shown' if verbose else 'hidden (use --verbose)'}. Ctrl+C to stop.\n")

    try:
        while True:
            time.sleep(0.5)
            tick_rates(time.monotonic())
    except KeyboardInterrupt:
        pass
    finally:
        for port in (board_in, from_reaper, board_out, to_reaper):
            port.close()
        elapsed = time.monotonic() - start
        emit(f"\nSummary after {elapsed:.0f} s:"
             f"\n  board -> Reaper: {stats['board_msgs']} messages, {stats['board_bytes']} bytes,"
             f" peak {stats['peak_board_per_s']} messages/s"
             f"\n  Reaper -> board: {stats['reaper_msgs']} messages ({stats['reaper_hidden']} hidden),"
             f" {stats['reaper_bytes']} bytes, peak {stats['peak_reaper_bytes_per_s']} bytes/s"
             f" (the UART carries at most 3,125 bytes/s)"
             f"\n  UNEXPECTED: {stats['unexpected']}   warnings: {stats['warnings']}")
        if log_file:
            log_file.close()


if __name__ == "__main__":
    main()
