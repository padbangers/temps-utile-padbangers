#!/usr/bin/env python3
"""Check that presets of an older firmware still load.

Simulates the byte layout of SettingsBase::Save() for one Clock_channel record,
in every channel mode, and compares two versions of APP_CLK.ino:

    git show 48f5599:soft/t_u_REV/APP_CLK.ino > old.ino
    python3 preset_layout.py old.ino ../../soft/t_u_REV/APP_CLK.ino
"""
import re
import sys

SIZES = {"U8": 1, "I8": 1, "U16": 2, "I16": 2, "U32": 4, "I32": 4}
NEW_SETTING = "CHANNEL_SETTING_NOISE_TYPE"


def strip_comments(text):
    return re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", text, flags=re.S))


def default_variant(text):
    """drop #ifdef branches (MOD_OFFSET, MODEL_2TT), keep #else"""
    out, stack = [], []
    for line in text.splitlines():
        word = line.strip()
        if word.startswith("#if"):
            stack.append(False)
        elif word.startswith("#else"):
            stack[-1] = True
        elif word.startswith("#endif"):
            stack.pop()
        elif all(stack):
            out.append(line)
    return "\n".join(out)


def parse(path):
    text = strip_comments(open(path, encoding="utf-8").read())
    names = re.findall(r"CHANNEL_SETTING_\w+", re.search(r"enum ChannelSetting\s*\{(.*?)\}", text, re.S)[1])
    names.remove("CHANNEL_SETTING_LAST")
    table = re.search(r"SETTINGS_DECLARE\(Clock_channel.*?\{\n(.*?)\n\};", text, re.S)[1]
    rows = [l for l in default_variant(table).splitlines() if "STORAGE_TYPE_" in l]
    assert len(names) == len(rows), f"{path}: {len(names)} settings, {len(rows)} rows"
    settings = []
    for name, row in zip(names, rows):
        mode = re.search(r"VALID_IF\(CHANNEL_SETTING_MODE, CLOCKMODE::(\w+)\)", row)
        settings.append((name, re.search(r"STORAGE_TYPE_(\w+)", row)[1], mode and mode[1]))
    modes = re.findall(r"\w+", re.search(r"enum class CLOCKMODE[^{]*\{(.*?)\}", text, re.S)[1])
    return settings, [m for m in modes if m != "LAST"]


def layout(settings, mode):
    positions, size, half = {}, 0, False
    for name, kind, only_in in settings:
        if kind == "NOP" or (only_in and only_in != mode):
            continue
        if kind == "U4":
            positions[name] = (kind, size - 1, "low") if half else (kind, size, "high")
            size += not half
            half = not half
        else:
            half = False
            positions[name] = (kind, size, "all")
            size += SIZES[kind]
    return positions, size, half


def main():
    old, modes = parse(sys.argv[1])
    new, new_modes = parse(sys.argv[2])
    errors = [] if modes == new_modes else ["channel modes changed"]
    for mode in modes:
        old_pos, old_size, spare = layout(old, mode)
        new_pos, new_size, _ = layout(new, mode)
        moved = [n for n in old_pos if new_pos.get(n) != old_pos[n]]
        if moved:
            errors.append(f"{mode}: moved: {', '.join(moved)}")
        if old_size != new_size:
            errors.append(f"{mode}: record is {new_size} bytes, was {old_size}")
        if mode == "DAC" and not (spare and new_pos.get(NEW_SETTING) == ("U4", old_size - 1, "low")):
            errors.append(f"DAC: {NEW_SETTING} is not in the spare nibble: {new_pos.get(NEW_SETTING)}")
        print(f"{mode:7} {new_size} bytes, {len(old_pos)} old settings compared")
    print("\n".join(["FAILED"] + errors) if errors else "ALL PASSED")
    return bool(errors)


sys.exit(main())
