#!/usr/bin/env python3
"""Validate the two locale files against each other and the sources.

The plugin formats translated text with printf-style placeholders, so a
translation that drops or reorders a conversion would read the wrong argument
at runtime.  This check runs in the meta CI job and fails on:

  * keys present in only one language, or duplicated in a file;
  * empty translations;
  * different printf conversion sequences between en-US and vi-VN;
  * ``obs_module_text("...")`` and tooltip keys that have no translation.

No third-party dependencies; the INI parser is intentionally small because the
files are generated and maintained in this repository.
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
LOCALES = {
    "en-US": ROOT / "data/locale/en-US.ini",
    "vi-VN": ROOT / "data/locale/vi-VN.ini",
}

KEY_VALUE = re.compile(r"^([^=\s][^=]*?)\s*=\s*(.*)$")
PRINTF = re.compile(
    r"%(?:%|[-+ #0]*\*?\d*(?:\.\*?\d+)?(?:hh|h|ll|l|j|z|t|L)?"
    r"[diouxXeEfFgGaAcspn])"
)
MODULE_TEXT = re.compile(r'obs_module_text\s*\(\s*"([^"]+)"\s*\)')
TOOLTIP_KEY = re.compile(r'"(Tooltip\.[A-Za-z0-9_.]+)"')


def parse_locale(path: pathlib.Path) -> tuple[dict[str, str], list[str]]:
    values: dict[str, str] = {}
    problems: list[str] = []

    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith((";", "#")):
            continue

        match = KEY_VALUE.match(line)
        if not match:
            problems.append(f"{path.name}:{number}: not a key=value line")
            continue

        key, value = match.group(1).strip(), match.group(2).strip()
        if key in values:
            problems.append(f"{path.name}:{number}: duplicate key {key}")
            continue
        values[key] = value

    return values, problems


def unquote(value: str) -> str:
    if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
        return value[1:-1]
    return value


def printf_signature(value: str) -> tuple[str, ...]:
    return tuple(PRINTF.findall(unquote(value)))


def source_keys() -> set[str]:
    keys: set[str] = set()
    for path in sorted((ROOT / "src").glob("*.c")):
        text = path.read_text(encoding="utf-8")
        keys.update(MODULE_TEXT.findall(text))
        keys.update(TOOLTIP_KEY.findall(text))
    return keys


def main() -> int:
    problems: list[str] = []
    parsed: dict[str, dict[str, str]] = {}

    for name, path in LOCALES.items():
        if not path.exists():
            problems.append(f"missing locale file {path.relative_to(ROOT)}")
            continue
        values, parse_problems = parse_locale(path)
        parsed[name] = values
        problems.extend(parse_problems)

    if len(parsed) != len(LOCALES):
        for problem in problems:
            print(f"FAIL: {problem}", file=sys.stderr)
        return 1

    en, vi = parsed["en-US"], parsed["vi-VN"]

    for key in sorted(en.keys() - vi.keys()):
        problems.append(f"{key}: present in en-US but missing from vi-VN")
    for key in sorted(vi.keys() - en.keys()):
        problems.append(f"{key}: present in vi-VN but missing from en-US")

    for key in sorted(en.keys() & vi.keys()):
        if not unquote(en[key]):
            problems.append(f"{key}: empty English text")
        if not unquote(vi[key]):
            problems.append(f"{key}: empty Vietnamese text")

        en_sig = printf_signature(en[key])
        vi_sig = printf_signature(vi[key])
        if en_sig != vi_sig:
            problems.append(
                f"{key}: printf placeholders differ: en-US={en_sig or ('none',)} "
                f"vi-VN={vi_sig or ('none',)}"
            )

    for key in sorted(source_keys() - en.keys()):
        problems.append(f"{key}: referenced by the sources but missing from en-US")
    for key in sorted(source_keys() - vi.keys()):
        problems.append(f"{key}: referenced by the sources but missing from vi-VN")

    if problems:
        for problem in problems:
            print(f"FAIL: {problem}", file=sys.stderr)
        return 1

    print(
        f"OK: {len(en)} locale keys, printf placeholders and source references "
        f"verified in en-US/vi-VN"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
