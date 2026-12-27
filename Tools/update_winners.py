#!/usr/bin/env python3
"""
Finds the tunes that placed first, second or third in a music competition, as
mentioned in the HVSC's STIL.txt, and writes them to Data/Tags/Winners.txt.

    python Tools/update_winners.py [--dry-run] [HVSC.zip or C64Music folder]

Without a path it uses the app's HVSC (paths/hvsc in settings.yml). It prints
every tune that is new or gone compared to the current list, with the sentence
that decided it.
"""

import os
import re
import sys
import zipfile
from pathlib import Path

WINNERS = Path(__file__).resolve().parent.parent / "Data" / "Tags" / "Winners.txt"
PREFIX = "$HVSC$"

RANK = r"(?:1st|2nd|3rd|3th|first|second|third|#[123]\b)"

PLACED = re.compile("|".join((
    rf"(?<!in the )\b{RANK} (?:or {RANK} )?(?:place|prize)\b",
    rf"\b(?:came|finished|placed|ranked|voted|landing|landed|finish) (?:joint |shared )?{RANK}(?!\w)",
    rf"\b{RANK} (?:in|at) the\b",
    rf"\b{RANK} placed\b",
    r"\bwon\b",
    r"\bwinner of\b",
    r"\bwinning it\b",
)), re.IGNORECASE)

EVENT = re.compile(r"compo|competition|contest|party|released at|\bprize\b|\bplace\b.{0,20}\bat\b", re.IGNORECASE)

# Placements of something else: the demo a tune was used in, a song contest, a tune that did not win
NOT_A_WIN = re.compile(r"demo ?comp|\bdemo\b.*\bwon\b|singing contest|eurovision|\bnone of\b|\bif you\b|stealing|taken part in the same|\bwho won\b|won the battle", re.IGNORECASE)
OTHER_ENTRY = re.compile(r"\bdemo\b|\bintro\b|trackmo|\b4k\b", re.IGNORECASE)

# The comment is about another version or another tune
NOT_THIS_TUNE = {
    "/MUSICIANS/A/Alien_WOW/R_evolution.sid",       # the PC original placed 3rd, the SID 4th
    "/MUSICIANS/M/Metal/Camel_Funk.sid",            # an Amiga multichannel tune placed 2nd
}

SENTENCE_END =re.compile(r"(?<=[.!?])[\")]*\s+(?=[\"(]*[A-Z])")


def fail(text):
    sys.exit("error: " + text)


def hvsc_from_settings():
    settings = Path(os.environ["APPDATA"]) / "ultraSID" / "settings.yml"
    section = ""

    for line in settings.read_text(encoding="utf-8").splitlines():
        if line and not line[0].isspace():
            section = line.strip()
        elif section == "paths:" and line.strip().startswith("hvsc:"):
            return line.split(":", 1)[1].strip().strip("\"'")

    fail(f"no paths/hvsc in {settings}")


def read_stil(hvsc):
    if hvsc.is_dir():
        return (hvsc / "DOCUMENTS" / "STIL.txt").read_bytes().decode("latin-1")

    with zipfile.ZipFile(hvsc) as z:
        for name in z.namelist():
            if name.endswith("DOCUMENTS/STIL.txt"):
                return z.read(name).decode("latin-1")

    fail(f"no STIL.txt in {hvsc}")


def comments(stil):
    """Yields (path, comment), the comment on one line"""
    path = ""
    comment = []

    for line in stil.splitlines() + [""]:
        field = re.match(r" *([A-Z]+): (.*)", line)

        if comment and (field or not line.startswith("         ")):
            yield path, " ".join(comment)
            comment = []

        if line.startswith("/"):
            path = line.strip()
        elif field and field[1] == "COMMENT":
            comment = [field[2].strip()]
        elif comment:
            comment.append(line.strip())


def placement(comment):
    """The sentence that mentions a top three place in a music competition, or None"""
    previous = ""

    for sentence in SENTENCE_END.split(comment):
        # The event is often named one sentence before the place
        context = previous + " " + sentence
        previous = sentence

        if not PLACED.search(sentence) or not EVENT.search(context):
            continue

        if NOT_A_WIN.search(sentence):
            continue

        if OTHER_ENTRY.search(sentence) and "music" not in sentence.lower():
            continue

        return sentence

    return None


def main():
    args = sys.argv[1:]
    dry_run = "--dry-run" in args
    paths = [a for a in args if a != "--dry-run"]

    hvsc = Path(paths[0] if paths else hvsc_from_settings())
    if not hvsc.exists():
        fail(f"{hvsc} not found")

    found = {}
    for path, comment in comments(read_stil(hvsc)):
        sentence = placement(comment)
        if sentence and path.endswith(".sid") and path not in NOT_THIS_TUNE:
            found.setdefault(path, sentence)

    current = [line.removeprefix(PREFIX) for line in WINNERS.read_text(encoding="utf-8").splitlines() if line]

    for path in sorted(set(found) - set(current), key=str.lower):
        print(f"new:  {path}\n      {found[path]}")
    for path in current:
        if path not in found:
            print(f"gone: {path}")

    print(f"{len(found)} winners, the list had {len(current)}")

    if not dry_run:
        WINNERS.write_text("".join(f"{PREFIX}{p}\n" for p in sorted(found, key=str.lower)), encoding="utf-8")
        print(f"written to {WINNERS}")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
