
from pathlib import Path
import argparse
import re
import shutil
import sys


ROOT = Path(__file__).resolve().parent

CHECKER = ROOT / "kirc/src/parser/checker.cpp"
BACKUP = CHECKER.with_suffix(".cpp.bak")

EXPECTED_CALLS = 236


def skip_string(source: str, pos: int) -> int:
    quote = source[pos]
    pos += 1

    while pos < len(source):
        if source[pos] == "\\":
            pos += 2
            continue

        if source[pos] == quote:
            return pos + 1

        pos += 1

    raise ValueError("Unterminated string or character literal")


def skip_comment(source: str, pos: int) -> int:
    if source.startswith("//", pos):
        end = source.find("\n", pos + 2)
        return len(source) if end == -1 else end + 1

    if source.startswith("/*", pos):
        end = source.find("*/", pos + 2)

        if end == -1:
            raise ValueError("Unterminated block comment")

        return end + 2

    return pos


def find_matching_parenthesis(source: str, opening: int) -> int:
    stack = []
    pairs = {
        "(": ")",
        "[": "]",
        "{": "}",
    }

    pos = opening

    while pos < len(source):
        char = source[pos]

        if char in ('"', "'"):
            pos = skip_string(source, pos)
            continue

        if source.startswith("//", pos) or source.startswith("/*", pos):
            pos = skip_comment(source, pos)
            continue

        if char in pairs:
            stack.append(pairs[char])

        elif char in ")]}":
            if not stack or stack[-1] != char:
                raise ValueError(
                    f"Unbalanced delimiter at offset {pos}"
                )

            stack.pop()

            if not stack:
                return pos

        pos += 1

    raise ValueError("Unclosed error() call")


def split_arguments(arguments: str) -> list[str]:
    result = []
    start = 0
    stack = []

    pairs = {
        "(": ")",
        "[": "]",
        "{": "}",
    }

    pos = 0

    while pos < len(arguments):
        char = arguments[pos]

        if char in ('"', "'"):
            pos = skip_string(arguments, pos)
            continue

        if arguments.startswith("//", pos) or arguments.startswith("/*", pos):
            pos = skip_comment(arguments, pos)
            continue

        if char in pairs:
            stack.append(pairs[char])

        elif char in ")]}":
            if not stack or stack[-1] != char:
                raise ValueError("Unbalanced argument expression")

            stack.pop()

        elif char == "," and not stack:
            result.append(arguments[start:pos].strip())
            start = pos + 1

        pos += 1

    final = arguments[start:].strip()

    if final:
        result.append(final)

    return result


def find_error_calls(source: str) -> list[tuple[int, int, str]]:
    calls = []
    pos = 0

    while pos < len(source):
        char = source[pos]

        if char in ('"', "'"):
            pos = skip_string(source, pos)
            continue

        if source.startswith("//", pos) or source.startswith("/*", pos):
            pos = skip_comment(source, pos)
            continue

        match = re.match(r"[A-Za-z_]\w*", source[pos:])

        if not match:
            pos += 1
            continue

        identifier = match.group()
        start = pos
        pos += len(identifier)

        if identifier != "error":
            continue

        previous = start - 1

        while previous >= 0 and source[previous].isspace():
            previous -= 1

        # Не трогаем TypeChecker::error в определении метода.
        if previous >= 1 and source[previous - 1:previous + 1] == "::":
            continue

        opening = pos

        while opening < len(source) and source[opening].isspace():
            opening += 1

        if opening >= len(source) or source[opening] != "(":
            continue

        closing = find_matching_parenthesis(source, opening)
        arguments = source[opening + 1:closing]

        calls.append((start, closing + 1, arguments))

        pos = closing + 1

    return calls


def migrate(source: str) -> tuple[str, int]:
    calls = find_error_calls(source)

    replacements = []

    for start, end, arguments in calls:
        parsed = split_arguments(arguments)

        if len(parsed) != 1:
            raise ValueError(
                "Expected exactly one argument in error(), "
                f"got {len(parsed)}:\n{arguments}"
            )

        message = parsed[0]

        replacement = (
            "throw CompilerError(\n"
            "            DiagnosticKind::TypeMismatch,\n"
            "            0,\n"
            "            0,\n"
            '            std::string("Type error: ") + (\n'
            f"                {message}\n"
            "            )\n"
            "        )"
        )

        replacements.append((start, end, replacement))

    # Замены выполняются с конца файла, чтобы offsets не смещались.
    for start, end, replacement in reversed(replacements):
        source = source[:start] + replacement + source[end:]

    return source, len(calls)


def main():
    parser = argparse.ArgumentParser(
        description="Migrate TypeChecker error() calls to CompilerError"
    )

    parser.add_argument(
        "--apply",
        action="store_true",
        help="Write changes to checker.cpp"
    )

    parser.add_argument(
        "--expected-count",
        type=int,
        default=EXPECTED_CALLS,
        help=f"Expected number of calls (default: {EXPECTED_CALLS})"
    )

    args = parser.parse_args()

    if not CHECKER.exists():
        print(f"[ERROR] File not found: {CHECKER}")
        sys.exit(1)

    source = CHECKER.read_text(encoding="utf-8")

    if '#include "error.hpp"' not in source:
        print('[ERROR] checker.cpp does not include "error.hpp"')
        sys.exit(1)

    try:
        updated, count = migrate(source)
    except ValueError as error:
        print(f"[ERROR] {error}")
        sys.exit(1)

    if count == 0:
        print("[INFO] No error() calls found. Already migrated?")
        return

    if count != args.expected_count:
        print(
            f"[ERROR] Expected {args.expected_count} calls, "
            f"found {count}."
        )
        print("No files were modified.")
        print("Inspect checker.cpp before changing --expected-count.")
        sys.exit(1)

    print(f"[INFO] Found {count} error() calls.")

    if not args.apply:
        print("[DRY RUN] No files modified.")
        print("Run with --apply to perform migration.")
        return

    if BACKUP.exists():
        print(f"[ERROR] Backup already exists: {BACKUP}")
        print("Remove or rename it manually before retrying.")
        sys.exit(1)

    shutil.copy2(CHECKER, BACKUP)
    CHECKER.write_text(updated, encoding="utf-8")

    print("[OK] Migration completed.")
    print(f"[BACKUP] {BACKUP}")
    print(f"[CHANGED] {CHECKER}")


if __name__ == "__main__":
    main()
