#!/usr/bin/env python3
"""Summarise state transitions and outcomes from FORCE.BIN bot logs."""

import argparse
from pathlib import Path


def parse_fields(line):
    result = {}
    for word in line.split():
        if "=" in word:
            key, value = word.split("=", 1)
            result[key] = value
    return result


def summarise(path):
    rows = []
    hits = hurts = 0
    with path.open() as stream:
        for line in stream:
            if line.startswith("frame="):
                rows.append(parse_fields(line))
            elif line.startswith("HIT "):
                hits += 1
            elif line.startswith("HURT "):
                hurts += 1

    print(f"\n== {path}")
    if not rows:
        print("no Force state rows")
        return

    previous = None
    first_kill = None
    for row in rows:
        transition = (row.get("level"), row.get("state"))
        if transition != previous:
            print(
                "transition "
                f"level={transition[0]} state={transition[1]} frame={row.get('frame')} "
                f"clock={row.get('clock')} timer={row.get('timer')} "
                f"health={row.get('health')} cam={row.get('cam')}"
            )
            previous = transition
        slots = row.get("slot", "").split(",")
        if first_kill is None and slots and slots[0] in ("6", "7"):
            first_kill = (row.get("clock"), row.get("health"), row.get("frame"))

    last = rows[-1]
    print(f"first kill: clock={first_kill[0]} health={first_kill[1]} frame={first_kill[2]}" if first_kill else "first kill: none")
    print(
        "last: "
        + " ".join(
            f"{key}={last.get(key)}"
            for key in ("frame", "level", "state", "clock", "timer", "health", "cam")
        )
    )
    print(f"events: hits={hits} hurts={hurts}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    for path in args.logs:
        summarise(path)


if __name__ == "__main__":
    main()
