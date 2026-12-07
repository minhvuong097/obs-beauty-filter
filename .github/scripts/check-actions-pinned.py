#!/usr/bin/env python3
"""Verify that every third-party GitHub Action is pinned to a commit SHA.

Tag references such as ``actions/checkout@v7`` can be moved or taken over, so
a compromised action would run with the workflow's permissions.  This check
requires a full 40-character commit SHA plus a version comment for every
external action, and a digest for Docker actions.  Local actions (``./...``)
are skipped.

Usage: python3 .github/scripts/check-actions-pinned.py
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WORKFLOW_GLOBS = (
    ".github/workflows/*.yml",
    ".github/workflows/*.yaml",
)

USES_RE = re.compile(r"^\s*(?:-\s*)?uses:\s*(?P<value>.*?)\s*$")
SHA_RE = re.compile(r"@[0-9a-f]{40}$")
DOCKER_RE = re.compile(r"^docker://.+@sha256:[0-9a-f]{64}$")
VERSION_COMMENT_RE = re.compile(r"^v\S+")


def split_comment(value):
    """Split a YAML scalar from its inline comment.

    A ``#`` starts a comment at the beginning of the line or after whitespace;
    it is part of the value otherwise.  This keeps the check independent of
    PyYAML while still handling the normal ``@sha # v1.2.3`` form.
    """
    for index, char in enumerate(value):
        if char != "#":
            continue
        if index == 0 or value[index - 1].isspace():
            return value[:index].rstrip(), value[index + 1 :].strip()
    return value.rstrip(), ""


def check_file(path, display):
    violations = []
    pinned = 0

    with open(path, encoding="utf-8") as handle:
        for number, line in enumerate(handle, 1):
            stripped = line.strip()
            if not stripped or stripped.startswith("#"):
                continue

            match = USES_RE.match(line)
            if not match:
                continue

            value, comment = split_comment(match.group("value"))

            if value.startswith("./"):
                continue

            if value.startswith("docker://"):
                if DOCKER_RE.match(value):
                    pinned += 1
                else:
                    violations.append(
                        f"{display}:{number}: docker action must use a sha256 digest: "
                        f"{stripped}"
                    )
                continue

            sha_ok = SHA_RE.search(value) is not None
            comment_ok = VERSION_COMMENT_RE.match(comment) is not None
            if sha_ok and comment_ok:
                pinned += 1
            elif not sha_ok and not comment_ok:
                violations.append(
                    f"{display}:{number}: action must be pinned to a commit SHA with a "
                    f"version comment: {stripped}"
                )
            elif not sha_ok:
                violations.append(
                    f"{display}:{number}: action must be pinned to a 40-character commit "
                    f"SHA: {stripped}"
                )
            else:
                violations.append(
                    f"{display}:{number}: pinned action must keep a '# v...' version "
                    f"comment: {stripped}"
                )

    return violations, pinned


def main():
    files = []
    for pattern in WORKFLOW_GLOBS:
        files.extend(glob.glob(os.path.join(ROOT, pattern)))
    files = sorted(set(files))

    if not files:
        print("FAIL: no workflow files found", file=sys.stderr)
        return 1

    violations = []
    pinned = 0
    for path in files:
        display = os.path.relpath(path, ROOT)
        found, count = check_file(path, display)
        violations.extend(found)
        pinned += count

    if violations:
        for violation in violations:
            print(violation, file=sys.stderr)
        print(f"FAIL: {len(violations)} unpinned action(s)", file=sys.stderr)
        return 1

    print(f"OK: {pinned} actions pinned")
    return 0


if __name__ == "__main__":
    sys.exit(main())
