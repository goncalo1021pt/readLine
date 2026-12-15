# Contributing to readLine

Thanks for contributing! This project follows a strict but simple workflow so that `main` always
has a clean, linear, readable history where every commit is one reviewed change.

## TL;DR

1. Branch off the latest `main`.
2. Open a pull request into `main` — **never push to `main` directly**.
3. **Assign** the PR to someone (yourself, if you're doing the work).
4. **Label** it: at least one type label, plus a language label for each language you touched.
5. **Update** your branch with the latest `main` before merging (GitHub's **Update branch** button is fine).
6. Merge with **Squash and merge** only.

CI enforces the assignee, labels, title and up-to-date rules — a PR that breaks them gets a red
check and can't be merged.

## Local development

Everything goes through `make`. Run `make help` to see all targets.

```sh
make install        # fetch libft, and put the pinned clang-format and cppcheck in .venv
make                # build libftreadline.a and libft/libft.a
make fmt            # format the code
make lint           # formatting check and static analysis
make test           # unit tests
make test-asan      # the same tests under AddressSanitizer and UBSan
make test-valgrind  # the same tests under valgrind (needs valgrind installed)
make ci             # all of the above. Do this before pushing
```

CI runs `make ci` twice, with `CC=gcc` and with `CC=clang`. The tests need Linux.

### Testing with a terminal

`pty_open()` in `tests/support` makes a fake terminal: what the test writes to `pty.master` arrives
as if it had been typed on `pty.terminal`, and what the code prints there can be read back.

### Updating libft

[libft](https://github.com/goncalo1021pt/libft) is a submodule fixed at a released version. If
something is missing from it, add it there first, release a version, then move to it in its own
pull request:

```sh
git -C libft fetch --tags && git -C libft checkout v1.1.0
git add libft
```

## Branches

- `main` is protected. The only way code reaches it is through a pull request.
- Create a branch per change, named `<type>/<short-description>`, for example:
  `feature/user-login`, `fix/crash-on-empty-input`, `docs/setup-guide`, `ci/cache-deps`.
- Keep branches short-lived and focused on one thing.

## Keeping your branch up to date

Your branch must contain the latest `main` before it can merge, so CI has tested it against the
code it will actually land on. Any way of getting there is fine:

- **On GitHub:** press **Update branch** on the PR. It merges `main` into your branch.
- **Locally, merge:** `git fetch origin && git merge origin/main && git push`
- **Locally, rebase** (tidier branch history): `git fetch origin && git rebase origin/main`, then
  `git push --force-with-lease`. Use `--force-with-lease`, not `--force`: it refuses to overwrite
  the remote branch if someone else pushed to it since you last fetched.

Merge commits inside a PR branch don't reach `main`: PRs land with **Squash and merge** only, so
each PR becomes one commit and `main`'s history stays linear either way.

## Pull requests

Every PR must:

- **Target `main`.**
- **Have an assignee.** Always. The assignee is the person responsible for getting the PR merged
  (usually the author). Unassigned PRs fail the `pr-rules` check.
- **Be labelled correctly** (see below). PRs without a type label fail the `pr-rules` check.
- **Pass CI** (`make ci`).
- **Have a [Conventional Commits](https://www.conventionalcommits.org/) title** (checked by
  `pr-rules`) — see below.

### PR title format

The PR title becomes the single commit message on `main` after the squash, so it must follow
Conventional Commits:

```
<type>(<optional scope>): <short description in the imperative>
```

| Type | For |
|---|---|
| `feat` | a new feature |
| `fix` | a bug fix |
| `docs` | documentation only |
| `ci` | CI/CD and workflow changes |
| `build` | build system, Makefile, dependencies |
| `refactor` | code change that neither fixes a bug nor adds a feature |
| `perf` | performance improvement |
| `test` | adding or fixing tests |
| `style` | formatting, no code change |
| `chore` | maintenance that fits nothing above |
| `revert` | reverting a previous change |

Add `!` after the type/scope for breaking changes. Examples:

- `feat: add login rate limiting`
- `fix(api): return 400 on empty body`
- `ci: cache dependencies between runs`
- `feat(auth)!: drop support for API keys`

## Secrets

Secret scanning with push protection is enabled: a push containing something that looks like an
API key, token or password is rejected. Keep secrets in environment variables or GitHub Actions
secrets, never in the code. If a push is blocked by mistake, GitHub's error message explains how
to review it.

## Labels

### Type labels — at least one is required

| Label | Use when the PR… |
|---|---|
| `bug` | fixes something that was broken |
| `enhancement` | adds a new feature or improves an existing one |
| `documentation` | adds or changes documentation |
| `ci` | touches CI/CD, GitHub workflows, the Makefile, or build tooling |

A PR can have more than one (e.g. a feature that also updates the docs → `enhancement` +
`documentation`).

### Language labels — one for each language the PR changes

- `c`: the library and its tests (`srcs/`, `tests/`)

## Merging

- The only merge method enabled is **Squash and merge**. Your whole branch becomes a single commit
  on `main`, titled with the PR title.
- Before merging, check: branch up to date with `main`, CI green, assignee set, labels set.
- The branch is deleted automatically after merge.
