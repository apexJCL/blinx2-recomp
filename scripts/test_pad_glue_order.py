#!/usr/bin/env python3
"""Order of the pad glue in src/pad_input.c's cat_pad_get_state.

The toolkit records the state the title gets (RECOMP_DEBUG=pad_record and
the in-game pad record, usb_gamepad_game_record), but only the game's glue
decides where in the poll that happens. A record taken before the host
actions' pad filter keeps a consumed chord (Guide+Y, the menu's buttons),
so its replay presses what the player never sent to the title; one taken
before the free camera's capture records the flight as Blinx moving. The
toolkit ctest has no enhancements layer to see this (review 2,
The tracker item), so this checks the order in the source:

  filter -> filtered state back in g -> script press -> pad_seen
  -> record -> packet number

  python3 scripts/test_pad_glue_order.py
  uv run pytest scripts/test_pad_glue_order.py
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PAD_INPUT = os.path.join(HERE, "..", "src", "pad_input.c")


def _strip_comments(src):
    src = re.sub(r"/\*.*?\*/", lambda m: " " * len(m.group(0)), src, flags=re.S)
    return re.sub(r"//[^\n]*", "", src)


def _source():
    with open(PAD_INPUT, encoding="utf-8") as f:
        return _strip_comments(f.read())


def _body(src, name):
    """The text of function name's definition, from its brace to its close."""
    m = re.search(r"^\w[^\n;]*\b" + name + r"\s*\([^;{]*\)\s*\{", src, flags=re.M)
    assert m, f"{name} not defined in pad_input.c"
    depth, i = 0, m.end() - 1
    for j in range(i, len(src)):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[i : j + 1]
    raise AssertionError(f"{name}: unbalanced braces")


def _at(body, pattern, what):
    hits = [m.start() for m in re.finditer(pattern, body)]
    assert len(hits) == 1, f"{what}: {len(hits)} matches in cat_pad_get_state, want 1"
    return hits[0]


def _macro(kw, cond):
    """(macro, defined?) for #ifdef X, #ifndef X and #if defined(X); the
    bare text for any other #if or #elif, which no step wants."""
    cond = cond.strip()
    if kw in ("ifdef", "ifndef"):
        return cond, kw == "ifdef"
    m = re.fullmatch(r"(!\s*)?defined\s*(?:\(\s*(\w+)\s*\)|\s(\w+))", cond)
    if kw == "if" and m:
        return m.group(2) or m.group(3), not m.group(1)
    return cond, True


def _guard(body, pos):
    """The innermost conditional branch open at pos, as (macro, defined?):
    the code under #else of #ifdef X is (X, False)."""
    stack = []
    for m in re.finditer(r"^\s*#\s*(ifdef|ifndef|if|endif|else|elif)\b([^\n]*)", body, flags=re.M):
        if m.start() >= pos:
            break
        kw = m.group(1)
        if kw in ("ifdef", "ifndef", "if"):
            stack.append(_macro(kw, m.group(2)))
        elif kw == "else" and stack:
            stack[-1] = (stack[-1][0], not stack[-1][1])
        elif kw == "elif" and stack:
            stack[-1] = _macro("elif", m.group(2))
        elif kw == "endif" and stack:
            stack.pop()
    return stack[-1] if stack else None


def _steps():
    body = _body(_source(), "cat_pad_get_state")
    return body, {
        "filter": _at(body, r"\bxbox_enhance_pad_filter\s*\(", "the pad filter"),
        "filtered": _at(body, r"\bg\s*=\s*st\.Gamepad\s*;", "the filtered state back in g"),
        "press": _at(body, r"\busb_gamepad_game_press\s*\(", "the script press"),
        "seen": _at(body, r"\bxbox_enhance_pad_seen\s*\(", "pad_seen"),
        "record": _at(body, r"\busb_gamepad_game_record\s*\(", "the record"),
        "packet": _at(body, r"\bg_packet\s*\[\s*port\s*\]\s*\+\+", "the packet number"),
    }


def test_record_after_filter_and_capture():
    _, at = _steps()
    order = ["filter", "filtered", "press", "seen", "record", "packet"]
    got = sorted(order, key=at.get)
    assert got == order, f"glue order {got}, want {order}"


def test_record_is_the_only_one():
    # A second record call elsewhere in the file would write the state
    # from another point in the poll.
    n = len(re.findall(r"\busb_gamepad_game_record\s*\(", _source()))
    assert n == 1, f"{n} usb_gamepad_game_record calls in pad_input.c, want 1"


def _code_lines(text):
    return [ln for ln in text.splitlines() if ln.strip() and not ln.lstrip().startswith("#")]


def _depth(text):
    return text.count("{") - text.count("}")


def test_record_runs_every_poll():
    # Not under an if: a disconnected port's zeros end a hold.
    # A statement of the function's own block (depth 1: no braced if, loop
    # or block around it), after a whole statement (no unbraced if).
    body, at = _steps()
    line_start = body.rfind("\n", 0, at["record"]) + 1
    assert body[line_start : at["record"]].strip() == "", "the record is not a statement of its own"
    before = body[:line_start]
    assert _depth(before) == 1, "the record sits inside a block (a braced condition?)"
    prev = _code_lines(before)[-1].rstrip()
    assert prev[-1:] in (";", "{", "}"), f"the record sits under a condition: {prev.strip()!r}"


def test_guards():
    body, at = _steps()
    want = {
        "filter": "CAT_HAVE_PAD_FILTER",
        "press": "CAT_HAVE_GAME_TAP",
        "seen": "CAT_HAVE_PAD_SEEN",
        "record": "CAT_HAVE_GAME_TAP",
    }
    for step, macro in want.items():
        got = _guard(body, at[step])
        assert got == (macro, True), f"{step} under {got}, want {macro} defined"


def _with_record(make):
    """The order checks over pad_input.c with its record line rewritten."""
    raw = open(PAD_INPUT, encoding="utf-8").read()
    line = "    usb_gamepad_game_record((int)port, &g);\n"
    assert raw.count(line) == 1, "the record line moved: update this test"
    return _strip_comments(raw.replace(line, make(line)))


def _fails(src, test):
    global _source
    keep = _source
    _source = lambda: src  # noqa: E731
    try:
        test()
    except AssertionError:
        return True
    finally:
        _source = keep
    return False


def test_the_checks_catch_a_moved_record():
    # Each check fails on the mistake it is for, so a pass above means
    # something: a braced or bare condition, the #else branch, and #if
    # defined(...) accepted as the same guard.
    braced = _with_record(lambda ln: "    if (connected) {\n" + ln + "    }\n")
    bare = _with_record(lambda ln: "    if (connected)\n" + ln)
    in_else = _with_record(lambda ln: "#else\n" + ln)
    assert _fails(braced, test_record_runs_every_poll)
    assert _fails(bare, test_record_runs_every_poll)
    assert _fails(in_else, test_guards)
    defined = _with_record(lambda ln: ln).replace(
        "#ifdef CAT_HAVE_GAME_TAP", "#if defined(CAT_HAVE_GAME_TAP)"
    )
    assert not _fails(defined, test_guards)
    assert not _fails(defined, test_record_runs_every_poll)


if __name__ == "__main__":
    tests = [v for k, v in sorted(globals().items()) if k.startswith("test_")]
    fails = 0
    for t in tests:
        try:
            t()
            print(f"PASS {t.__name__}")
        except AssertionError as e:
            fails += 1
            print(f"FAIL {t.__name__}: {e}")
    sys.exit(1 if fails else 0)
