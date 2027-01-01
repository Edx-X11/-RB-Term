#!/usr/bin/env python3
"""Checks the session RB-Term saved after reopening tests/session.json (see .github/workflows/ci.yml).

    tests/check_session.py saved.json

Each tab and split must come back with its profile and folder; a folder that no longer exists
falls back to the profile's own (the home folder).
"""
import json
import sys

# On a Mac /tmp is a link to /private/tmp, and the system gives the real name.
saved = json.loads(open(sys.argv[1], encoding="utf-8").read().replace("/private/tmp/", "/tmp/"))
problems = []


def need(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        problems.append(what)


need(saved.get("rb-term-session") == 1, "the session file has its marker")
tabs = saved.get("tabs", [])
need(len(tabs) == 2, "both tabs came back (%d)" % len(tabs))
first = tabs[0] if tabs else {}
need(first.get("split") == "side-by-side" and len(first.get("children", [])) == 2, "the first tab is split side by side")
left = first.get("children", [{}])[0]
need(left.get("folder") == "/tmp/rbt-session/left", "the left terminal is in its folder (%s)" % left.get("folder"))
right = first.get("children", [{}, {}])[1] if len(first.get("children", [])) > 1 else {}
need(right.get("split") == "stacked" and len(right.get("children", [])) == 2, "the right side is stacked in two")
kids = right.get("children", [{}, {}])
need(kids[0].get("folder") == "/tmp/rbt-session/right top", "a folder with a space comes back (%s)" % kids[0].get("folder"))
need(kids[1].get("folder", "").rstrip("/") not in ("/tmp/rbt-session/gone-by-now", ""), "a folder that's gone falls back to home (%s)" % kids[1].get("folder"))
second = tabs[1] if len(tabs) > 1 else {}
need(second.get("children", [{}])[0].get("folder") == "/tmp/rbt-session/second tab", "the second tab is in its folder")
need(all(c.get("profile") == "Shell" for c in [left] + kids), "every terminal kept its profile")
sys.exit(1 if problems else 0)
