#!/usr/bin/env python3
"""Check that the committed .ts files still match the sources.

lupdate rewrites the translations from the sources, so running it on a copy
of the committed files and comparing the result answers one question: does
the code still contain exactly the strings the translators translated?

The comparison is semantic, not textual. lupdate rewrites line numbers,
attributes and the order of contexts, and a new Qt release formats the XML
slightly differently; a byte diff therefore reports "out of date" for files
that are perfectly fine. What actually matters is the set of
(context, source) messages, their translations and whether any of them is
still unfinished.

Usage: tests/check_translations.py [--src src] [--ts-dir res/translations]
Exits 0 when everything is in sync, 1 otherwise (GitHub annotations included).
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

# Qt6 installs the tools into /usr/lib/qt6/bin, which is not always on PATH
# (Debian/Ubuntu ship qt6-l10n-tools that way), so every known name and
# location is tried before giving up.
LUPDATE_CANDIDATES = [
    os.environ.get("LUPDATE"),
    shutil.which("lupdate"),
    shutil.which("lupdate-qt6"),
    shutil.which("lupdate6"),
    "/usr/lib/qt6/bin/lupdate",
    "/usr/lib/qt6/bin/lupdate-qt6",
    shutil.which("pyside6-lupdate"),
]


def find_lupdate():
    tried = []
    for candidate in LUPDATE_CANDIDATES:
        if not candidate:
            continue
        tried.append(candidate)
        if os.path.isfile(candidate) and os.access(candidate, os.X_OK):
            return candidate
    sys.stderr.write(
        "lupdate was not found; install the Qt6 l10n tools "
        "(qt6-l10n-tools) or point $LUPDATE at the binary.\n"
        "Tried: " + ", ".join(tried) + "\n"
    )
    return None


def read_messages(path):
    """Returns {(context, source): (translation, state)} for one .ts file."""
    root = ET.parse(path).getroot()
    messages = {}
    for context in root.findall("context"):
        name = context.findtext("name") or ""
        for message in context.findall("message"):
            source = message.findtext("source") or ""
            translation = message.find("translation")
            if translation is None:
                text, state = "", "unfinished"
            else:
                # Plural forms are several <numerusform> children.
                text = "".join(translation.itertext())
                state = translation.get("type") or "finished"
            messages[(name, source)] = (text, state)
    return messages


def first_line(text):
    stripped = text.strip()
    if not stripped:
        return "(empty source)"
    line = stripped.splitlines()[0]
    return (line[:70] + "...") if len(line) > 70 else line


def compare(name, committed_path, generated_path):
    """Returns a list of human-readable problems for one translation."""
    problems = []
    committed = read_messages(committed_path)
    generated = read_messages(generated_path)

    if not generated:
        problems.append("lupdate extracted no messages at all - check the source path")
        return problems

    for (context, source), (text, state) in generated.items():
        label = "%s/%s: %s" % (name, context, first_line(source))
        if state in ("unfinished", "vanished") or not text.strip():
            problems.append("untranslated: " + label)
            continue
        if (context, source) not in committed:
            problems.append("missing entry in the committed file: " + label)

    for context, source in committed:
        if (context, source) not in generated:
            problems.append(
                "stale entry no longer in the sources: %s/%s: %s"
                % (name, context, first_line(source))
            )

    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--src", default="src", help="source tree to scan")
    parser.add_argument(
        "--ts-dir", default="res/translations", help="directory with the .ts files"
    )
    args = parser.parse_args()

    ts_files = sorted(
        f for f in os.listdir(args.ts_dir) if f.startswith("rufus_") and f.endswith(".ts")
    )
    if not ts_files:
        sys.stderr.write("no .ts files found in %s\n" % args.ts_dir)
        return 1

    lupdate = find_lupdate()
    if lupdate is None:
        return 1

    work = tempfile.mkdtemp(prefix="rufus-ts-")
    try:
        copies = []
        for name in ts_files:
            shutil.copy(os.path.join(args.ts_dir, name), os.path.join(work, name))
            copies.append(os.path.join(work, name))

        command = [lupdate, args.src, "-ts"] + copies + [
            "-no-obsolete",
            "-locations", "none",
        ]
        result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        output = result.stdout.decode("utf-8", "replace")
        if result.returncode != 0:
            sys.stderr.write("lupdate failed (exit %d):\n%s\n" % (result.returncode, output))
            return 1

        problems = []
        for name in ts_files:
            problems.extend(
                compare(
                    name,
                    os.path.join(args.ts_dir, name),
                    os.path.join(work, name),
                )
            )

        if not problems:
            print("%d translation file(s) match the sources" % len(ts_files))
            return 0

        for problem in problems:
            print("::error title=Translations::" + problem)
        print(
            "\n%d problem(s). Run 'cmake --build build --target lupdate', "
            "fill in the new strings and commit the result." % len(problems)
        )
        return 1
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
