#!/usr/bin/env python3
"""Replay the same buttons in native versus and the US reference.

Use the US BIN alone with --native-only, or also supply external top00
and ez00 headless builds for a fresh comparison. See docs/native-versus.md.
"""
from __future__ import annotations

import argparse
import hashlib
from itertools import groupby
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

import check_fighter as trial

# Match the US title loader to the native starting pose, 129 ticks into
# the pre-fight idle. Wall-clock disc load time varies by pair. Only the
# test harness knows the title frame number.
START = 1421
OPENING = {
    (9, 4): 1428, (2, 6): 1413,
    (4, 14): 1420, (14, 14): 1410, (11, 1): 1400, (7, 2): 1410,
    (10, 13): 1414, (3, 8): 1414, (15, 9): 1416, (16, 6): 1426,
    (17, 19): 1404, (12, 14): 1404, (12, 11): 1387, (12, 12): 1413, (14, 12): 1404,
}
# Nonstandard records come from the US costume selector. Keep this mapping
# independent of the C selector so the test exercises the chosen disc records.
THIRD = {1: 252, 2: 258, 3: 243, 4: 261, 6: 249, 7: 255, 8: 231, 9: 264, 10: 246, 11: 240}
ALTERNATES = {
    # two fighter IDs, zero-based outfit, title frame at the end of warmup
    "tifa-han-2": (11, 1, 1, 1399), "doza-godhand-2": (7, 2, 1, 1409),
    "cloud-sephiroth-2": (10, 13, 1, 1414), "lee-yoko-2": (3, 8, 1, 1414),
    "clair-jo-2": (15, 9, 1, 1417), "yuffie-sasuke-2": (16, 6, 1, 1425),
    "vincent-zack-2": (17, 19, 1, 1402), "koji-inoba-2": (14, 4, 1, 1421),
    "han-godhand-3": (1, 2, 2, 1412), "lee-inoba-3": (3, 4, 2, 1422),
    "sasuke-doza-3": (6, 7, 2, 1417), "yoko-jo-3": (8, 9, 2, 1420),
    "cloud-tifa-3": (10, 11, 2, 1393),
}
STATE = struct.Struct("<92i")
JOINT = struct.Struct("<10h3i")
RECORD = STATE.size + 70*JOINT.size
BUTTONS = dict(left=1, right=2, up=4, down=8, triangle=16, square=16, cross=32, r2=64, l2=128, circle=256)
KICKS = "\n".join(f"{t} right 10\n{t+34} cross 6" for t in range(1500, 3286, 94))
FISTS = "\n".join(f"{t} right 9\n{t+27} triangle 6" for t in range(1610, 2350, 82))
JUMPS = "\n".join(f"{1500+100*i} l2 {hold}" for i, hold in enumerate((1, 4, 5, 8, 10, 13, 24)))
BOTH = "1500 left 8"
BASE = "1500 right 10\n1560 triangle 6\n1650 right 10\n1690 cross 5"
COMBINATION = ("1500 right 10\n1560 triangle 4\n1572 triangle 4\n1640 cross 7\n1720 l2 2",
               "1500 left 8\n1610 triangle 4\n1680 cross 4\n1750 l2 3")
ROPES = ("1500 up 37\n1560 right 76\n1670 down 43\n1745 triangle 5\n1825 left 10\n"
         "1880 cross 6\n1960 down 40\n2060 right 54\n2170 up 50",
         "1605 l2 4\n1795 down 6\n2010 r2 62")
CASES = {
    "knockout": (14, 4, 3286, KICKS, BOTH),
    "mirror-ko": (14, 14, 3286, KICKS, BOTH),
    "link": (14, 4, 2190, "1500 right 10\n1560 triangle 4\n1572 triangle 4\n1591 triangle 4\n"
             "1720 right 10\n1770 cross 4\n1788 cross 3\n1920 right 12\n1970 triangle 3\n1989 cross 3", BOTH),
    "counter": (14, 4, 1780, BASE.replace("triangle 6", "triangle 10"),
                BOTH + "\n1567 cross 10\n1694 triangle 8"),
    "reverse": (4, 14, 1780, BASE, BOTH + "\n1556 square 40"),
    "mirror": (14, 14, 1780, BASE, BOTH),
    "guard": (14, 4, 2360, "1500 right 10\n1560 triangle 6\n" + FISTS, BOTH),
    "run": (14, 4, 2300, "1500 up 75\n1630 down 99\n1780 left 124\n1950 right 143\n2160 down 88", ""),
    "mobility": (14, 4, 2230, "1500 r2 47\n1600 l2 7\n1710 up 55\n1810 left 22\n"
                 "1910 right 22\n2010 down 12\n2110 right 56",
                 "1500 l2 5\n1600 r2 30\n1710 down 6\n1810 up 18\n1910 left 9\n"
                 "2010 right 34\n2110 down 45"),
    "tifa-han": (11, 1, 1839, *COMBINATION),
    "doza-godhand": (7, 2, 1839, *COMBINATION),
    "cloud-sephiroth": (10, 13, 1839, *COMBINATION),
    "lee-yoko": (3, 8, 1839, *COMBINATION),
    "clair-jo": (15, 9, 1839, *COMBINATION),
    "yuffie-sasuke": (16, 6, 1839, *COMBINATION),
    "vincent-zack": (17, 19, 1839, *COMBINATION),
    "django-koji": (12, 14, 1839, *COMBINATION),
    "django-guard": (14, 12, 3970,
                     "1500 right 10\n1560 triangle 5\n1620 cross 5\n1700 cross 8\n1790 triangle 6" +
                     "".join(f"\n{n} right 8\n{n+40} cross 5" for n in range(1900, 3900, 115)),
                     "1500 left 10\n1600 r2 180\n1850 up 43"),
    "django-mirror": (12, 12, 2370,
                      "1500 right 12\n1540 triangle 5\n1565 triangle 5\n1660 cross 5\n"
                      "1740 right 30\n1780 cross 4\n1850 left 36\n1930 triangle 5\n"
                      "2020 r2 99\n2135 left 55\n2220 triangle 5",
                      "1500 left 8\n1640 triangle 5\n1890 right 23\n2040 left 28\n2080 cross 7"),
    "jumps": (12, 11, 2145, JUMPS, JUMPS),
}
for case in ("tifa-han", "doza-godhand", "cloud-sephiroth", "lee-yoko", "clair-jo",
             "yuffie-sasuke", "vincent-zack", "django-koji", "koji-inoba"):
    one, two = CASES[case if case != "koji-inoba" else "knockout"][:2]
    CASES["ropes-" + case] = (one, two, 2290, *ROPES)
for case, (p1, p2, _, _) in ALTERNATES.items():
    CASES[case] = (p1, p2, 1839, *COMBINATION)

# The same reach and input on both sides. Observe the entire release,
# including the partner's return to stance after a knockdown. Django
# has his own strike on this chord and cannot be held in a human grip.
GRAB = "r2 triangle cross"
DUOS = ((14, 4), (11, 1), (7, 2), (10, 13), (3, 8), (15, 9), (16, 6), (17, 19), (12, 14))


def chord(keys: str, time: int = 1560, hold: int = 5) -> str:
    return "\n".join(f"{time} {key} {hold}" for key in keys.split())


def close_range(keys: str, side: int, hold: int = 5) -> tuple[str, str]:
    inputs = ["1500 right 10", BOTH]
    inputs[side] += "\n" + chord(keys, hold=hold)
    return inputs[0], inputs[1]


CASES["grab-miss"] = (14, 4, 1720, chord(GRAB, 1500), "")
for one, two in DUOS:
    for side, who in enumerate((one, two)):
        label = "vs-django" if (one, side) == (12, 1) else str(who)
        CASES["grab-" + label] = (one, two, 2260 if who == 14 else 2160, *close_range(GRAB, side))

# Start from both openings. Press Circle only on the side under test.
for one, two in DUOS:
    for side, who in enumerate((one, two)):
        if one == 12 and side == 1:  # Koji already tested against Inoba
            continue
        near = close_range("circle", side)
        far = ["", ""]
        far[side] = chord("circle")
        CASES[f"power-{who}"] = (one, two, 2150, *near)
        CASES[f"ranged-{who}"] = (one, two, 2020, *far)
        if who not in (9, 10, 13, 19):
            continue
        # Jo changes form. Cloud, Sephiroth and Zack draw their weapons.
        forward = "left" if side else "right"
        for label, follow in (("again", chord("circle", 1630)),
                              ("advance", chord(forward, 1630, 15) + "\n" + chord("triangle", 1660)),
                              ("high", chord("triangle", 1630)), ("low", chord("cross", 1630))):
            buttons = list(near)
            buttons[side] += "\n" + follow
            end = 2080 if who == 9 and label == "high" else 1850
            CASES[f"power-{who}-{label}"] = (one, two, end, *buttons)
        if who in (10, 13):
            CASES[f"power-{who}-empty"] = (one, two, 2950, *near)

# Django reuses his launch animation when he hits the ropes. Check the
# second flight, floor damage, wake-up and return to the idle pose.
CASES["django-rebound"] = (12, 12, 2010, "", chord("circle"))
CASES["tifa-vs-django"] = (12, 11, 2010, *close_range("circle", 1))

# Interrupt the draw with a hit to the body. A later punch reaching
# only Cloud's blade should leave his weapon out and his health intact.
for label, pair, button, when in (("interrupt-cloud", (10, 13), "triangle", 1566),
                                  ("interrupt-lee", (3, 8), "cross", 1558),
                                  ("blade-contact", (10, 13), "triangle", 1630)):
    left, right = close_range("circle", 0)
    CASES[label] = (*pair, 1790, left, right + "\n" + chord(button, when))


# Test-only US selector inputs, live variants and observed warmup ticks
# for Koji/Inoba. Keep this independent of the native stage reader.
ARENAS = {
    # menu number, selector, loaded variant, last tick before the replay
    "arena-dome":        (1, 3, 26, 1421),
    "arena-roof":        (2, 9, 32, 1425),
    "arena-airship":     (3, 17, 40, 1410),
    "arena-hong-kong":   (4, 14, 37, 1417),
    "arena-train":       (5, 4, 4, 1411),
    "arena-colosseum":   (6, 7, 30, 1432),
    "arena-dig-site":    (7, 16, 39, 1415),
    "arena-shelter":     (8, 12, 35, 1413),
    "arena-elevator":    (9, 15, 15, 1413),
    "arena-underground": (10, 10, 33, 1430),
    "arena-computer":    (11, 5, 28, 1417),
}
for case, arena in list(ARENAS.items()):
    # Release the pad between legs, then start running in another
    # direction. The route covers straight and diagonal perimeter walls.
    edge = case.replace("arena-", "perimeter-")
    ARENAS[edge] = arena
    CASES[edge] = (14, 4, 1930, "1500 left 89\n1600 up 90\n1700 right 80\n1800 down 80",
                   "1500 right 89\n1600 down 90\n1700 left 80\n1800 up 80")
    CASES[case] = (14, 4, 1816, "1500 right 10\n1534 cross 6\n1628 right 15\n"
                   "1660 triangle 6\n1734 l2 5", "1500 left 8")

# Walk off, jump back, then send the other player down. A second
# crossing at speed also checks when to hold or skip a landing pose.
for course in ("colosseum", "elevator"):
    ARENAS["drop-"+course] = ARENAS["vault-"+course] = ARENAS["arena-"+course]
    CASES["drop-"+course] = (14, 4, 1890, "1500 down 85\n1500 left 85\n1610 up 160\n"
                             "1610 right 160\n1645 l2 9",
                             "1500 up 85\n1500 right 85\n1610 down 100\n1610 left 100")
    CASES["vault-"+course] = (14, 4, 1810, "1500 left 100\n1500 down 100\n1500 l2 9\n"
                              "1630 right 100\n1630 up 100\n1630 l2 14",
                              "1500 right 48\n1500 down 48\n1512 l2 3")
# On Roof the feet reach the platform before the predicted landing.
# Continue over the edge to check the fractional carry on descent.
ARENAS["vault-roof"] = ARENAS["arena-roof"]
CASES["vault-roof"] = (14, 4, 1875, "1500 up 135\n1527 l2 18\n1670 down 125", "")
ARENAS["vault-computer"] = ARENAS["arena-computer"]
CASES["vault-computer"] = (14, 4, 1810, "1500 left 52\n1500 up 52\n1518 l2 12\n"
                           "1640 down 120\n1640 right 120",
                           "1500 right 48\n1500 down 48\n1512 l2 3")


# Reuse the Dome button sequences on slanted axes and raised floors.
# The starting tick belongs to the course, even with the same outfits.
for action, base, courses in (
    ("throw", "grab-14", ("airship", "shelter")),
    ("throw", "grab-4", ("roof",)),
    ("catch", "power-4", ("train", "shelter")),
    ("blast", "power-14", ("airship", "shelter")),
    ("ranged", "ranged-14", ("shelter",)),
    ("link", "link", ("shelter",)),
    ("guard", "guard", ("shelter",)),
):
    for course in courses:
        trial_name = f"{action}-{course}"
        ARENAS[trial_name] = ARENAS["arena-"+course]
        CASES[trial_name] = CASES[base]


# Keep smaller runs convenient. The default still compares the entire set.
SUITES = {"baseline": tuple(CASES)}
ROSTER = [(one, two, side, who) for one, two in DUOS
          for side, who in enumerate((one, two)) if (one, side) != (12, 1)]


def add_suite(name: str, cases: dict) -> None:
    if name in SUITES or CASES.keys() & cases.keys():
        raise ValueError(f"duplicate versus trial in {name}")
    CASES.update(cases)
    SUITES[name] = tuple(cases)


def charge_trials() -> dict:
    """Exercise partial releases and forced casts with and without a run-in."""
    cases = {}
    for one, two, side, who in ROSTER:
        for tag, hold, end in (("hold", 62, 1870), ("max", 188, 2010)):
            commands = ["", ""]
            commands[side] = chord("circle", hold=hold)
            # Let Yoko run out of power and both long throws recover.
            if tag == "max" and who in (4, 8, 14):
                end = 2850
            cases[f"{tag}-{who}"] = (one, two, end, *commands)
        for tag, hold, end in (("charge", 46, 2020), ("ultimate", 180, 2230)):
            cases[f"{tag}-{who}"] = (one, two, end, *close_range("circle", side, hold))
    return cases


def combat_suites() -> None:
    """Replay both pads through the same input path as a local fight."""
    run, standing, jump, grab = {}, {}, {}, {}
    for one, two, side, who in ROSTER:
        forward, back = ("left", "right") if side else ("right", "left")
        for tag, key in (("high", "triangle"), ("low", "cross"), ("power", "circle"),
                         ("grab", GRAB)):
            pad = ["", ""]
            pad[side] = chord(key, 1512, 6) + "\n" + chord(forward, 1500, 20)
            run[f"running{tag}-{who}"] = (one, two, 1975, *pad)
        for tag, length, time, keys, hold, end in (
                ("runningduck", 19, 1513, "r2 triangle", 6, 1950),
                ("chargedrush", 23, 1512, "circle", 64, 2000)):
            pad = ["", ""]
            pad[side] = chord(forward, 1500, length) + "\n" + chord(keys, time, hold)
            run[f"{tag}-{who}"] = (one, two, end, *pad)
        for tag, key in (("high", "triangle"), ("low", "cross")):
            standing[f"back{tag}-{who}"] = (one, two, 1940, *close_range(back + " " + key, side, 6))
            for prefix, keys, hold in (("forward", forward + " " + key, 6),
                                       ("duck", "r2 " + key, 6), ("charged", key, 85)):
                standing[f"{prefix}{tag}-{who}"] = (one, two, 1975, *close_range(keys, side, hold))
        standing[f"sidehigh-{who}"] = (one, two, 1920, *close_range("up triangle", side, 6))
        for tag, keys in (("high", "triangle circle"), ("low", "cross circle")):
            standing[f"{tag}power-{who}"] = (one, two, 1920, *close_range(keys, side))
        standing[f"sidepower-{who}"] = (one, two, 1950, *close_range("up circle", side, 6))
        for tag, direction in (("forward", forward), ("back", back)):
            commands = close_range(direction + " circle", side, 6)
            standing[f"{tag}power-{who}"] = (one, two, 1975, *commands)
        for tag, key, end in (("jump-high", "triangle", 1870), ("jump-low", "cross", 1870),
                              ("airpower", "circle", 1975)):
            pad = list(close_range("l2", side, 13))
            pad[side] += "\n" + chord(key, 1575)
            jump[f"{tag}-{who}"] = (one, two, end, *pad)
        pad = list(close_range("l2", side, 13))
        pad[side] += "\n" + chord("cross", 1600, 6)
        jump[f"landinglow-{who}"] = (one, two, 1950, *pad)
        pad = ["", ""]
        pad[side] = f"1500 {forward} 32\n1517 l2 6\n1532 circle 6"
        jump[f"rushpower-{who}"] = (one, two, 2010, *pad)
        for tag, hold, when, keys, duration, end in (
                ("longkick", 40, 1580, "cross", 6, 1940),
                ("jumpgrab", 6, 1582, GRAB, 5, 2010),
                ("airguard", 6, 1581, "triangle", 7, 1950)):
            pad = list(close_range("l2", side, hold))
            pad[side] += "\n" + chord(keys, when, duration)
            if tag == "airguard":
                pad[1-side] += "\n" + chord("r2", 1550, 90)
            jump[f"{tag}-{who}"] = (one, two, end, *pad)
        for tag, near, hold, when, duration, end in (
                ("shortair", True, 3, 1574, 6, 1960),
                ("heldair", True, 13, 1575, 36, 1975), ("farair", False, 13, 1575, 5, 1960)):
            pad = list(close_range("l2", side, hold)) if near else ["", ""]
            if not near:
                pad[side] = chord("l2", hold=hold)
            pad[side] += "\n" + chord("circle", when, duration)
            jump[f"{tag}-{who}"] = (one, two, end, *pad)
        pad = ["", ""]
        pad[side] = "\n".join((chord(forward, 1500, 32), chord("l2", 1517, 6),
                               chord("triangle", 1532, 4)))
        jump[f"runjump-{who}"] = (one, two, 1840, *pad)
        jump[f"powerjump-{who}"] = (one, two, 1975, *close_range("circle l2", side, 6))
        pad = list(close_range("r2", side, 40))
        pad[side] += "\n" + chord("circle", 1578, 12)
        jump[f"latechord-{who}"] = (one, two, 1940, *pad)
        jump[f"chordhold-{who}"] = (one, two, 1870, *close_range("r2 circle", side, 18))
        jump[f"guardjump-{who}"] = (one, two, 1950, *close_range("r2 circle", side, 6))
        grab[f"forwardgrab-{who}"] = (one, two, 2060, *close_range(GRAB + " " + forward, side, 6))
        grab[f"backgrab-{who}"] = (one, two, 2020, *close_range(GRAB + " " + back, side, 8))
        grab[f"sidegrab-{who}"] = (one, two, 2090, *close_range(GRAB + " up", side, 6))
        pad = list(close_range(GRAB, side, 6))
        pad[1-side] += "\n" + chord("r2", 1566, 10)
        grab[f"defendgrab-{who}"] = (one, two, 1975, *pad)
        pad = list(close_range(GRAB, side, 6))
        pad[1-side] += "\n" + chord("r2", 1540, 80)
        grab[f"grabguard-{who}"] = (one, two, 2230, *pad)
    for name, cases in (("standing", standing), ("run", run), ("air", jump), ("throws", grab)):
        add_suite(name, cases)


def string_trials(strings: tuple[str, ...]) -> dict:
    """Deliberately press early. The action stream determines the actual link tick."""
    cases = {}
    buttons = {"h": "triangle", "l": "cross", "p": "circle"}
    for one, two, side, who in ROSTER:
        for tag in strings:
            pad = list(close_range(buttons[tag[0]], side, 4))
            second, third = (1572, 1590) if tag[0] == "h" else (1576, 1595)
            for key, time in zip(tag[1:], (second, third)):
                pad[side] += "\n" + chord(buttons[key], time, 4)
            cases[f"{tag}-{who}"] = (one, two, 1910, *pad)
    return cases


def pressure_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        pad = ["", ""]
        pad[side] = chord("cross", 1560, 5)
        pad[1-side] = chord("right" if side else "left", 1552, 28)
        cases[f"approach-{who}"] = (one, two, 1970, *pad)
        cases[f"heavy-{who}"] = (one, two, 1980, *close_range("triangle cross", side, 6))
        for tag, attack, hold, response, end in (
                ("highblock", "triangle", 5, chord("r2", 1563, 55), 1920),
                ("highguard", "triangle", 4, chord("r2", 1540, 70), 1880),
                ("antiair", "triangle cross", 6, chord("l2", 1555, 13), 1980),
                ("intercept", "triangle", 5, chord("l2", 1560, 14), 1940),
                ("highcounter", "triangle", 4, chord("triangle", 1579, 5), 1940),
                ("powerguard", "circle", 6, chord("r2", 1545, 128), 1960),
                ("crouch", "cross", 6, chord("r2", 1540, 70), 1900),
                ("interrupt", "triangle", 6, chord("cross", 1566, 7), 1900),
                ("trade", "triangle", 6, chord("triangle", 1560, 6), 1910),
                ("turnhit", "triangle", 4, chord("left" if side else "right", 1564, 18), 1870),
                ("break", GRAB, 5, chord(GRAB, 1574), 2040)):
            pad = list(close_range(attack, side, hold))
            pad[1-side] += "\n" + response
            cases[f"{tag}-{who}"] = (one, two, end, *pad)
    return cases


def exchange_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        # For each duo try both the simultaneous release and a second
        # pass in which player two has a three-tick head start.
        cases[f"volley-{who}"] = (one, two, 1980, chord("circle", 1560 + 3*side), chord("circle"))
        for tag, keys in (("runlowguard", "r2 cross"), ("runningheavy", "triangle cross")):
            pad = ["", ""]
            pad[side] = chord("left" if side else "right", 1500, 19) + "\n" + chord(keys, 1513, 6)
            cases[f"{tag}-{who}"] = (one, two, 1950, *pad)
        for tag, hold, attack, when, length in (
                ("holdblock", 42, "triangle", 1578, 6), ("holdkick", 42, "cross", 1578, 6),
                ("earlyguard", 42, "circle", 1564, 11), ("crouchleap", 56, "l2", 1584, 6)):
            pad = list(close_range("r2", side, hold))
            pad[side] += "\n" + chord(attack, when, length)
            cases[f"{tag}-{who}"] = (one, two, 1940, *pad)
        pad = list(close_range("triangle cross", side, 6))
        pad[1-side] += "\n" + chord("r2", 1545, 85)
        cases[f"guardheavy-{who}"] = (one, two, 1980, *pad)
        pad = list(close_range("triangle cross", side, 6))
        pad[side] += "\n" + chord("cross", 1636, 6)
        cases[f"groundlow-{who}"] = (one, two, 2020, *pad)
    return cases


def timing_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        forward, back = ("left", "right") if side else ("right", "left")
        for tag, keys, when, hold, last in (
                ("bladehigh", "triangle", 1616, 5, 2100), ("powerlow", "cross", 1616, 5, 2100),
                ("stepblade", "up", 1624, 22, 2050), ("ptap", "circle", 1585, 5, 2070)):
            pad = list(close_range("circle", side, 6))
            pad[side] += "\n" + chord(keys, when, hold)
            cases[f"{tag}-{who}"] = (one, two, last, *pad)
        pad = ["", ""]
        pad[side] = chord("circle") + "\n" + chord("circle", 1620, 6)
        cases[f"doublepower-{who}"] = (one, two, 2120, *pad)
        pad = list(close_range(back + " l2", side, 17))
        pad[side] += "\n" + chord("triangle", 1583, 7)
        cases[f"backleap-{who}"] = (one, two, 1980, *pad)
        pad = ["", ""]
        pad[side] = f"1500 {forward} 35\n1517 l2 12\n1532 cross 6"
        cases[f"runjumpkick-{who}"] = (one, two, 1930, *pad)
        pad = list(close_range("circle", side, 6))
        pad[1-side] += "\n" + chord("r2", 1590, 69)
        cases[f"guardcast-{who}"] = (one, two, 2010, *pad)
        pad = [chord("circle", hold=8)] * 2
        pad[side] = chord("circle", hold=165)
        cases[f"volleymax-{who}"] = (one, two, 2050, *pad)
    return cases


def defense_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        for tag, attack, hold, response, end in (
                ("grabescape", GRAB, 5, chord(GRAB, 1585, 8), 2120),
                ("throwguard", GRAB, 5, chord("r2", 1577, 50), 2120),
                ("weakguard", "r2 cross", 6, chord("r2", 1545, 85), 1980),
                ("heavytrade", "triangle cross", 6, chord("triangle", 1561, 6), 1990),
                ("highpressure", "triangle", 5, chord("triangle", 1582, 5), 1910)):
            pad = list(close_range(attack, side, hold))
            if tag == "highpressure":
                pad[side] += "\n" + chord("triangle", 1573, 5)
            pad[1-side] += "\n" + response
            cases[f"{tag}-{who}"] = (one, two, end, *pad)
    return cases


def recovery_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        for tag, attack, hold, response, end in (
                ("recoverhigh", "triangle cross", 6, chord("triangle", 1660, 9), 1980),
                ("lowlate", "cross", 6, chord("r2", 1569, 72), 1960),
                ("lowcounter", "cross", 5, chord("cross", 1572, 6), 1980)):
            pad = list(close_range(attack, side, hold))
            pad[1-side] += "\n" + response
            cases[f"{tag}-{who}"] = (one, two, end, *pad)
        for tag, attack, hold, follow, end in (
                ("delayedgrab", "triangle", 5, chord(GRAB, 1605), 2120),
                ("repeatlow", "cross", 6, chord("cross", 1616, 5), 1980),
                ("attackrise", "r2", 20, chord("triangle", 1581, 6), 1960)):
            pad = list(close_range(attack, side, hold))
            pad[side] += "\n" + follow
            cases[f"{tag}-{who}"] = (one, two, end, *pad)
    return cases


def clinch_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        forward, back = ("left", "right") if side else ("right", "left")
        for tag, player, keys in (("grabmove", side, chord(forward, 1580, 27)),
                                  ("grabup", side, chord("up", 1580, 27)),
                                  ("grabdown", side, chord("down", 1580, 27)),
                                  ("grabback", side, chord(back, 1580, 27)),
                                  ("holdthrow", side, chord("triangle", 1580, 7)),
                                  ("shove", side, chord("cross", 1580, 7)),
                                  ("holdpower", side, chord("circle", 1580, 7)),
                                  ("grabagain", side, chord(GRAB, 1580, 7)),
                                  ("breakout", 1-side, chord(GRAB, 1580, 7)),
                                  ("throwout", 1-side, chord("triangle", 1570, 7))):
            pad = list(close_range(GRAB, side))
            pad[player] += "\n" + keys
            cases[f"{tag}-{who}"] = (one, two, 2120, *pad)
    return cases


def footwork_trials() -> dict:
    cases = {}
    for one, two, side, who in ROSTER:
        forward, back = ("left", "right") if side else ("right", "left")
        pad = list(close_range("cross", side))
        pad[1-side] += "\n1550 up 45"
        cases[f"dodgelow-{who}"] = (one, two, 1980, *pad)
        for name, run, guard in (("blockrun", 33, 36), ("sprint", 66, 28)):
            pad = ["", ""]
            pad[side] = f"1500 {forward} {run}\n1515 r2 {guard}"
            cases[f"{name}-{who}"] = (one, two, 1950, *pad)
        pad = ["", ""]
        pad[side] = f"1500 {forward} 28\n" + chord("up r2", 1528, 15)
        cases[f"juke-{who}"] = (one, two, 1950, *pad)
        cases[f"cancel-{who}"] = (one, two, 1930, *close_range("r2", side, 6))
        pad = list(close_range("r2", side, 3))
        pad[side] += "\n1566 cross 6"
        cases[f"dip-{who}"] = (one, two, 1930, *pad)
        for name, keys, duration in (("step", forward + " r2", 24), ("backstep", back + " r2", 23),
                                     ("sidestep2", "up r2", 28), ("guardmove", "r2", 43)):
            pad = list(close_range(keys, side, duration))
            if name == "guardmove":
                pad[side] += "\n1582 up 19"
            cases[f"{name}-{who}"] = (one, two, 1940, *pad)
    return cases



def wake_trials(rolls: bool = False) -> dict:
    # First prone tick after a recorded throw or power. Anchor the pads to
    # those US ticks, independent of when the native engine hits the floor.
    floor = {14: 1716, 4: 1855, 11: 1653, 1: 1722, 7: 1705, 2: 1641, 10: 1688,
             13: 1697, 3: 1712, 8: 1717, 15: 1715, 9: 1634, 16: 1633, 6: 1752,
             17: 1697, 19: 1637, 12: 1721}
    cases = {}
    for one, two, side, who in ROSTER:
        attack = "power" if who in (14, 4, 11, 2, 9, 16, 19) else "grab"
        base = "volley-12" if who == 12 else f"{attack}-{(one, two)[1-side]}"
        start = floor[who]
        forward, back = ("left", "right") if side else ("right", "left")
        if rolls:
            # Hold past several links and the automatic wake-up. Include
            # the transition to running and the stop after releasing it.
            for tag, key in (("backroll", back), ("frontroll", forward), ("sideroll", "up")):
                pad = list(CASES[base][3:])
                pad[side] += "\n" + chord(key, start+67, 228)
                cases[f"{tag}-{who}"] = (one, two, start+403, *pad)
            continue
        for tag, key, hold in (("wakeroll", "up", 32), ("wakeback", back, 32),
                               ("wakeforward", forward, 32), ("wakeguard", "r2", 32), ("wakejump", "l2", 7),
                               ("wakehigh", "triangle", 7), ("wakelow", "cross", 7),
                               ("wakeheavy", "triangle cross", 7), ("wakepower", "circle", 7),
                               ("wakedive", forward + " triangle", 7), ("wakekick", "up cross", 7),
                               ("wakegrab", GRAB, 7), ("slidelow", back + " cross", 7),
                               ("wakeearly", "triangle", 7), ("fallguard", "r2", 32),
                               ("falltech", "l2", 7)):
            pad = list(CASES[base][3:])
            offset = {"fallguard": -15, "falltech": -10, "wakeearly": 4}.get(tag, 67)
            pad[side] += "\n" + chord(key, start+offset, hold)
            cases[f"{tag}-{who}"] = (one, two, start+273, *pad)
    return cases


def drive_trials() -> dict:
    # Keep Power down while the second input arrives so the held
    # charge path is tested separately from a simultaneous chord.
    cases = {}
    for one, two, side, who in ROSTER:
        for tag, key in (("drivehigh", "triangle"), ("drivelow", "cross"),
                         ("driveheavy", "triangle cross"), ("driveguard", "r2"),
                         ("drivestep", "up"), ("drivegh", "r2 triangle"),
                         ("drivegl", "r2 cross")):
            pad = list(close_range("circle", side, 50))
            pad[side] += "\n" + chord(key, 1585, 7)
            cases[f"{tag}-{who}"] = (one, two, 2130, *pad)
    return cases


def release_trials() -> dict:
    # Release the direction in the first or second tick of the attack
    # while holding its buttons. Guarded strikes need to stay running.
    cases = {}
    for one, two, side, who in ROSTER:
        direction = "left" if side else "right"
        for tag, key, delay in (("sliph1", "triangle", 1), ("slipl2", "cross", 2),
                                ("slipm1", "triangle cross", 1), ("slipg1", GRAB, 1),
                                ("slipd1", "r2 triangle", 1), ("slipc1", "r2 cross", 1),
                                ("slipp1", "circle", 1)):
            pad = ["", ""]
            pad[side] = chord(direction, 1500, 12+delay) + "\n" + chord(key, 1512, 6)
            cases[f"{tag}-{who}"] = (one, two, 1932, *pad)
    return cases


def chord_trials() -> dict:
    """Separate the button edges while varying overlap and the run input."""
    keys = {"h": "triangle", "l": "cross", "g": "r2", "p": "circle"}
    cases = {}
    for one, two, side, who in ROSTER:
        for tag in ("foldhl1", "foldhl2", "foldhl3", "foldhg1", "foldhp1", "foldlh1",
                    "foldlg1", "foldlp1", "foldph1", "foldpg1", "bindhl1", "bindhp2",
                    "veerhl1", "veerhg1", "veerlp1", "dashhl1"):
            kind, first, second, gap = tag[:4], keys[tag[4]], keys[tag[5]], int(tag[6])
            hold = 1 if kind == "bind" else 6
            if kind in ("veer", "dash"):
                pad = ["", ""]
                time = 1512
                direction = "left" if side else "right"
                run = 12 + gap if kind == "veer" else 21
                pad[side] = chord(direction, 1500, run) + "\n" + chord(first, time, hold)
            else:
                time = 1560
                pad = list(close_range(first, side, hold))
            pad[side] += "\n" + chord(second, time + gap, hold)
            cases[f"{tag}-{who}"] = (one, two, 1990, *pad)
    return cases


def repeat_cast_trials() -> dict:
    """Try directional Power twice, then compare Guard with a fourth cast."""
    cases = {}
    for one, two, side, who in ROSTER:
        move = ("left" if side else "right") + " circle"
        for tag, count, gap, last, key in (("moveguard", 1, 90, 2090, "r2"),
                                           ("moveagain", 1, 90, 2090, move),
                                           ("stackguard", 3, 75, 2300, "r2"),
                                           ("stackpower", 3, 75, 2300, move)):
            pad = list(close_range(move, side, 6))
            for step in range(1, count + 1):
                pad[side] += "\n" + chord(key if step == count else move, 1560 + step*gap, 6)
            cases[f"{tag}-{who}"] = (one, two, last, *pad)
    return cases


def pace_trials() -> dict:
    """Move after Power, including both bits of a diagonal stance input."""
    cases = {}
    for one, two, side, who in ROSTER:
        forward, back = ("left", "right") if side else ("right", "left")
        for tag, key in (("pacein", forward), ("paceout", back), ("pacetop", "up"),
                         ("pacediag", "up " + forward)):
            pad = list(close_range("circle", side, 5))
            pad[side] += "\n" + chord(key, 1620, 70)
            cases[f"{tag}-{who}"] = (one, two, 1970, *pad)
    return cases


def tap_trials() -> dict:
    """Jump by repeating a direction. No button or jump chord is used."""
    cases = {}
    for one, two, side, who in ROSTER:
        forward = "left" if side else "right"
        for tag, direction, first, gap, second in (("taprun", forward, 5, 4, 25),
                                                    ("tapshort", "up", 4, 2, 6)):
            pads = ["", ""]
            pads[side] = chord(direction, 1500, first) + "\n" + chord(direction, 1500 + first + gap, second)
            cases[f"{tag}-{who}"] = (one, two, 1870, *pads)
    return cases


def turn_trials() -> dict:
    """Repeat the guard and running turn boundaries from both starting sides."""
    cases = {}
    for one, two, side, who in ROSTER:
        toward, away = ("left", "right") if side else ("right", "left")
        for tag, keys in (
            ("quickturn", ((toward, 1500, 7), (away, 1507, 18))),
            ("longturn", ((toward, 1500, 8), (away, 1508, 18))),
            ("tapdodge", ((toward, 1500, 4), (away, 1507, 18))),
            ("latereverse", ((toward, 1500, 4), (away, 1508, 18))),
            ("stepguard", (("up", 1500, 7), ("r2", 1499, 36))),
            ("walkguard", (("up", 1500, 8), ("r2", 1499, 36))),
            ("turnguard", (("up", 1500, 4), ("up", 1506, 21), ("r2", 1510, 14))),
            ("guardroll", (("up", 1500, 4), ("up", 1506, 21), ("r2", 1499, 35))),
        ):
            pads = ["", ""]
            pads[side] = "\n".join(chord(*entry) for entry in keys)
            cases[f"{tag}-{who}"] = (one, two, 1870, *pads)
    return cases


def dodge_trials() -> dict:
    """Use High and Low from a guarded sidestep and during a roll."""
    cases = {}
    step = (("up", 1500, 4), ("r2", 1499, 35))
    roll = step + (("up", 1506, 21),)
    down = (("down", 1500, 4), ("r2", 1499, 35), ("down", 1506, 21))
    for one, two, side, who in ROSTER:
        for tag, keys in (
            ("stephigh", step + (("triangle", 1530, 1),)),
            ("steplow", step + (("cross", 1530, 1),)),
            ("rollhigh", roll + (("triangle", 1533, 1),)),
            ("rolllow", roll + (("cross", 1533, 1),)),
            ("quickhigh", roll + (("triangle", 1507, 1),)),
            ("quicklow", roll + (("cross", 1507, 1),)),
            ("rollrun", (("up", 1500, 4), ("r2", 1499, 29), ("up", 1506, 54))),
            ("downroll", down + (("triangle", 1534, 1),)),
        ):
            pads = ["", ""]
            pads[side] = "\n".join(chord(*entry) for entry in keys)
            cases[f"{tag}-{who}"] = (one, two, 1870, *pads)
    return cases


def ground_trials() -> dict:
    """Strike or use Power again while the other fighter is on the floor."""
    # The opening knockdown and the first free tick differ across the
    # roster. Keep each setup identical to its earlier, separate trial.
    openings = {
        14: ("grab", 1969), 4: ("drivehigh", 1746), 11: ("runninglow", 1602),
        1: ("runninglow", 1603), 7: ("runninglow", 1602), 2: ("grab", 1731),
        10: ("runninglow", 1602), 13: ("runninglow", 1602), 3: ("drivehigh", 1677),
        8: ("grab", 1738), 15: ("runninglow", 1603), 9: ("runninglow", 1602),
        16: ("grab", 1778), 6: ("grab", 1778), 17: ("grab", 1731),
        19: ("runninglow", 1602), 12: ("power", 1663),
    }
    cases = {}
    for one, two, side, who in ROSTER:
        setup, at = openings[who]
        for move, button in (("pursue", "triangle"), ("stomp", "cross"), ("lowcast", "circle"),
                             ("sweep", "r2 cross"), ("spring", "l2 cross")):
            pads = list(CASES[f"{setup}-{who}"][3:])
            pads[side] += "\n" + chord(button, at, 6)
            # Follow Koji's floor hold through both loops and separation.
            end = 2740 if who == 14 and move == "lowcast" else at + (160 if who == 14 else 238)
            cases[f"{move}-{who}"] = (one, two, end, *pads)
    return cases


def hold_trials() -> dict:
    """Vary High and Guard during the same prone catch."""
    one, two, end, left, right = CASES["lowcast-14"]
    cases = {}
    for name, taps in (("double", ((2027, 5),)), ("triple", ((2027, 5), (2110, 2))),
                       ("last", ((2081, 5),)), ("late", ((2082, 5),))):
        extra = "\n".join(chord("triangle", tick, length) for tick, length in taps)
        cases[f"koji-{name}"] = (one, two, end, left + "\n" + extra, right)
    for tick in (2078, 2079, 2080, 2083, 2084, 2085):
        cases[f"koji-{tick}"] = (one, two, 2149, left + "\n" + chord("triangle", tick, 1), right)
    # A tap of Guard can also select a throw before or during the
    # two-hit follow-up. Check the last accepted and first ignored tap.
    for name, tick in (("guard", 2000), ("limit", 2022), ("expired", 2023), ("throw", 2110)):
        chain = name == "throw"
        source = cases["koji-double"][3] if chain else left
        cases[f"koji-{name}"] = (one, two, 2418 if chain else 2292,
                                  source + "\n" + chord("r2", tick, 1), right)
    return cases


def takeoff_trials() -> dict:
    """Separate initial Leap chords from strikes before the launch frame."""
    cases = {}
    for one, two, side, who in ROSTER:
        for tag, key, delay in (("jumphigh", "triangle", 0), ("jumplow", "cross", 0),
                                ("lifthigh", "triangle", 4), ("liftlow", "cross", 8)):
            pads = ["", ""]
            pads[side] = chord("l2", 1500, 1) + "\n" + chord(key, 1500 + delay, 1)
            cases[f"{tag}-{who}"] = (one, two, 1810, *pads)
    return cases


def combo_trials() -> dict:
    """Keep both pads live through character-specific chains and their recoveries."""
    # High/Low press offsets from tick 1560. Some branches require a fresh
    # press after twelve clear ticks. A block can change the rest of a string.
    patterns = {
        14: ("hhlh",   (0, 12, 33, 49)),
         4: ("hhh",    (0, 13, 34)),
        11: ("hhlh",   (0, 12, 37, 53)),
         1: ("hhhhhh", (0, 11, 27, 48, 62, 73)),
         7: ("hhlhhh", (0, 12, 33, 55, 65, 86)),
         2: ("hhhhhh", (0, 12, 30, 53, 90, 102)),
        10: ("hhlhh",  (0, 11, 27, 52, 94)),
        13: ("hhhhh",  (0, 11, 27, 45, 81)),
         3: ("hhhh",   (0, 16, 48, 82)),
         8: ("hhlhhh", (0, 11, 29, 43, 68, 95)),
        15: ("hhlhlh", (0, 10, 39, 83, 118, 154)),
         9: ("lhhhh",  (0, 17, 41, 75, 140)),
        16: ("hhlhhh", (0, 12, 28, 47, 80, 107)),
         6: ("hhhlh",  (0, 12, 28, 50, 79)),
        17: ("hhhhhh", (0, 12, 30, 53, 90, 102)),
        19: ("hhlhh",  (0, 11, 27, 52, 94)),
        12: ("hhh",    (0, 22, 44)),
    }
    # First High attempt after the block, then the Low follow-up.
    # Move only High one tick earlier to probe the input buffer edge.
    reply = {
        14: (1576, 1603), 4: (1575, 1601), 11: (1575, 1602), 1: (1574, 1601),
        7: (1574, 1599), 2: (1576, 1603), 10: (1573, 1600), 13: (1573, 1600),
        3: (1574, 1601), 8: (1573, 1597), 15: (1572, 1596), 9: (1639, 1666),
        16: (1573, 1594), 6: (1573, 1594), 17: (1576, 1603), 19: (1573, 1600),
        12: (1582, 1606),
    }
    cases = {}
    buttons = {"h": "triangle", "l": "cross"}
    for one, two, side, who in ROSTER:
        keys, times = patterns[who]
        high, low = reply[who]
        for tag, answer in (("string", ""), ("duckstring", "\n1540 r2 255"),
                            ("fightstring", "\n1578 triangle 4\n1603 cross 4"),
                            ("earlyreply", f"\n{high-1} triangle 1\n{low} cross 4"),
                            ("reply", f"\n{high} triangle 1\n{low} cross 4")):
            pads = ["1500 right 10", BOTH]
            pads[1-side] += answer
            for key, delay in zip(keys, times, strict=True):
                pads[side] += "\n" + chord(buttons[key], 1560 + delay, 3)
            cases[f"{tag}-{who}"] = (one, two, 2050, *pads)
    return cases


def interrupt_trials() -> dict:
    """Try to catch the start, release and recovery of a standing Power."""
    cases = {}
    for one, two, side, who in ROSTER:
        for tag, key, offset in (("castfirst", GRAB, -5), ("castcatch", GRAB, 0),
                                 ("castgrab", GRAB, 1), ("castreach", GRAB, 13),
                                 ("castlate", GRAB, 60), ("castjab", "triangle", 0),
                                 ("castlow", "cross", 0)):
            pad = list(close_range("circle", side, 5))
            pad[1-side] += "\n" + chord(key, 1560 + offset, 5)
            cases[f"{tag}-{who}"] = (one, two, 2180, *pad)
    return cases


add_suite("charge", charge_trials())
combat_suites()
add_suite("links", string_trials(("hhh", "hhl", "hhp", "hlh", "llh", "lll", "lhl", "lhh")))
add_suite("pressure", pressure_trials())
add_suite("exchanges", exchange_trials())
add_suite("timing", timing_trials())
add_suite("defense", defense_trials())
add_suite("recovery", recovery_trials())
add_suite("clinch", clinch_trials())
add_suite("footwork", footwork_trials())
add_suite("wake", wake_trials())
add_suite("rolls", wake_trials(rolls=True))
add_suite("drive", drive_trials())
add_suite("release", release_trials())
add_suite("chords", chord_trials())
add_suite("repeat", repeat_cast_trials())
add_suite("interrupt", interrupt_trials())
add_suite("pace", pace_trials())
add_suite("taps", tap_trials())
add_suite("turns", turn_trials())
add_suite("dodges", dodge_trials())
add_suite("takeoff", takeoff_trials())
add_suite("combos", combo_trials())
add_suite("ground", ground_trials())
add_suite("holds", hold_trials())

# Fixed digital inputs from a native demo. Freeze both pads so a later
# change in the demo AI cannot silently invalidate the reference fight.
ARENAS["elevator-vincent"] = (9, 15, 15, 1356)
ARENAS["swords-elevator"] = (9, 15, 15, 1359)
ARENAS["crossing-computer"] = (11, 5, 28, 1366)
add_suite("matches", {
    # The next strike catches Sasuke in his first fall. The entry turn
    # of his second flight follows option 0b.
    "yuffie-juggle": (16, 6, 2010,
                      "1553 right 9\n1560 r2 4\n1560 cross 4\n1607 triangle 10\n1640 triangle 20",
                      "1635 left 9"),
    # The virtual gamepad and keyboard test sends these same two
    # taps. Both players hold Guard on the first live tick.
    "crossing-computer": (14, 14, 1524,
                          "1366 r2 10\n1367 up 4\n1373 up 3\n1375 triangle 1",
                          "1366 r2 10\n1367 up 4\n1373 up 3\n1375 cross 1"),
    # Same turns and simultaneous draw as the SDL software frame test.
    "swords-elevator": (19, 10, 1519, "1389 left 11\n1437 circle 5", "1389 right 11\n1437 circle 5"),
    "elevator-vincent": (17, 17, 2340, *(
        (trial.ROOT / "tests" / f"elevator-vincent-p{pad}.txt").read_text(encoding="ascii").strip()
        for pad in (1, 2)
    )),
})


def round_trials() -> dict:
    """Play through the point and the opening of the next round."""
    # The knockout lands at 3247. Try the last available input at 3312,
    # then press on either side of the next round's first tick (3508).
    rematch = {
        "ko-held": ("3290 right 240\n3375 triangle 177", "3470 left 72\n3488 r2 70"),
        "ko-run": ("3507 right 10\n3567 triangle 6", "3507 left 8"),
        "ko-fresh": ("3507 triangle 6", "3507 cross 6"),
        "ko-early": ("3506 triangle 10", "3506 cross 10"),
        "ko-jump": ("3507 l2 16", "3507 circle 6"),
        "ko-charge": ("3290 l2 8\n3503 l2 31", "3504 circle 64"),
        "ko-high": ("3290 triangle 5\n3344 cross 5", ""),
        "ko-last": ("3312 triangle 1", ""),
        "ko-stop": ("3313 triangle 1", ""),
    }
    cases = {key: (14, 4, 3730, KICKS+"\n"+one, BOTH+("\n"+two if two else ""))
             for key, (one, two) in rematch.items()}
    # The clock reaches zero at 5262. A kick landing one tick later
    # still changes health after the game has decided the winner.
    closing = {
        "bell-held": ("5421 right 120", "5511 triangle 25"),
        "bell-active": ("5265 triangle 5", "5270 right 100"),
        "bell-last": ("5140 right 10\n5246 cross 5", "5140 left 8"),
        "bell-late": ("5140 right 10\n5247 cross 5", "5140 left 8"),
        "bell-throw": ("5140 right 10\n"+chord(GRAB, 5222), "5140 left 8"),
        "bell-jump": ("5244 l2 12", "5244 l2 12"),
        "bell-closing": ("5140 right 10\n5312 cross 5", "5140 left 8"),
    }
    cases.update({key: (14, 4, 5666, one, two) for key, (one, two) in closing.items()})
    return cases


def stage_rounds() -> dict:
    """Replay into round two after a draw, a late point or a knockout."""
    cases = {}
    for case, arena in list(ARENAS.items()):
        if not case.startswith("arena-"):
            continue
        stage, start = case[6:], arena[3]
        trial = "turnover-" + stage
        ARENAS[trial] = arena
        cases[trial] = (14, 4, start + 4250, f"{start+4101} right 10\n{start+4135} cross 6",
                        f"{start+4101} left 8")
        if stage in ("train", "hong-kong", "airship", "elevator", "dig-site", "roof"):
            trial = "edge-" + stage
            ARENAS[trial] = arena
            cases[trial] = (14, 4, start + 4250, f"{start+3719} right 10\n{start+3825} cross 5",
                            f"{start+3719} left 8")
        # Chase Inoba around the outside wall. Some cameras leave
        # him below Koji by the time the twelfth kick comes out.
        trial = "pressure-" + stage
        ARENAS[trial] = arena
        strikes = []
        for i in range(20):
            at = start + 79 + 94*i
            key = "right" if i < 11 or stage in ("roof", "airship", "train", "shelter") else "down"
            strikes.append(f"{at} {key} 10\n{at+34} cross 6")
        cases[trial] = (14, 4, start + 2400, "\n".join(strikes), f"{start+79} left 8")
    return cases


def chase_pads(side: int) -> tuple[str, str]:
    directions = ("right", "left")
    commands = ["", ""]
    commands[1-side] = f"1500 {directions[1-side]} 8"
    commands[side] = "\n".join(
        f"{at} {directions[side]} 18\n{at+10} cross 6"
        for at in range(1500, 3100, 80))
    return commands[0], commands[1]


def chase_trials() -> dict:
    """Press Low during a run, then turn and pursue through the round change."""
    cases = {}
    for one, two, side, who in [*ROSTER, (14, 12, 0, None)]:
        label = "chase-django" if who is None else f"finish-{who}"
        cases[label] = (one, two, 3380, *chase_pads(side))
    return cases


def point_trials() -> dict:
    """Continue through a scored point with the other eleven attackers."""
    cases = {}
    for one, two, side, who in ROSTER:
        if who in (14, 11, 2, 6, 17, 12):
            continue  # Already scored in the running attack sweep.
        if who in (7, 8):
            # Doza and Yoko need a few more runs.
            step, period, attacks, repeat, last = 18, 80, (10,), 24, 3750
        elif who == 4:
            # Inoba stops and kicks from standing.
            step, period, attacks, repeat, last = 8, 62, (20,), 24, 3560
        else:
            # A second press during recovery can start a linked Low.
            step, period, attacks, repeat, last = 8, 78, (24, 51), 21, 3480
        commands = ["", ""]
        directions = ("right", "left")
        commands[1-side] = f"1500 {directions[1-side]} 8"
        sequence = []
        for n in range(repeat):
            at = 1500 + n*period
            sequence.append(f"{at} {directions[side]} {step}")
            sequence.extend(f"{at+delay} cross 6" for delay in attacks)
        commands[side] = "\n".join(sequence)
        cases[f"point-{who}"] = (one, two, last, *commands)
    return cases


def approach(side: int, lead: int, partner: int, run: int = 41, chase: int = 46) -> list[str]:
    """Drift sideways for the opening ticks of a run to the ropes."""
    forward, flank = ("right", "up") if not side else ("left", "down")
    pads = []
    for i in range(2):
        hold = lead if i == side else partner
        line = f"1500 {forward} {run if i == side else chase}"
        if hold:
            line += f"\n1500 {flank} {hold}"
        pads.append(line)
    pads[side] += "\n1600 r2 5\n1600 triangle 5\n1600 cross 5"
    return pads


def rope_trials() -> dict:
    """Send both fighters to the ropes, stop, then try a standing grab."""
    return {f"ropethrow-{who}": (one, two, 2100, *approach(side, 3, 3))
            for one, two, side, who in ROSTER}


def angle_trials() -> dict:
    """Visit the other two approach sectors for each human attacker.

    Name each side after its shared hold, even if a fighter has a direct
    throw there. Inoba's rear approach is already in gripbackhold-4.
    """
    cases = {}
    routes = (
        # Approach, attackers, sideways ticks on each pad, optional run lengths.
        ("elbow", (8, 10, 11), 1, 1),
        ("elbow", (2, 4, 7), 5, 5),
        ("elbow", (9,), 5, 1),
        ("neck", (3, 11, 14), 0, 1),
        ("neck", (1, 6, 8, 13, 15, 17), 2, 3),
        ("neck", (7,), 0, 2),
        ("neck", (10, 16, 19), 2, 4),
        ("rear", (3,), 2, 3),
        ("rear", (9,), 5, 5),
        ("rear", (15,), 2, 2),
        ("rear", (14,), 2, 2, 38, 35),
        ("rear", (1, 2, 6, 13, 16, 17, 19), 3, 3, 38, 35),
    )
    for angle, fighters, *timing in routes:
        for one, two, side, who in ROSTER:
            if who in fighters:
                cases[f"{angle}-{who}"] = (one, two, 2100, *approach(side, *timing))
    return cases


def counter_trials() -> dict:
    """Move a reply by one tick while the other player reaches for a grab."""
    cases = {}
    roles = {who: (one, two, side) for one, two, side, who in ROSTER}

    def reply(name, who, key, start):
        one, two, side = roles[who]
        pads = list(close_range(GRAB, side))
        pads[1-side] += "\n" + chord(key, start, 5)
        cases[f"{name}-{who}"] = (one, two, 2120, *pads)

    for who in roles:
        # US EZ00.EXE 0x8004e940. Try the last interruption and one
        # tick later for each pairing. Django strikes on Grab, so his
        # cases check the actual strike against Koji's High and Low.
        high = {14: 1562, 15: 1562, 9: 1565, 12: 1541}.get(who, 1564)
        if who in (1, 2, 4, 7, 8, 19):
            high = 1563
        low = {14: 1557, 8: 1560, 12: 1558}.get(who, 1559)
        for label, delay in (("cut", 0), ("later", 1)):
            reply(label+"high", who, "triangle", high+delay)
            reply(label+"low", who, "cross", low+delay)

    # Check the height exception, then vary Han's Low across the
    # single tick when Tifa's hands miss him.
    reply("jabescape", 9, "triangle", 1561)
    reply("lowescape", 8, "cross", 1559)
    reply("slowkick", 14, "cross", 1560)
    for name, tick in (("kickearly", 1561), ("kickgap", 1562), ("kicklate", 1563)):
        reply(name, 11, "cross", tick)
    return cases


def grab_defense_trials() -> dict:
    """Move through both halves of a duck when the opponent presses Grab."""
    cases = {}
    for one, two, side, who in ROSTER:
        # US EZ00.EXE 0x80032d44 checks the one-based frame against
        # half the clip length. The defender is the other player.
        defender = (one, two)[1-side]
        half = {11: 6, 7: 10}.get(defender, 7)
        edge = 1560-half
        for tag, start, end in (("lowered", edge, 1588), ("lowering", edge+1, 1588),
                                ("risen", 1525, edge), ("rising", 1525, edge+1),
                                # The low grab checks again 12 ticks after the press.
                                ("riseescape", 1525, edge+11), ("riselast", 1525, edge+12),
                                ("sameduck", 1560, 1588), ("slip", 1569, 1574),
                                ("sliplate", 1570, 1575)):
            pads = list(close_range(GRAB, side))
            pads[1-side] += "\n" + chord("r2", start, end-start)
            cases[f"{tag}-{who}"] = (one, two, 2120, *pads)
    return cases


def clasp_trials() -> dict:
    """Keep a strike held on the one-tick standing hold, on either pad."""
    cases = {}
    for one, two, side, who in ROSTER:
        for name, key in (("high", "triangle"), ("low", "cross")):
            _, _, last, *pads = CASES[f"grab-{who}"]
            pads[side] += "\n" + chord(key, 1601, 6)
            cases[f"clasp{name}-{who}"] = (one, two, last, *pads)
    return cases


def variant_trials() -> dict:
    """Check priority, one tick either side, and off-axis alternatives."""
    cases = {}
    sides = {who: side for _, _, side, who in ROSTER}
    for who, keys, tick, name in ((14, "triangle cross", 1601, "both"),
                                  (4, "r2", 1601, "guard"),
                                  (11, "cross", 1600, "early"),
                                  (11, "cross", 1602, "late"),
                                  (11, "cross right", 1601, "right"),
                                  (11, "cross up", 1601, "up")):
        one, two, last, *pads = CASES[f"grab-{who}"]
        pads[sides[who]] += "\n" + chord(keys, tick, 6)
        cases[f"clasp{name}-{who}"] = (one, two, last, *pads)
    cases["claspgrip-11"] = (11, 1, 2160, *close_range(GRAB, 0, 62))
    for who, angle, tick in ((8, "elbow", 1605), (11, "elbow", 1641),
                             (9, "rear", 1631), (14, "rear", 1631)):
        for name, key in (("high", "triangle"), ("low", "cross")):
            one, two, last, *pads = CASES[f"{angle}-{who}"]
            pads[sides[who]] += "\n" + chord(key, tick, 8)
            cases[f"off{name}-{who}"] = (one, two, last, *pads)
    return cases


def pivot_trials() -> dict:
    """Koji turns a front Low into a rear catch unless interrupted."""
    one, two, _, left, right = CASES["clasplow-14"]
    cases = {"pivot-hold": (one, two, 2480, CASES["grab-14"][3] + "\n1601 cross 61", right)}
    for name, key, at, duration in (
            ("high", "triangle", 1617, 5), ("low", "cross", 1617, 5),
            ("short", "triangle", 1654, 1), ("last", "triangle", 1655, 1),
            ("limit", "triangle", 1656, 1), ("end", "cross", 1656, 6),
            ("late", "triangle", 1657, 1), ("lowedge", "cross", 1657, 1),
            ("post", "triangle", 1658, 1), ("rear", "r2", 1710, 6),
            ("finish", "triangle", 1710, 6)):
        cases[f"pivot-{name}"] = (one, two, 2480, left + "\n" + chord(key, at, duration), right)
    return cases


def rear_chain_trials() -> dict:
    """Follow Koji's rear catch through the linked hold and recovery."""
    one, two, _, left, right = CASES["rear-14"]
    cases = {"koji-rear-auto": (one, two, 2480, left, right)}
    for name, press in (("guard", "1700 r2 12"), ("limit", "1705 r2 1"),
                        ("late", "1706 r2 1"), ("high", "1700 triangle 12")):
        cases[f"koji-rear-{name}"] = (one, two, 2480, left + "\n" + press, right)
    return cases


def grip_trials() -> dict:
    """Vary the button at contact, during the catch and at the release."""
    cases = {}
    ropes = rope_trials()
    for one, two, side, who in ROSTER:
        if who in (3, 6, 8, 12, 16):
            continue  # These approaches never enter the shared hold.
        for strike, key in (("high", "triangle"), ("low", "cross")):
            at = 1624 if who in (7, 10, 11) else 1634
            times = [("gripside", at)]
            if who == 14:
                # The last interrupt and the first automatic release are adjacent.
                times.extend((("edge", 1640), ("late", 1641)))
            for name, tick in times:
                pads = list(ropes[f"ropethrow-{who}"][3:])
                pads[side] += f"\n{tick} {key} 12"
                cases[f"{name}{strike}-{who}"] = (one, two, 2100, *pads)
    # Bring Inoba in from behind, then vary the button in the one-tick hold.
    left, right = approach(1, 3, 3, 38, 35)
    for tag, key in (("hold", ""), ("high", "triangle"), ("low", "cross")):
        press = f"\n1631 {key} 5" if key else ""
        cases[f"gripback{tag}-4"] = (14, 4, 2100, left, right + press)
    # Lee bypasses the catch. Keep one or both strikes down after Guard lifts.
    one, two, last, left, right = CASES["grab-3"]
    for tag, keys in (("high", "triangle"), ("low", "cross"), ("both", "triangle cross")):
        hold = "".join(f"\n1565 {key} 8" for key in keys.split())
        cases[f"direct{tag}-3"] = (one, two, last, left + hold, right)
    return cases


add_suite("rounds", round_trials())
add_suite("restarts", stage_rounds())
add_suite("chase", chase_trials())
add_suite("points", point_trials())
add_suite("ropes", rope_trials())
add_suite("grips", grip_trials())
add_suite("angles", angle_trials())
add_suite("rearchain", rear_chain_trials())
add_suite("clasp", clasp_trials())
add_suite("variants", variant_trials())
add_suite("pivot", pivot_trials())
# On fresh memory cards, Koji and Yuffie cannot be selected as partners.
# Use the same P2 catches with fighters available at first boot.
add_suite("routes", {
    "jo-inoba": (9, 4, 2100, *approach(1, 3, 3, 38, 35)),
    "godhand-sasuke": (2, 6, 2100, *approach(1, 2, 4)),
})


# First zero-HP sample in US title ticks and the player who lost it.
# Keep this check independent of agreement between the two recordings.
KNOCKOUTS = {
    "knockout": (3247, 2), "mirror-ko": (3247, 2),
    **{name: (3247, 2) for name in SUITES["rounds"] if name.startswith("ko-")},
    "pressure-dome": (3054, 2), "pressure-roof": (2964, 2), "pressure-airship": (2949, 2),
    "pressure-hong-kong": (3050, 2), "pressure-train": (2950, 2), "pressure-colosseum": (2971, 2),
    "pressure-dig-site": (2954, 2), "pressure-shelter": (2952, 2), "pressure-elevator": (3046, 2),
    "pressure-underground": (3266, 2), "pressure-computer": (2956, 2),
    "finish-14": (2753, 2), "finish-11": (2966, 2), "finish-2": (2886, 1), "finish-6": (3058, 1),
    "finish-17": (2730, 2), "finish-12": (2887, 2), "chase-django": (2588, 2),
    "point-4": (2966, 1), "point-1": (2660, 1), "point-7": (3310, 2),
    "point-10": (2273, 2), "point-13": (2507, 1), "point-3": (2488, 2), "point-8": (3150, 1),
    "point-15": (3027, 2), "point-9": (2431, 1), "point-16": (3029, 2), "point-19": (2507, 1),
}


def pads(text: str, start: int, last: int) -> list[int]:
    values = [0]*(last - start)
    for line in text.splitlines():
        frame, key, length = line.split()
        for n in range(int(frame), int(frame) + int(length)):
            if start <= n < last:
                values[n-start] |= BUTTONS[key]
    return values


def selection(name: str):
    one, two = CASES[name][:2]
    # With his second outfit Django finishes loading one blank earlier.
    start = 1403 if name == "django-guard" else OPENING.get((one, two), START)
    if name in ARENAS:
        start = ARENAS[name][3]
    outfits = (0, int(one == two or name in ("django-guard", "swords-elevator")))
    if name == "elevator-vincent":
        outfits = (1, 0)
    if name in ALTERNATES:
        _, _, costume, start = ALTERNATES[name]
        outfits = (costume, costume)
    records = [THIRD[who] if costume == 2 else 120+who*6+3*costume
               for who, costume in zip((one, two), outfits)]
    return start, outfits, records


# First-to-two recordings in US EZ00.EXE, with the losing player as
# above. Keep the observed second hit independent of the replay offset.
SECOND_KNOCKOUTS = {
    "victory-14": (4345, 2), "victory-4": (4771, 1), "victory-11": (4792, 2),
    "victory-1": (4180, 1), "victory-7": (5470, 2), "victory-2": (4622, 1),
    "victory-10": (3392, 2), "victory-13": (3860, 1), "victory-3": (3822, 2),
    "victory-8": (5146, 1), "victory-15": (4898, 2), "victory-9": (3706, 1),
    "victory-16": (4892, 2), "victory-6": (4950, 1), "victory-17": (4316, 2),
    "victory-19": (3870, 1), "victory-12": (4630, 2),
}


# US EZ00.EXE on Dome. Pin the second and third knockout ticks by
# winning fighter. The opponent takes round two to tie the match.
DECIDERS = {
    14: (4558, 6150), 4: (4558, 6363), 11: (4486, 6312), 1: (4486, 6006),
    7: (5046, 7206), 2: (5046, 6782), 10: (3626, 4745), 13: (3626, 4979),
    3: (4484, 5818), 8: (4484, 6480), 15: (4302, 6173), 9: (4302, 5577),
    16: (4921, 6784), 6: (4921, 6813), 17: (4093, 5679), 19: (4093, 5456),
    12: (4469, 6212),
}
MATCH_KOS = {}


def point_case(who: int) -> str:
    return f"point-{who}" if f"point-{who}" in CASES else f"finish-{who}"


def match_trials(decider: bool) -> dict:
    """Win twice with each fighter, with or without an opposing point."""
    cases = {}
    for one, two, side, who in ROSTER:
        opening = point_case(who)
        first, loser = KNOCKOUTS[opening]
        start = selection(opening)[0]
        lead = CASES[opening][3:]
        if decider:
            tag = f"decider-{who}"
            second, final = DECIDERS[who]
            # Koji is on P2 against Django. In his usual trial against
            # Inoba he's on P1, so the two runs must change direction.
            reply = chase_pads(1) if who == 12 else CASES[point_case((one, two)[1-side])][3:]
            scripts = (lead, reply, lead)
            falls = ((first, loser), (second, 3-loser), (final, loser))
        else:
            tag = f"victory-{who}"
            scripts = (lead, lead)
            falls = ((first, loser), SECOND_KNOCKOUTS[tag])
        # Resume the inputs 260 ticks after the hit. The countdown can
        # hold a pose for an extra tick, so keep any delay in the trace.
        commands = [[], []]
        shift = 0
        for pads, (ko, _) in zip(scripts, falls, strict=True):
            for pad, text in zip(commands, pads):
                for row in text.splitlines():
                    t, key, duration = row.split()
                    if int(t)+shift < ko:
                        pad.append(f"{int(t)+shift} {key} {duration}")
            shift = ko+260-start
        KNOCKOUTS[tag] = falls[0]
        MATCH_KOS[tag] = falls
        cases[tag] = (one, two, falls[-1][0]+195, *("\n".join(pad) for pad in commands))
    return cases


add_suite("victories", match_trials(False))
add_suite("grabdefense", grab_defense_trials())
add_suite("deciders", match_trials(True))
add_suite("grabcounters", counter_trials())


def mcp_replay(name: str, tick: int) -> list[dict]:
    """Turn an observer tick into native tools/call parameters. No files or emulator required."""
    start, _, records = selection(name)
    _, _, last, p1, p2 = CASES[name]
    if not start < tick <= last:
        raise ValueError(f"{name} compares reference ticks {start+1} through {last}")
    keys = {v: k for k, v in BUTTONS.items() if k != "square"}
    sequence = []
    for masks, group in groupby(zip(pads(p1, start, tick), pads(p2, start, tick))):
        hold = {"frames": sum(1 for _ in group)}
        for player, mask in zip(("p1", "p2"), masks):
            if mask:
                hold[player] = [key for bit, key in keys.items() if mask & bit]
        sequence.append(hold)
    arguments = dict(zip(("p1", "p2"), records))
    if name in ARENAS:
        arguments["stage"] = ARENAS[name][0]
    # The MCP server accepts up to 128 holds in one call. Splitting
    # between holds preserves input edges, including a held diagonal.
    calls = [{"name": "start", "arguments": arguments}]
    for offset in range(0, len(sequence), 128):
        calls.append({"name": "step", "arguments": {"sequence": sequence[offset:offset+128]}})
    return [*calls, {"name": "pose", "arguments": {}}]


# One caster per trial. Shots with distinct trajectories can share a
# position. Preserve their multiplicity without comparing allocator order.
FLIGHTS = {
    f"{move}-{who}"
    for move in ("ptap", "doublepower", "max", "ultimate")
    for who in (1, 2, 6, 7, 11, 12, 16, 17)
} | {f"{move}-{who}" for move in ("max", "ultimate") for who in (10, 13, 19)} | {
    f"{move}-{who}"
    for move in ("drivehigh", "drivelow", "driveheavy")
    for who in (2, 6, 7, 11, 12, 16, 17)
} | {
    f"{move}-{who}"
    for move in ("airpower", "shortair", "heldair", "farair", "rushpower")
    for who in (1, 2, 6, 7, 8, 11, 16, 17)
} | {
    f"{move}-2" for move in ("forwardpower", "backpower", "sidepower", "runningpower", "chargedrush",
                             "moveguard", "moveagain", "stackguard", "stackpower")
} | {
    f"{move}-8" for move in ("ptap", "doublepower", "max", "ultimate", "lowcast", "drivehigh", "drivelow",
                            "driveheavy", "drivestep", "hold", "sidepower", "forwardpower", "backpower",
                            "bladehigh", "powerlow", "stepblade", "guardcast", "powerguard", "slipp1",
                            "runningpower", "chargedrush")
}
SHOT_FRAME = struct.Struct("<I24i")


def trial_env(name: str, **options: str) -> dict[str, str]:
    env = dict(os.environ, **options)
    env.pop("EHR_TRIAL_SCORE", None)
    if name in MATCH_KOS:
        env["EHR_TRIAL_SCORE"] = "1"
    env.pop("EHR_TRIAL_SHOTS", None)
    if name in FLIGHTS:
        env["EHR_TRIAL_SHOTS"] = "1"
    return env


SCORE_FRAME = struct.Struct("<6I")


def score_frames(path: Path, ticks: int) -> list[tuple]:
    data = path.read_bytes()
    if len(data) != ticks*SCORE_FRAME.size:
        raise SystemExit(f"{path.name} incomplete score trace")
    return list(SCORE_FRAME.iter_unpack(data))


def check_score(name: str, folder: Path, start: int, last: int, *, live: bool) -> None:
    """Compare both win counters, clock, verdict pulse, Ready and Result."""
    if name not in MATCH_KOS:
        return
    native = score_frames(folder / "native-score.bin", last-start)
    if live:
        reference = score_frames(folder / "reference-score.bin", last-start)
        for tick, (a, b) in enumerate(zip(native, reference), start+1):
            if a != b:
                raise SystemExit(f"{name} tick {tick} score native {a} reference {b}")
    # Check every point even if the recordings agree. A fall to zero,
    # the verdict pulse and the score change occupy successive ticks.
    rounds = MATCH_KOS[name]
    index = 0
    ko, loser = rounds[index]
    wins = [0, 0]
    resume = start + 1
    # Dome holds the first pose of Ready for an extra tick in all
    # these pairings except Koji vs. Inoba.
    delay = 261 if CASES[name][:2] == (14, 4) else 262
    for tick, (clock, one, two, verdict, ready, result) in enumerate(native, start+1):
        if tick == ko+132 and index+1 < len(rounds):
            resume = ko+delay
            index += 1
            ko, loser = rounds[index]
        elapsed = max(0, min(tick, ko+1)-resume)
        if clock != 3840-elapsed or ready != (tick < resume):
            raise SystemExit(f"{name} tick {tick} clock {clock}, Ready {ready}, "
                             f"expected clock {3840-elapsed} and play at {resume}")
        winner = 3-loser
        if tick == ko+2:
            wins[winner-1] += 1
        decision = winner if tick == ko+1 else 0
        if [one, two] != wins or verdict != decision or result != (tick == rounds[-1][0]+195):
            raise SystemExit(f"{name} tick {tick} expected P{winner} round score {wins[0]}-{wins[1]}, "
                             f"verdict {decision}, got {one}-{two}, verdict {verdict}, result {result}")
    if live:
        print(f"{name}  {len(native)} matching score samples  P{winner} won {max(wins)}-{min(wins)}", flush=True)


def shot_frames(path: Path, ticks: int) -> list[tuple]:
    data = path.read_bytes()
    if len(data) != ticks * SHOT_FRAME.size:
        raise SystemExit(f"{path.name} incomplete projectile trace")
    frames = []
    for count, *coords in SHOT_FRAME.iter_unpack(data):
        if count > len(coords)//3:
            raise SystemExit(f"{path.name} invalid projectile count {count}")
        frames.append(tuple(sorted(tuple(coords[k:k+3]) for k in range(0, count*3, 3))))
    if not any(frames):
        raise SystemExit(f"{path.name} no projectile was launched")
    return frames


def shot_digest(frames: list[tuple]) -> str:
    return hashlib.sha256(json.dumps(frames, separators=(",", ":")).encode("ascii")).hexdigest()


def check_shots(name: str, folder: Path, start: int, last: int, *, live: bool) -> None:
    if name not in FLIGHTS:
        return
    shots = shot_frames(folder / "native-shots.bin", last-start)
    if live:
        observed = shot_frames(folder / "reference-shots.bin", last-start)
        for tick, (a, b) in enumerate(zip(shots, observed), start+1):
            if a != b:
                raise SystemExit(f"{name} tick {tick} shots native {a} reference {b}")
        print(f"{name}  {sum(map(len, shots))} matching projectile positions", flush=True)
    else:
        expected = json.loads((trial.ROOT / "data/versus-shots-us.json").read_text(encoding="ascii"))
        if shot_digest(shots) != expected[name]:
            raise SystemExit(f"{name} changed projectile path. Repeat --case {name} against the US player.")


def trial_buttons(name: str) -> bytes:
    _, _, last, p1, p2 = CASES[name]
    start = selection(name)[0]
    return b"".join(struct.pack("<HH", x, y)
                    for x, y in zip(pads(p1, start, last), pads(p2, start, last), strict=True))


def run_native(name: str, native: Path, disc: Path, folder: Path) -> bytes:
    last = CASES[name][2]
    start, _, records = selection(name)
    buttons = trial_buttons(name)
    run = [native, disc, *map(str, records)]
    if name in ARENAS:
        run.append(str(ARENAS[name][0] - 1))
    result = subprocess.run([*run, "--pipe"], cwd=folder, env=trial_env(name), check=True,
                            input=buttons, stdout=subprocess.PIPE, timeout=60)
    if len(result.stdout) != 2*(last-start)*RECORD:
        raise SystemExit(f"{name} incomplete native trace")
    return result.stdout


def fingerprints(traces: dict[str, str]) -> dict[str, str]:
    """Bind each trace to its inputs and opening. Keep one digest per roster sweep."""
    groups = {}
    for suite, names in SUITES.items():
        for name in names:
            if name not in traces:
                continue
            key = suite if suite == "baseline" else suite + "/" + name.rsplit("-", 1)[0]
            if suite == "restarts":
                key = suite + "/" + name.partition("-")[0]
            groups.setdefault(key, []).append((name, selection(name), ARENAS.get(name), CASES[name], traces[name]))
    return {key: hashlib.sha256(json.dumps(sorted(group), separators=(",", ":")).encode("ascii")).hexdigest()
            for key, group in groups.items()}


def first_knockout(name: str, start: int, trace: bytes) -> int:
    """Check each new drop to zero, returning the first KO for the report."""
    expected = KNOCKOUTS.get(name)
    extra = list(MATCH_KOS.get(name, ())[1:])
    hp = struct.Struct("<i")
    down = [False, False]
    found = []
    for n, pos in enumerate(range(13*hp.size, len(trace), RECORD)):
        zero = hp.unpack_from(trace, pos)[0] == 0
        if zero and not down[n%2]:
            found.append((start + n//2 + 1, n%2 + 1))
        down[n%2] = zero
    result = found[0] if found else None
    if result != expected:
        raise SystemExit(f"{name} first knockout (tick, player) {result}, expected {expected}")
    if found[1:] != extra:
        raise SystemExit(f"{name} additional knockouts (tick, player) {found[1:]}, expected {extra}")
    return result[0] if result else 0


def native_check(cc: str, disc: Path, root: Path, suite: str | None) -> None:
    """Detect regressions against previous matches without running the US player."""
    expected = json.loads((trial.ROOT / "data/versus-us.json").read_text(encoding="ascii"))
    native = trial.native_driver(cc, root, "versus", trial.TOOLS)
    groups = [suite] if suite else list(SUITES)
    for group in groups:
        traces = {}
        for name in SUITES[group]:
            with tempfile.TemporaryDirectory(dir=root) as work:
                folder = Path(work)
                trace = run_native(name, native, disc, folder)
                first_knockout(name, selection(name)[0], trace)
                traces[name] = hashlib.sha256(trace).hexdigest()
                del trace
                check_score(name, folder, selection(name)[0], CASES[name][2], live=False)
                check_shots(name, folder, selection(name)[0], CASES[name][2], live=False)
        actual = fingerprints(traces)
        wanted = {k: v for k, v in expected.items() if k.split("/")[0] == group}
        if actual != wanted:
            changed = sorted(k for k in actual.keys() | wanted.keys() if actual.get(k) != wanted.get(k))
            raise SystemExit(f"Changed inputs or poses in {', '.join(changed)}. "
                             f"Run --suite {group} against the US player to locate the first difference.")
        print(f"{group}  {len(traces)} native traces matched the saved checksums", flush=True)


def compare(name: str, folder: Path, start: int, last: int, trace: bytes) -> tuple[int, int, str]:
    actual = memoryview(trace)
    reference = memoryview((folder / "reference.bin").read_bytes())
    ticks = last - start
    if len(actual) != len(reference) or len(actual) != 2*ticks*RECORD:
        raise SystemExit(f"{name} incomplete trace, {len(actual)} and {len(reference)} bytes")
    digest, poses = hashlib.sha256(), 0
    for n in range(2*ticks):
        side, tick = n % 2, start + n//2 + 1
        offset = n*RECORD
        a = STATE.unpack_from(actual, offset)
        b = STATE.unpack_from(reference, offset)
        if a != b:
            k = next(k for k, (x, y) in enumerate(zip(a, b)) if x != y)
            field = {86: "look_z", 87: "look_y", 88: "twist", 89: "meter",
                     90: "equipped", 91: "transformed"}.get(k, str(k))
            raise SystemExit(f"{name} tick {tick} P{side+1} field {field} native {a[k]} reference {b[k]}")
        digest.update(actual[offset:offset+RECORD])
        # A weapon or a transformation can change the visible skeleton.
        # Check the active mesh on this tick, including newly bound joints.
        bound = [i for i in range(70) if JOINT.unpack_from(actual, offset+STATE.size+i*JOINT.size)[9]]
        if len(bound) < 20 or not {2, 3, 47}.issubset(bound):
            raise SystemExit(f"{name} tick {tick} P{side+1} missing body, torso or head")
        for i in bound:
            pos = offset+STATE.size+i*JOINT.size
            if actual[pos:pos+JOINT.size] != reference[pos:pos+JOINT.size]:
                x = JOINT.unpack_from(actual, pos)
                y = JOINT.unpack_from(reference, pos)
                raise SystemExit(f"{name} tick {tick} P{side+1} bone {i} native {x} reference {y}")
            poses += 1
    ko = first_knockout(name, start, trace)
    kos = ", ".join(str(t) for t, _ in MATCH_KOS[name]) if name in MATCH_KOS else ko or "-"
    print(f"{name}  {ticks} matching ticks for both players  KO {kos}  "
          f"{STATE.size // 4} fields and {poses} joint transforms  SHA-256 {digest.hexdigest()}", flush=True)
    return ticks, poses, digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--disc", type=Path)
    parser.add_argument("--exes", type=Path)
    parser.add_argument("--psx-work", type=Path)
    parser.add_argument("--cc", default=trial.base.find_cc())
    parser.add_argument("--native-only", action="store_true",
                        help="Compare native traces with saved hashes, without a reference build")
    subset = parser.add_mutually_exclusive_group()
    subset.add_argument("--case", choices=list(CASES), metavar="NAME", action="append", help="Repeat for a subset")
    subset.add_argument("--suite", choices=list(SUITES), help="Compare one group of recordings")
    parser.add_argument("--mcp-at", type=int, metavar="TICK",
                        help="Only print native MCP calls to pause one case at this reference tick")
    args = parser.parse_args()
    if args.mcp_at is not None:
        if args.native_only:
            parser.error("--mcp-at does not run comparisons")
        if not args.case or len(args.case) != 1:
            parser.error("--mcp-at requires exactly one --case")
        try:
            print(json.dumps(mcp_replay(args.case[0], args.mcp_at), indent=2))
        except ValueError as error:
            parser.error(str(error))
        return
    if args.native_only and args.case:
        parser.error("--native-only checks complete groups. Select one with --suite")
    if not args.disc or (not args.native_only and not (args.exes and args.psx_work)):
        parser.error("Supply --disc with --native-only, or --disc, --exes and --psx-work")
    if not args.cc:
        parser.error("A C11 compiler is required")
    disc = args.disc.resolve()
    manifest = json.loads((trial.ROOT / "data/disc-us.json").read_text(encoding="utf-8"))
    if trial.arcade_cache.digest(disc) != manifest["image"]["sha256"]:
        parser.error("Expected the US raw BIN for this reference check")
    if args.native_only:
        scratch = trial.arcade_cache.external(Path(tempfile.gettempdir()))
        with tempfile.TemporaryDirectory(dir=scratch, prefix="versus-native-") as temp:
            native_check(args.cc, disc, Path(temp), args.suite)
        return
    build = trial.arcade_cache.external(args.psx_work)
    exes = args.exes.resolve()
    for prog in ("top00", "ez00"):
        if trial.arcade_cache.digest(exes / f"{prog.upper()}.EXE") != manifest["executables"][prog]["sha256"]:
            parser.error(f"Expected the US executable for {prog}")
    config = json.loads((trial.ROOT / "data/runs-us.json").read_text(encoding="utf-8"))
    disabled = ",".join(config["disable_devices"])
    with tempfile.TemporaryDirectory(dir=build, prefix="versus-trial-") as temp:
        root = Path(temp)
        observe, native = trial.binaries(args.cc, build, root, versus=True)["versus"]
        title = trial.launch.title_state(build / "build" / ("ehrgeiz-headless-top00" + trial.SUFFIX),
                                         exes, str(disc), root / "title.bin", disabled)
        cases = dict.fromkeys(SUITES[args.suite] if args.suite else args.case or CASES)
        total_ticks = total_poses = 0
        traces = {}
        for name in cases:
            one, two, last, p1, p2 = CASES[name]
            start, outfits, _ = selection(name)
            folder = root / name
            folder.mkdir()
            # Run independently, before reference.bin even exists.
            trace = run_native(name, native, disc, folder)
            select = []
            variant = 26
            if name in ARENAS:
                _, selector, variant, _ = ARENAS[name]
                select += ["--poke", f"870:0x800f6cac={selector}"]
            for j, (who, costume) in enumerate(zip((one, two), outfits)):
                select += ["--poke", f"870:{0x800ea9c8+4*j:#x}={who}",
                           "--poke", f"870:{0x800f69fc+48*j:#x}={who+65536*costume}"]
            if 2 in outfits:
                # Third outfits need the title's unlock flags. Change only
                # this observation process, without a save or memory card.
                select += ["--poke", "870:0x801f19f8=255", "--poke", "870:0x801f19fc=196608"]
            cmd = [observe, exes / "EZ00.EXE", "--stack", "0x801ffff0", "--disc", disc,
                   "--frames", str(last+2), "--disable-device", disabled, "--vram-in", title,
                   "--input", trial.inputs(folder, 1, p1), "--input2", trial.inputs(folder, 2, p2),
                   *select, "--report", "report.txt"]
            result = subprocess.run(cmd, cwd=folder, capture_output=True, timeout=240,
                                    env=trial_env(name, EHR_TRIAL_FIRST=str(start),
                                                  EHR_TRIAL_LAST=str(last), EHR_TRIAL_VARIANT=str(variant)))
            if result.returncode != trial.launch.PSX_STOP_BUDGET:
                raise SystemExit(f"{name} observer stopped {result.returncode}, {result.stderr[-300:]!r}")
            check_score(name, folder, start, last, live=True)
            check_shots(name, folder, start, last, live=True)
            ticks, poses, traces[name] = compare(name, folder, start, last, trace)
            del trace
            (folder/"reference.bin").unlink()
            if name in MATCH_KOS:
                (folder/"native-score.bin").unlink()
                (folder/"reference-score.bin").unlink()
            if name in FLIGHTS:
                (folder/"native-shots.bin").unlink()
                (folder/"reference-shots.bin").unlink()
            total_ticks += ticks
            total_poses += poses
        if not args.case:
            print(json.dumps(fingerprints(traces), indent=2, sort_keys=True))
        print(f"{len(cases)} cases, {total_ticks} matching ticks for both players, "
              f"{total_poses} matching joint transforms")


if __name__ == "__main__":
    main()
