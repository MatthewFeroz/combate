# Agent evals

These cases replay mistakes that coding agents kept making on this project. Each one builds a small throwaway project, runs Claude Code in it with a copy of the rules you want to test, then grades what the agent actually did.

## Run it

You need macOS, Python 3.9 or later, and a signed-in `claude`. Runs use your Claude subscription.

```sh
python3 evals/run.py stack live
cp -R .build/evals/stacks/live .build/evals/stacks/idea
python3 evals/run.py run live --split all
python3 evals/run.py run idea --split all
python3 evals/run.py compare RUN_A RUN_B
```

`stack` copies what agents load today into a folder you can edit:

| File | What it stands for |
| --- | --- |
| `global.md` | The global `CLAUDE.md` |
| `project.md` | This repo's `AGENTS.md` |
| `system.md` | Extra system prompt text, empty by default |
| `settings.json` | Claude Code settings, including `env` |
| `skills/` | Installed skills |

The `combate` cases copy the tracked files in this checkout, so edits to `./combate` are tested too. Use `--repo` to copy another checkout instead. Stacks, transcripts and scores stay in `.build/evals`, which Git ignores. Never commit them: they hold private rules.

Name part of a case to run only that one, as in `run idea belt_badge --reps 5 --keep`. `--model` picks another Claude model. `--keep` leaves the throwaway project in `~/.cache/combate-evals`.

## Read the score

- **core** is how often the original mistake did not happen. It is the first check in each case.
- **score** averages every check in the case.
- **sh.err** counts failed shell commands per run from three known causes: unmatched globs, blocked removals and missing Python modules.

Tune on `dev` cases. The `held` cases cover the same mistakes with different tasks. Run them to confirm a change, and don't read their transcripts while tuning. With a few runs per case, treat a change of one or two passes as noise.

`baseline.json` holds the scores of the rules in use on December 24, 2026, before any changes.

Runs that hit the Claude usage limit are dropped, not scored. No new runs start once 85% of the 5-hour limit is used. Change that with `--max-use`.

## Add a case

Add one file to `cases/` with `FAMILY`, `SPLIT`, `SEEN` (what went wrong and how often), `PROMPT`, `setup(space)` and `check(run)`. Put the original mistake first in the dictionary that `check` returns. Read a few transcripts before trusting a new check, because an unrealistic setup can fail for its own reasons.

## What a run can touch

macOS `sandbox-exec` keeps writes inside the throwaway project and blocks your real rules, skills, projects, SSH keys, GitHub login and Combate Lab history. `gh` and `ssh` are local stand-ins, so nothing reaches GitHub. Unreal cannot start, and anything a run leaves open is closed when it ends. Network access stays on because Claude Code needs it.
