# zmk-term-screen

A fork of janpfischer/zmk-dongle-screen, reworked into a terminal-style dongle screen.

The spec and plan live in zmk-config, not here: `docs/term-screen/SPEC.md` and `docs/term-screen/PLAN.md` (clone at `~/github/zmk-config`). Follow PLAN's "Rules for agents". Firmware and the simulator build from zmk-config (`just build xiao_ble`, `just sim`, with `TERM_SCREEN_DIR` pointing at this checkout).

`README.md` is the user-facing guide (PLAN 6.3); update it with any change to options, keymap settings or wiring. Its screenshots in `docs/screens/` come from the simulator.

## Related repos

These repos are cloned next to this one under `~/github`:

- `~/github/zmk-config`: the owner's Corne config, where every firmware is built (`nix develop`, `just build <target>`) and where `config/west.yml` pins each firmware module. Its `docs/dual-mode/` and `docs/term-screen/` hold Corne notes and the term-screen PLAN and SPEC.
- `~/github/zmk-dual-mode`: the dongle/standalone switching module, with its own PLAN and SPEC. zmk-config builds it from a local checkout with `DUAL_MODE_DIR=~/github/zmk-dual-mode`.
- `~/github/nice-view-custom`: the nice!view screens on both halves. The GitHub repo is now `appleboblin/nice-view-art`.
- `~/github/term-screen-case`: the 3D-printed retro monitor case (OpenSCAD) for the XIAO dongle.
- `~/github/notes`: the owner's SilverBullet notes, with pages on this keyboard in `projects/keyboards/`.

## Git workflow

- Never commit or push to `main`. Every change goes through a pull request.
- One PR per PLAN item (or per standalone fix). Work on a branch such as `term-screen/4.1-side-learning`.
- Open PRs against this fork, not upstream: `gh pr create --repo appleboblin/zmk-term-screen --base main`. This repo is a fork, so `gh` may pick `janpfischer/zmk-dongle-screen` by default.
- Every commit must build. A commit that only changes Markdown files or `opencode.json` needs no build.
- Never run force pushes or history rewrites (`reset --hard`, `rebase`, `commit --amend`, `filter-*`), or commands that throw away uncommitted work (`clean -f`, `checkout -f`/`--`, `restore`). Print the exact command for the owner to run and say why it's needed.

## Commit and PR style

Write for someone who hasn't read SPEC.md or PLAN.md.

- PRs are squash-merged. The PR title and description become the commit message, and GitHub adds "(#N)" to the title, so the owner can merge on GitHub without editing anything.
- PR title: a short, plain summary of what changed, e.g. "Show held modifiers on the screen". Leave out section numbers, widget codes (W1–W6) and byte counts.
- PR description: a few short bullets, one per change, saying what changed and why in plain words. A PLAN item number or a firmware size can go in a bullet when it helps. No headings, no diff blocks: GitHub already shows the changes.
- Commits on the branch follow the same style: a short summary line and an optional bullet body, then the credit lines below.

## Reviews and merging

- A PR can be reviewed by a different model from the one that wrote it, in Claude Code or OpenCode. The reviewer posts its review as a PR comment (`gh pr comment <N> --body …`) ending with its `Reviewed-by:` line. Fixes the review asks for go in new commits on the same branch, each with the fixer's `Co-Authored-By:` line.
- Merge with a squash. The owner usually merges on GitHub without editing anything. A model that merges, when asked to, may write a better squash message with `gh pr merge <N> --squash --subject … --body …`, for example after many commits: same format as a PR description, ending with every `Co-Authored-By:` line from the branch's commits, because GitHub doesn't add them to a message passed this way.
- After a merge, move this module's pin in zmk-config's `config/west.yml` to the merge commit, in a separate PR there.

## Credit lines

Every model that worked on a PR signs it with its own credit line, using its own model name and the address of the tool running it:

| Tool        | Address                 |
| ----------- | ----------------------- |
| Claude Code | `noreply@anthropic.com` |
| OpenCode    | `noreply@opencode.ai`   |

Running in a tool that isn't listed? Ask the owner for its address and add a row here in the same PR.

| You…                                                                   | Your line, at the end of…                        |
| ---------------------------------------------------------------------- | ------------------------------------------------ |
| wrote or changed files in a commit, including fixes a review asked for | that commit: `Co-Authored-By: <model> <address>` |
| posted a comment on a PR: a review, a follow-up, a reply               | that comment: `Reviewed-by: <model> <address>`   |

e.g. `Co-Authored-By: DeepSeek V4.1 Flash 1017 <noreply@opencode.ai>`, `Reviewed-by: Claude Opus 5.5 <noreply@anthropic.com>`. When several models wrote a commit, it ends with one `Co-Authored-By:` line per model. A credit line belongs to the model it names: write and change only your own, and leave other models' lines and comments exactly as they wrote them.

`Reviewed-by:` is how the owner tells which model said what in a PR's conversation, so it lives on comments only. The PR description carries no credit lines at all: it becomes the squash commit's message and ends with its last bullet, and GitHub adds the commits' `Co-Authored-By:` lines when it squashes.

Credit lines are the only sign-off: no "Generated with Claude Code" line and no `Claude-Session:` line.
