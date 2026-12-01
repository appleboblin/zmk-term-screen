# zmk-term-screen

A fork of janpfischer/zmk-dongle-screen, reworked into a terminal-style dongle screen.

The spec and plan live in zmk-config, not here: `docs/term-screen/SPEC.md` and `docs/term-screen/PLAN.md` (clone at `~/github/zmk-config`). Follow PLAN's "Rules for agents". Firmware and the simulator build from zmk-config (`just build xiao_ble`, `just sim`, with `TERM_SCREEN_DIR` pointing at this checkout).

`README.md` is the user-facing guide (PLAN 6.3); update it with any change to options, keymap settings or wiring. Its screenshots in `docs/screens/` come from the simulator.

## Git workflow

- Never commit or push to `main`. Every change goes through a pull request.
- One PR per PLAN item (or per standalone fix). Work on a branch such as `term-screen/4.1-side-learning`.
- Open PRs against this fork, not upstream: `gh pr create --repo appleboblin/zmk-term-screen --base main`. This repo is a fork, so `gh` may pick `janpfischer/zmk-dongle-screen` by default.
- Every commit must build.
- Never run force pushes or history rewrites (`reset --hard`, `rebase`, `commit --amend`, `filter-*`), or commands that throw away uncommitted work (`clean -f`, `checkout -f`/`--`, `restore`). Print the exact command for the owner to run and say why it's needed.

## Commit and PR style

Write for someone who hasn't read SPEC.md or PLAN.md.

- PRs are squash-merged. The PR title and description become the commit message, and GitHub adds "(#N)" to the title, so the owner can merge on GitHub without editing anything.
- PR title: a short, plain summary of what changed, e.g. "Show held modifiers on the screen". Leave out section numbers, widget codes (W1–W6) and byte counts.
- PR description: a few short bullets, one per change, saying what changed and why in plain words. A PLAN item number or a firmware size can go in a bullet when it helps. No headings, no diff blocks: GitHub already shows the changes.
- Don't put a `Co-Authored-By` or "Generated with Claude Code" line in the PR description. GitHub copies the co-author line from the commits, so it would appear twice.
- Commits on the branch follow the same style: a short summary line, an optional bullet body, and a final `Co-Authored-By: Claude …` line.
- When Claude merges, it may write a better squash message with `gh pr merge --squash --subject … --body …`, for example after many commits. Use the same format and end the body with the `Co-Authored-By` line, because GitHub doesn't add it to a message passed this way.
