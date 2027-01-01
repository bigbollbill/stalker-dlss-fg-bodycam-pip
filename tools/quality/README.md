# Checking a change

From the repository root, run these commands in a Python 3.10 or 3.11 environment.

```shell
python -m pip install -r tools/quality/requirements.txt
python tools/quality/check.py
```

The check compares the working tree, including new untracked source files, with the common ancestor of `HEAD` and `origin/main`. Use `--base <ref>` for another target branch. Pull requests use their target commit. A nonzero exit means the check needs attention.

For C/C++, cpplint checks include directives, braces and inheritance declarations. For Python, Ruff checks for unused code, common bugs, unnecessary comprehensions and redundant control flow. Only diagnostics on added or edited lines count. The SDK, compressor and `src/3rd party` trees are excluded.

The default check and the pull request lint gate run cpplint and Ruff. To also measure functions with Lizard, run `python tools/quality/check.py --complexity`. Start with a maximum cyclomatic complexity of **15**, **80** non-comment lines of code, and **6** parameters. An inherited value over its limit can stay level or decrease. Each metric is compared independently, so shortening a function still leaves a new branching regression visible.
