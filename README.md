# Code Writer

**Authors:** Helena Arendacz, Jakub Janór, Piotr Pasula, Szymon Trofimiec
**Supervision:** Batłomiej Bosek
**Task board:** [Microsoft Planner](https://planner.cloud.microsoft/ui/web/plan/tKDxzTuwO0uz3KdscbwahpYABVtD/view/board?tid=eb0e26eb-bfbe-47d2-9e90-ebd2426dbceb)

Code Writer uses an LLM to solve competitive-programming problems in C++. It gives the model a problem
statement with example tests, compiles the answer, runs it against the tests, and feeds any failure back
to the model until the solution passes or the attempt limit is reached.

## How it works

```
problem_description.txt + public examples
        │
        ▼
   ┌─────────┐  code   ┌─────────┐  binary  ┌────────────────────────┐
   │   LLM   │ ──────▶ │   g++   │ ───────▶ │ run public tests       │
   └─────────┘         └─────────┘          │ then secret tests      │
        ▲                   │ errors        └────────────────────────┘
        │                   ▼                          │ failure
        └──────── error report (compiler output, ◀─────┘
                  failing input / output / expected)
```

1. The model gets the system prompt (`config/prompts/system.txt`) and the task (`config/prompts/user_task.txt`),
   with the problem description and all public test inputs and outputs filled in.
2. The C++ code is extracted from the reply and saved as `main.cpp` in the problem folder.
3. It is compiled with the configured flags (`-O2 -std=c++17 -Wall -Wextra -Wshadow` by default).
4. The binary runs on every public test (15 s limit each). Output is compared ignoring whitespace differences.
5. If all public tests pass, the secret tests run. The model never sees their contents.
6. On failure, the model gets an error report (`config/prompts/error_fix.txt`) with the compiler output,
   the crash reason, or the failing test's input, output and expected output. Secret failures are reported
   only as "This test is secret". The loop goes back to step 2.

It stops when all tests pass (exit code 0) or after the maximum number of attempts (exit code 1).

## Quick start (Docker)

Requirements: Docker with Compose and a Gemini API key from [Google AI Studio](https://aistudio.google.com/apikey).

The key is read only from the `GEMINI_API_KEY` environment variable. Never put it in a file in the repository.

```sh
docker compose build
export GEMINI_API_KEY=...        # PowerShell: $env:GEMINI_API_KEY = "..."
docker compose run --rm app poetry run python src/main.py resources/factorial
```

`docker-compose.yml` passes `GEMINI_API_KEY` from your shell into the container.

## Command-line options

```
python src/main.py <problem_dir> [options]
```

| Option | Description |
|---|---|
| `problem_dir` | Problem folder, e.g. `resources/skretka` (required) |
| `--profile NAME` | Config profile from `config/profiles/` (default: `default`) |
| `-v`, `--verbose` | Debug-level logging |

The profile is chosen from `--profile`, then the `CODEWRITER_PROFILE` environment variable, then
`active_profile` in `config/settings.json`.

## Problems

Problems live in `resources/`. Each problem is a folder:

```
resources/<problem>/
├── problem_description.txt   # statement given to the model
├── tests_public/             # shown to the model as examples, and run
│   ├── in/1                  # stdin for test 1
│   └── expected/1            # expected stdout for test 1
└── tests_secret/             # run only after public tests pass; never shown to the model
    ├── in/1
    └── expected/1
```

Tests are matched by file name (`in/N` ↔ `expected/N`). If `tests_secret/` is missing, the secret tests are
skipped with a warning. Copy `resources/template` to start a new problem.

Available problems: `factorial`, `primes`, `prime-reduction`, `order`, `big-int-division`, `skretka`.

A run writes these files into the problem folder (they are git-ignored): `main.cpp` (the last generated
solution), `main` (the binary), and `out/` and `error/` in each test folder (the program's stdout and stderr
per test).

## Benchmark set

`scripts/build_dataset.py` builds 120 Codeforces problems (rating 800–2400, late 2024 – 2025) from the
[open-r1/codeforces](https://huggingface.co/datasets/open-r1/codeforces) dataset. Interactive problems,
problems with several correct answers and problems with file I/O are excluded.

```sh
pip install huggingface_hub pyarrow      # or: poetry install --with dataset
python scripts/build_dataset.py          # ~6 GB download; downloaded files are deleted as it goes
```

It writes `benchmark/manifest.json` (problem list, dev/test split, dataset revision; committed) and two
git-ignored folders:

- `benchmark/problems/<id>/`: statement, `problem.json` (time and memory limits, rating, tags) and the
  examples as `tests_public/`, in the same layout as `resources/`;
- `benchmark/hidden/<id>/`: the hidden tests (official tests plus validated generated ones, in `in/` and
  `expected/`). The system must never read them; they are only for scoring.

About a third of the problems are `dev` (for tuning thresholds), the rest are `test` (for the final numbers).
The same seed and revision give the same set.

## Configuration

`config/settings.json` holds the defaults, and each file in `config/profiles/` overrides them. The main settings:

| Setting | Meaning |
|---|---|
| `model.model` | Gemini model name, e.g. `gemini-3.8-flash` |
| `parameters.max_attempts` | Maximum number of attempts (first solution plus fixes) |
| `environment.compiler`, `environment.flags` | Compiler and flags; also shown to the model in the system prompt |

To manage profiles:

```sh
python config_manager.py list            # list profiles
python config_manager.py view default    # show a profile
python config_manager.py switch NAME     # set active_profile in settings.json
python config_manager.py current         # show the active profile
```

## Debugging a run

- `-v` adds debug logging.
- After a run, look at `main.cpp` and `tests_*/out/`, `tests_*/error/` in the problem folder.

## Running without Docker

Docker is recommended: the generated code often uses `<bits/stdc++.h>`, which is only available with GCC
(not with Apple's clang, which is what `g++` runs on macOS).

On Linux with Python 3.12, `g++` and [Poetry](https://python-poetry.org):

```sh
poetry install --no-root
poetry run python src/main.py resources/factorial
```

On Arch Linux, `./install.sh` builds a package (via `PKGBUILD`) that installs a `code-writer` command;
`./uninstall.sh` removes it.

## Project structure

```
src/main.py                     # CLI entry point and the attempt loop
src/CodeWriter/core/
    solver.py                   # builds prompts, extracts code, runs validation
    client.py                   # Gemini client
    compiler.py                 # compiles main.cpp with g++
    runner.py                   # runs the binary on a test with a time limit
    tester.py                   # compares output with expected output
src/CodeWriter/utils/           # config loading, prompt/history, logging, file helpers
config/                         # settings.json, profiles/, prompts/
resources/                      # small hand-made problems and their tests
scripts/build_dataset.py        # builds the Codeforces benchmark set in benchmark/
legacy/                         # earlier C++ prototype (not used)
```

## Safety

The app compiles and runs code written by an LLM. Run it in Docker rather than directly on your machine.
