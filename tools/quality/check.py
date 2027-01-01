"""Check first-party C/C++ and Python changes since the branch point."""

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

import cpplint
import lizard
import pygit2
from pygit2.enums import DiffFind, DiffOption


CPP = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inl"}
CPP_RULES = {"build/include", "readability/braces", "readability/inheritance"}
LIMITS = {"cyclomatic_complexity": 15, "nloc": 80, "parameter_count": 6}


def lint_cpp(path, source, changed):
    findings = []

    def report(filename, line, category, confidence, message):
        if (
            line in changed
            and category in CPP_RULES
            and not cpplint.IsErrorSuppressedByNolint(category, line)
        ):
            findings.append(f"{filename}:{line}: {message} [{category}]")

    cpplint.ProcessFileData(str(path), path.suffix[1:], source.split("\n"), report)
    return findings


def lint_python(path, changed):
    command = [
        sys.executable,
        "-m",
        "ruff",
        "check",
        "--exit-zero",
        "--output-format=json",
        "--select=F,B,C4,SIM",
        str(path),
    ]
    diagnostics = json.loads(subprocess.check_output(command))
    return [
        f"{path}:{d['location']['row']}: {d['message']} [{d['code']}]"
        for d in diagnostics
        if d["location"]["row"] in changed
    ]


def complexity(path, before, after, changed, old_lines):
    analyze = lizard.analyze_file.analyze_source_code
    previous = analyze(str(path), before).function_list
    for func in analyze(str(path), after).function_list:
        span = range(func.start_line, func.end_line + 1)
        if changed.isdisjoint(span):
            continue
        # Surviving lines identify edited signatures and disambiguate overloads.
        anchor = next((old_lines[n] for n in span if n in old_lines), None)
        old = next(
            (
                f
                for f in previous
                if anchor is not None and f.start_line <= anchor <= f.end_line
            ),
            None,
        )
        if old is None:
            old = next((f for f in previous if f.long_name == func.long_name), None)
        for metric, limit in LIMITS.items():
            value = getattr(func, metric)
            if value > max(limit, getattr(old, metric, 0)):
                yield f"{path}:{func.start_line}: {func.name} has {metric} {value} (limit {limit})"


def line_map(hunks, length):
    """Map surviving lines back to the base. The remaining lines are ours."""
    old = new = 1
    result = {}
    for hunk in hunks:
        # A zero-length side of a unified hunk points just before the edit.
        start = hunk.new_start + (hunk.new_lines == 0)
        result.update({n: old + n - new for n in range(new, start)})
        new = start + hunk.new_lines
        old = hunk.old_start + hunk.old_lines + (hunk.old_lines == 0)
    result.update({n: old + n - new for n in range(new, length + 1)})
    return result


def check_patch(repo, patch, *, check_complexity=False):
    path = Path(patch.delta.new_file.path)
    if path.is_symlink() or not path.is_file() or not patch.hunks:
        return
    source = (
        path.read_bytes().decode("utf-8-sig", errors="replace").replace("\r\n", "\n")
    )
    length = source.count("\n") + bool(source and not source.endswith("\n"))
    old_lines = line_map(patch.hunks, length)
    changed = set(range(1, length + 1)).difference(old_lines)
    if not changed:
        return
    if path.suffix.lower() == ".py":
        yield from lint_python(path, changed)
    else:
        yield from lint_cpp(path, source, changed)
    if check_complexity:
        old_blob = repo.get(patch.delta.old_file.id)
        before = old_blob.data.decode("utf-8-sig", errors="replace") if old_blob else ""
        yield from complexity(path, before, source, changed, old_lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", default="origin/main", help="target branch or commit")
    parser.add_argument(
        "--complexity",
        action="store_true",
        help="also run the optional Lizard function metrics",
    )
    args = parser.parse_args()
    repo = pygit2.Repository(pygit2.discover_repository("."))
    os.chdir(repo.workdir)
    base = repo.merge_base(repo.head.target, repo.revparse_single(args.base).id)
    if base is None:
        parser.error(f"HEAD and {args.base} have no common ancestor")
    flags = (
        DiffOption.SHOW_UNTRACKED_CONTENT
        | DiffOption.RECURSE_UNTRACKED_DIRS
        | DiffOption.IGNORE_SUBMODULES
    )
    diff = repo.diff(
        str(base), flags=flags | DiffOption.INCLUDE_UNTRACKED, context_lines=0
    )
    diff.find_similar(flags=DiffFind.FIND_RENAMES | DiffFind.FIND_FOR_UNTRACKED)
    findings = []
    for index, delta in enumerate(diff.deltas):
        path = Path(delta.new_file.path)
        if path.parts[0] in {"sdk", "compressor"} or path.parts[:2] == (
            "src",
            "3rd party",
        ):
            continue
        if path.suffix.lower() in CPP | {".py"}:
            findings.extend(
                check_patch(repo, diff[index], check_complexity=args.complexity)
            )
    for finding in findings:
        print(finding)
    print(f"{len(findings)} finding(s) in changes since {str(base)[:12]}")
    return bool(findings)


if __name__ == "__main__":
    sys.exit(main())
