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
3. It is compiled with the configured flags (`-O3 -Wall -Wshadow -Wextra -Werror` by default).
4. The binary runs on every public test, within the time and memory limits (see [Time and memory limits](#time-and-memory-limits)).
   Output is compared ignoring whitespace differences.
5. If all public tests pass, the secret tests run. The model never sees their contents.
6. On failure, the model gets an error report (`config/prompts/error_fix.txt`) with the compiler output,
   the crash reason, or the failing test's input, output and expected output. Secret failures are reported
   only as "This test is secret". The loop goes back to step 2.

It stops when all tests pass (exit code 0) or after the maximum number of attempts (exit code 1).

## Quick start (Docker)

Requirements: Docker with Compose, and an LLM: a local [Ollama](https://ollama.com) server, or an API key for Gemini, OpenAI, Mistral or DeepSeek.

```sh
docker compose build
```

Then create your config file, `codewriter.json`, in the project root. It says which LLM to use, and the
program reads its settings only from this file (like `CMakeLists.txt` for CMake):

```sh
cp codewriter.example.json codewriter.json
```

`codewriter.json` is git-ignored, so it's safe to put an API key in it. You can also leave `api_key` out
and set `GEMINI_API_KEY`, `OPENAI_API_KEY`, `MISTRAL_API_KEY` or `DEEPSEEK_API_KEY` in your shell instead;
`docker-compose.yml` passes them into the container.

### With Ollama

Start Ollama on your machine and download a model:

```sh
ollama serve          # or: brew services start ollama
ollama pull qwen3:14b
```

`codewriter.json`:

```json
{
  "model": {
    "provider": "ollama",
    "model": "qwen3:14b",
    "base_url": "http://host.docker.internal:11434"
  }
}
```

`host.docker.internal` lets the container reach Ollama on your host (use `http://localhost:11434` without
Docker). If you get `Connection refused`, make Ollama listen on all interfaces with `OLLAMA_HOST=0.0.0.0`
and restart it.

### With Gemini

`codewriter.json`:

```json
{
  "model": {
    "provider": "gemini",
    "model": "gemini-3.8-flash",
    "api_key": "YOUR_GEMINI_KEY"
  }
}
```

Get a key in [Google AI Studio](https://aistudio.google.com/apikey).

### With ChatGPT (OpenAI)

`codewriter.json`:

```json
{
  "model": {
    "provider": "openai",
    "model": "gpt-5",
    "api_key": "YOUR_OPENAI_KEY"
  }
}
```

Get a key at [platform.openai.com/api-keys](https://platform.openai.com/api-keys). The API is billed
separately from a ChatGPT subscription. Use any model name from
[OpenAI's model list](https://platform.openai.com/docs/models). `base_url` is optional (default
`https://api.openai.com/v1`); set it to use another OpenAI-compatible server.

### With Mistral or DeepSeek

```json
{
  "models": [
    { "name": "codestral", "provider": "mistral", "model": "codestral-latest", "api_key": "YOUR_MISTRAL_KEY" },
    { "name": "deepseek", "provider": "deepseek", "model": "deepseek-flash", "api_key": "YOUR_DEEPSEEK_KEY" }
  ]
}
```

Get keys at [console.mistral.ai](https://console.mistral.ai) and
[platform.deepseek.com](https://platform.deepseek.com). Model names are listed in
[Mistral's docs](https://docs.mistral.ai/getting-started/models/) and
[DeepSeek's docs](https://api-docs.deepseek.com/quick_start/pricing). `codestral-latest` is Mistral's coding
model; `deepseek-flash` is DeepSeek's cheap fast model and `deepseek-v4-pro` its stronger, pricier one
(prices are halved off-peak: outside 01:00-04:00 and 06:00-10:00 UTC on weekdays).

### Several models

Use `models` (a list) instead of `model` to run the same problem with each model in turn and get a
summary at the end. `name` identifies an entry (it defaults to the `model` value); an entry's own
`parameters` override the global ones.

```json
{
  "models": [
    { "name": "qwen", "provider": "ollama", "model": "qwen3:14b", "base_url": "http://host.docker.internal:11434" },
    { "name": "gemini", "provider": "gemini", "model": "gemini-3.8-flash", "api_key": "YOUR_GEMINI_KEY",
      "parameters": { "max_attempts": 30 } }
  ],
  "parameters": { "max_attempts": 10 }
}
```

```
📊 Summary:
  qwen                 ❌ failed after 10 attempt(s)
  gemini               ✅ passed after 2 attempt(s)
```

`--model qwen` runs only that entry. The exit code is 0 only if every model that ran solved the problem.
The models run one after another in the same problem folder, so `main.cpp` and `out/` are left from the
last model.

### Run a problem

```sh
docker compose run --rm app poetry run python src/main.py resources/factorial
```

## Command-line options

```
python src/main.py <problem_dir> [options]
```

| Option | Description |
|---|---|
| `problem_dir` | Problem folder, e.g. `resources/skretka` (required) |
| `-c`, `--config FILE` | Config file to use (default: `codewriter.json` in the current directory) |
| `-m`, `--model NAME` | Run only the model with this `name` from the config (default: all of them) |
| `--debug` | Print the system prompt and every prompt sent to the LLM, with the conversation size |
| `-v`, `--verbose` | Debug-level logging |

Keep several config files to switch between models, e.g. `--config qwen.json` or `--config gemini.json`.

## Problems

Problems live in `resources/`. Each problem is a folder:

```
resources/<problem>/
├── problem_description.txt   # statement given to the model
├── limits.json               # optional: time and memory limits for this problem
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

To check the solver's last answer (`main.cpp`) for a benchmark problem on its hidden tests:

```sh
docker compose run --rm app poetry run python scripts/score_solution.py 2061C 2043D
```

To run the solver on benchmark problems and score every answer on the hidden tests (configuration A of
the plan: the current loop with no extra checks):

```sh
docker compose run --rm app poetry run python scripts/run_benchmark.py            # 20 dev problems
docker compose run --rm app poetry run python scripts/run_benchmark.py --problems 2009A 2061C
```

Each problem is solved in a copy under `runs/<date-time>/<model>/<id>/` (git-ignored), with
`results.jsonl` per model and a `summary.md` table: how many answers passed all hidden tests, how many the
loop accepted, and how many it accepted although they were wrong. `--resume` continues an interrupted run.
Requests that fail with 429 or 5xx (overloaded or rate-limited provider) are retried after 10, 30, 60 and
120 s before the attempt counts as failed.

About a third of the problems are `dev` (for tuning thresholds), the rest are `test` (for the final numbers).
The same seed and revision give the same set.

## Verification (stage 1)

`scripts/verify_problem.py` decides, without known answers, whether to vouch for a solution:

1. a **validator** agent checks the input format and constraints (it must accept every example);
2. a **generator** agent writes random inputs: small, medium and max-size (inputs the validator rejects are dropped);
3. a **brute-force** agent writes a slow, obviously correct solution (it must pass the examples);
4. every solution of the **pool** runs on the small and medium inputs, and solutions with identical outputs form groups;
5. **verdict** "vouch" only if the largest group holds at least half of the pool (`--threshold`), matches the
   brute force on every small and medium input the brute force finishes in 10 s, and one of its solutions fits
   the time and memory limits on the max inputs. Otherwise "not sure", with the reason in `report.json`.

```sh
docker compose run --rm app poetry run python scripts/verify_problem.py 2041M --pool 5 --score
docker compose run --rm app poetry run python scripts/verify_problem.py 2009A --score     --solutions tests/fixtures/2009A/good1.cpp tests/fixtures/2009A/good2.cpp tests/fixtures/2009A/bad.cpp     --helpers tests/fixtures/2009A
```

`--pool N` stands in for the real solution pool: it runs the current solve loop N times independently (at most
`--fixes` fix requests each). `--brute-model NAME` takes the brute force from another model in the config.
`--helpers DIR` uses ready `validator.cpp` / `generator.cpp` / `brute.cpp` from DIR instead of asking the model
(they still go through the same checks). `--score` runs the pool on the hidden tests afterwards to show whether
the verdict was right. Output goes to `runs/verify/<problem>-<date-time>/`.

## Stage 2 benchmark and invalid hidden tests

`scripts/benchmark_verify.py` measures what the verifier's "vouch" is worth (configurations A-D of the plan,
plus ablations `D-noval`, `D-nomax`, `B-brute`): one shared pool per problem (5 samples of the main model and
2 of the second), every sample scored on the hidden tests, then precision, coverage, false vouches, false
refusals, cost and a sweep of the group-share threshold. `--rescore` recomputes everything from the saved pools
without any model requests.

```sh
docker compose run --rm app poetry run python scripts/benchmark_verify.py --configs A B C D --out runs/stage2/dev20
```

**Some hidden tests are invalid.** The generated tests of open-r1/codeforces were checked against human
solutions but not against the statements' constraints. On the first 20 dev problems, 10 problems have hidden
tests that break them (for example sums of n up to 1.3 million where 2*10^5 is allowed). Correct solutions
time out on such tests, which looked like false vouches. Scoring now skips the tests listed in
`benchmark/invalid_tests.json`:

- `scripts/audit_hidden_tests.py RUN` runs each problem's agent-written validator over its hidden tests;
- `scripts/constraint_checks.py` has hand-written checks for the flagged problems, written from the
  statements, that confirm or refute those findings (the agent validator was wrong on 2030D), and `--write`
  updates `benchmark/invalid_tests.json`.

New problems need the same audit before their results count.

## Transcripts

Every conversation with a model is written next to its result: `transcript.json` beside each solution's
`main.cpp`, and `agents/<role>.transcript.json` for the validator, generator and brute force. A transcript holds
the system prompt and, for every turn, what was sent, the model's reasoning (when the provider returns it:
DeepSeek, Groq, OpenRouter, Ollama), the reply, why a follow-up was sent (for example `Test Case Failure`),
tokens, time and whether the reply came from the cache. Reasoning is stored in the cache too, so reruns keep it;
cache entries made before transcripts existed have none.

## Reply cache

Every model reply is saved in `cache/llm/` (git-ignored), keyed by provider, model, the whole conversation and a
tag. A rerun with the same prompts takes the replies from there and makes no API requests, so benchmarks can be
repeated with new thresholds or checks for free. Token counts are still reported as if the replies were new, so
cost figures stay comparable.

The tag separates requests that are identical on purpose: the solutions of a pool are `sample-1`, `sample-2`, ...,
and the helper agents use their role (`validator`, `generator`, `brute`). The single solution of configuration A
is `sample-1`, the same as the first pool solution, so the two share it.

To get fresh replies, delete `cache/llm/` or set `CODEWRITER_CACHE=off`; `CODEWRITER_CACHE=<folder>` moves the
cache. Changing a prompt file changes the conversation, so it bypasses old entries automatically.

## Configuration

The run is configured by your `codewriter.json`. Anything you leave out comes from the built-in defaults in
`config/settings.json`, and any key from there can be overridden in `codewriter.json`.

| Setting | Meaning |
|---|---|
| `model` or `models` | One model (an object) or several (a list of objects with the keys below) |
| `model.name` | Name used by `--model` and in the summary (default: the `model` value) |
| `model.provider` | `ollama`, `gemini`, `openai`, `mistral`, `deepseek`, `groq` or `openrouter` (required) |
| `model.model` | Model name, e.g. `qwen3:14b`, `gemini-3.8-flash`, `gpt-5`, `codestral-latest`, `deepseek-flash` (required) |
| `model.base_url` | Server URL (required for Ollama; optional for the others, which have built-in defaults) |
| `model.api_key` | API key (everything except Ollama). If omitted, read from `GEMINI_API_KEY`, `OPENAI_API_KEY`, `MISTRAL_API_KEY` or `DEEPSEEK_API_KEY` |
| `model.parameters` | Per-model overrides of `parameters` |
| `parameters.max_attempts` | Maximum number of attempts (default 10) |
| `parameters.num_ctx` | Ollama context size in tokens (default 12288). Ollama's own default is often 4096, which silently drops the start of longer conversations. Larger values use more RAM. |
| `parameters.think` | Enable the model's thinking mode (Ollama) |
| `limits.time_soft` | Soft time limit per test, in seconds (default 2) |
| `limits.time_hard` | Hard time limit per test, in seconds (default 10) |
| `limits.memory` | Memory limit in MB (default 256) |
| `environment.compiler`, `environment.flags` | Compiler and flags; also shown to the model in the system prompt |

The program checks the file at startup and stops with a clear message if a required setting is missing.

## Time and memory limits

Each test runs with three limits:

| Limit | What happens when it's exceeded |
|---|---|
| **Hard time limit** (`time_hard`) | The program is killed and the test fails with **Time Limit Exceeded**. |
| **Soft time limit** (`time_soft`) | The test still **passes**, with a warning. The final result and the multi-model summary say how many tests were over it. |
| **Memory limit** (`memory`) | The test fails with **Memory Limit Exceeded**. The stack may also grow up to this size, so deep recursion works. |

Times are wall-clock seconds. The model is told the soft time limit and the memory limit in the task, and on a
failure it gets the verdict (e.g. `Time Limit Exceeded`) so it knows to make the solution faster or smaller.

Set the defaults in `codewriter.json`:

```json
{ "models": [...], "limits": { "time_soft": 1, "time_hard": 5, "memory": 256 } }
```

A problem can set its own limits in `resources/<problem>/limits.json`, which override the config:

```json
{ "time_soft": 0.5, "time_hard": 2, "memory": 64 }
```

`time_soft` must not be greater than `time_hard`.

**Memory limits are only enforced on Linux, so run in Docker.** On macOS the program isn't stopped when it uses
too much memory: its peak memory is checked after it finishes, and the stack stays at the system default (8 MB).
On Linux, memory reported as `≤ 17 MB` means "small": the system counts the starting Python process's memory
as a lower bound.

## Debugging a run

- `--debug` shows exactly what the model receives each round, including the error reports.
- `-v` adds debug logging.
- After a run, look at `main.cpp` and `tests_*/out/`, `tests_*/error/` in the problem folder.

## Running without Docker

Docker is recommended: the generated code often uses `<bits/stdc++.h>`, which is only available with GCC
(not with Apple's clang, which is what `g++` runs on macOS).

On Linux with Python 3.12, `g++` and [Poetry](https://python-poetry.org):

```sh
poetry install --no-root
cp codewriter.example.json codewriter.json   # then edit it
poetry run python src/main.py resources/factorial
```

On Arch Linux, `./install.sh` builds a package (via `PKGBUILD`) that installs a `code-writer` command;
`./uninstall.sh` removes it.

## Project structure

```
src/main.py                     # CLI entry point and the attempt loop
src/CodeWriter/core/
    solver.py                   # builds prompts, extracts code, runs validation
    client.py                   # LLM clients (Ollama, Gemini, OpenAI-compatible: OpenAI, Mistral, DeepSeek)
    compiler.py                 # compiles main.cpp with g++
    runner.py                   # runs the binary on a test with a time limit
    tester.py                   # compares output with expected output
src/CodeWriter/utils/           # config loading, prompt/history, logging, file helpers
codewriter.example.json         # example config; copy to codewriter.json
config/                         # settings.json (defaults), prompts/
resources/                      # problems and their tests
legacy/                         # earlier C++ prototype (not used)
```

## Safety

The app compiles and runs code written by an LLM. Run it in Docker rather than directly on your machine.
