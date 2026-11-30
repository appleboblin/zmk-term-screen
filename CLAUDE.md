# zmk-term-screen

A fork of janpfischer/zmk-dongle-screen, reworked into a terminal-style dongle screen.

## Git workflow

- Never commit or push to `main` directly. Every change goes through a pull request.
- Put work on a branch named `term-screen/<plan item>`, for example `term-screen/4.1-side-learning`, push it and open a PR against **this fork's** `main`:
  `gh pr create --repo appleboblin/zmk-term-screen --base main`
  Not upstream (`janpfischer/zmk-dongle-screen`), which `gh` may pick by default because this repo is a fork.
- Merge with **Rebase and merge** so each commit in the branch is kept.
- Every commit must build: CMake must not list a file that the commit deletes, and so on.
- Squashing: ask the owner before squashing or rewriting a branch. The squash style isn't settled. So far, a `sim:` script change that only tests one feature was folded into that feature's commit.
- Never force-push `main`.
