# Agent workflow

How AI agents (and the people working with them) organise, check and merge work in this repository. It covers process only: how to build and test DuetScreen, its architecture and its rules for the code itself live in the project's own docs (below). Where this file and the harness's own defaults disagree, this file wins.

## Commands and places

| What | Here |
| --- | --- |
| Integration branch | `dev` |
| Check, after every change | `scripts/run_tests.py --skip-configure --compare-mode cli --filter '<regex>'`, the regex (CTest's) picking the tests the change touches; `pyright` too when `scripts/` changed |
| Full check, before a PR and before merging | `scripts/run_tests.py --compare-mode cli`, `pyright` and `scripts/manage_translations.py --show-keys`: what CI runs, except the macOS and screen builds, which only CI does |
| Worktrees | `.worktrees/` (ignored by git) |
| Agent rules | `AGENTS.md` (this file; `CLAUDE.md` imports it) |
| User docs | [README.md](README.md) and [docs/](docs) |
| Developer docs | [docs/devel/](docs/devel): [DEVELOPMENT.md](docs/devel/DEVELOPMENT.md) to build and test (an index of the pages), [CODE_RULES.md](docs/devel/CODE_RULES.md) for the code; [docs/XML_UI.md](docs/XML_UI.md) for the UI |
| Decisions log | [docs/devel/DECISIONS.md](docs/devel/DECISIONS.md) |
| Decisions waiting for the maintainer | [docs/devel/QUESTIONS.md](docs/devel/QUESTIONS.md) |
| Open bugs and limits | [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) |
| Manual testing | [docs/devel/MANUAL_TESTING.md](docs/devel/MANUAL_TESTING.md) |
| Invariants | [docs/devel/INVARIANTS.md](docs/devel/INVARIANTS.md) |

`run_tests.py` runs each test in a process of its own through CTest; running `DuetScreen.tests` directly runs them all in one process, where they leak state into each other. `--compare-mode cli` reviews changed screenshots in the terminal instead of a browser page.

## Environment

- Work inside the devcontainer (`.devcontainer/`), the same image CI uses.
- If you need a tool that isn't installed, ask for the container to be rebuilt, explaining why you need the new tool.
- Run the check after every change and the full check before opening a PR and before merging.

## Where things are written down

Each kind of knowledge has one home, and docs link rather than repeat each other:

- [README.md](README.md) and [docs/](docs): how to install, upgrade, configure and use DuetScreen. Everything an end user needs to know.
- [docs/devel/](docs/devel): how to build, test, package and try changes ([DEVELOPMENT.md](docs/devel/DEVELOPMENT.md)), and the rules for the code ([CODE_RULES.md](docs/devel/CODE_RULES.md)). How the UI is written is in [docs/XML_UI.md](docs/XML_UI.md), since people customising their screen need it too.
- `AGENTS.md`: agent-specific rules on top of the user and developer docs. It links to the other docs as needed.
- [docs/devel/DECISIONS.md](docs/devel/DECISIONS.md): the decisions log.
- [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) and [docs/devel/QUESTIONS.md](docs/devel/QUESTIONS.md), as in the table above.
- Invariants the core data structures always satisfy are listed in [docs/devel/INVARIANTS.md](docs/devel/INVARIANTS.md), and ideally checked by property tests.

When a change alters behaviour that a doc describes, update the doc in the same PR.

Never use mannered prose.

## How work is organised

- **Reuse before adding.** Before implementing a feature or fix, look for existing code that could be improved to do the job. Never add a second mechanism for something the code already does: if a new way is better, move every user of the old one onto it and delete the old one. When planning, say which existing pieces you reuse, which you upgrade and which callers move. Implementations must be robust and maintainable. Reused code should live in a sensible shared location; refactor if necessary.
- **Refactor first.** If a feature would benefit from refactoring existing code, do the refactoring in its own PR first, then add the feature on top of it.
- **Framework changes are proposed first.** Before changing a mechanism other code is built on (the XML UI engine and its widgets, the connection, the object model), describe the design to the maintainer and get their agreement.
- **Tests before implementation.** Assert the behaviour we want before implementing it.
- **Small PRs.** Keep each PR focused, with its tests. Split anything big into PRs that each make sense alone.
- **Branches** are named `<type>/<description>` from `dev`, the type one of the commit types in [DEVELOPMENT.md](docs/devel/DEVELOPMENT.md#commit-messages): `feat/…`, `fix/…`, `perf/…`, `refactor/…`, `docs/…`, `test/…`, `chore/…` (build, CI, scripts).
- **Worktrees.** One per branch, so several changes can go on side by side and `dev` stays clean. The folder is named after the branch's readable description, never a generated name, and lives in `.worktrees/` so the devcontainer sees it:

  ```sh
  git worktree add .worktrees/<description> -b <type>/<description> dev
  ```

  A new worktree's submodules are empty, and `lvgl` and `helix-xml` may have commits that exist only in the main checkout, so clone them from there. Pass the URLs with `-c` on the command: `git config` run inside a worktree writes the shared `.git/config` and would change the main checkout's submodule URLs.

  ```sh
  git -c protocol.file.allow=always \
      -c submodule.lvgl.url=/workspaces/DuetScreen/libraries/lvgl \
      -c submodule.libraries/tracy.url=/workspaces/DuetScreen/libraries/tracy \
      -c submodule.libraries/helix-xml.url=/workspaces/DuetScreen/libraries/helix-xml \
      submodule update --init
  ```

  Where the harness refuses `git -c`, remove each empty submodule folder and `git clone` it from the main checkout's copy instead, then check with `git submodule status` that each is at the commit the branch records. Say in a line what this step does: the clones show up as branches.

  Remove the worktree (`git worktree remove`) and delete the branch once merged.
- **Commits.** Commit as you go, each commit one change with its tests, and each passing the check. A commit whose message lists several changes holds too many. Plan the commits before making them, and check that each builds and passes on its own: when one file holds changes for several commits, build each commit's state and check that the last commit's tree is the finished work. Files restored from an archive keep their old modification times, so the build skips them: touch them. The subject follows the [commit message format](docs/devel/DEVELOPMENT.md#commit-messages) (`fix(ui): …`, `test(simulator): …`, `docs(readme): …`), which the release notes are made from; the body says why.
- **Share the working tree.** The maintainer, their editor and other sessions edit files and commit while you work, and the maintainer keeps stashes of their own. Never use `git stash` to set work aside: copy files to a scratch folder, or make a temporary commit on your own branch. Read a file again before editing it, check `git status` and `git diff` before committing, and stage files by name, never `git add -A`.
- **No attribution trailers.** Commit messages and merge messages carry no `Co-Authored-By` or other co-author or attribution line, and PR descriptions carry no "Generated with" line, whatever the agent harness's own commit guidance says. This rule overrides it.

## Subagents

- Give each separate piece of work its own worktree and its own subagent. Create the worktree yourself, as above, and point the subagent at it. Never use a harness option that creates worktrees itself (such as an agent tool's `isolation: "worktree"`): it generates names such as `worktree-agent-<id>`.
- A subagent knows only its brief. The brief names the worktree and branch, states the goal and what is already ruled out, and repeats the rules that apply to the work: no attribution trailers, scripts in strictly typed Python (below), reuse before adding, the check after every change.

## Merging

Once you are satisfied a branch has no issues:

1. Check its commit messages and reword any that has an attribution trailer.
2. Rebase onto `dev` and run the full check again on the result.
3. Merge with one merge commit (`git merge --no-ff`): one merge per branch, never a branch merged in parts. A single-commit branch may be fast-forwarded instead, its commit message then carrying the full description below.
4. Remove the worktree and delete the branch.

The merge commit's message is a full pull-request description:

- Subject: `Merge branch '<branch>': <what it brings>`.
- Why the change was needed (the bug or request behind it).
- What changed.
- Why this implementation was chosen over the alternatives.
- How it was tested (including anything tried by hand or on a real screen).
- What is left open: questions, limits, follow-ups.

A change going to GitHub also needs a PR there, with green CI and a maintainer's review, before it is merged.

## Questions to the maintainer

- When a decision is the maintainer's (a behaviour, a default, a name users will keep) and they are in the session, ask it as soon as it comes up, as a question of its own, with the options and the one you recommend (in Claude Code, the AskUserQuestion tool). Never leave it only inside a status report, where it gets lost: status reports report progress. If it is still open later, ask it again the same way rather than repeating it in prose.
- When working without them, record it in [docs/devel/QUESTIONS.md](docs/devel/QUESTIONS.md), numbered after the last one, with its context, the options and the answer you assume, and carry on with that assumption.
- Each answer, asked or recorded, states how difficult it is to implement and how fragile the finished implementation would be, so the maintainer can judge whether to change it later.
- If you are unsure of the answer, say so and carry on with the assumption that seems best.
- Answered questions move to the decisions log, [docs/devel/DECISIONS.md](docs/devel/DECISIONS.md).

## Testing

- Prefer asserting the behaviour that matters, not the implementation. Tests that check what the code does are generally more valuable than tests of how it does it.
- No fixed sleeps: wait for the expected state, and on timeout report the last state seen.
- Integration tests run against the real dependency (headless if need be) in isolated sessions with fresh configuration, so test files can run in parallel. Against a Duet, that is the simulated Duet ([Tests with the simulated Duet](docs/devel/TESTING.md#tests-with-the-simulated-duet)).
- Attach screenshots of any visual change to the PR, and review every changed reference image as [TESTING.md](docs/devel/TESTING.md#what-a-change-is-tested-with) says.
- A bug, or a review finding, is proven by a test that fails before it is fixed. A finding that turns out not to be genuine is answered with why, and nothing is changed for it.
- What automated tests can't judge (feel, flicker, the real screen and its touch panel, a real Duet, accessibility tools) goes in [docs/devel/MANUAL_TESTING.md](docs/devel/MANUAL_TESTING.md), ideally as a guided script that sets up each check, asks the person OK / problem / skip, cleans up on any exit and writes a report to attach to the PR.
- Generated docs media (screenshots, GIFs) is produced by a script, never by hand: after any visual change, regenerate it (`scripts/generate_gifs.py` for the showcase GIFs), look at what changed and commit it with the change. Docs pictures are filmed against the simulated Duet ([Showcase GIFs](docs/devel/TESTING.md#showcase-gifs)). The script should compare with a tolerance, so that a rerun changes a file only when the UI did.

## Rules

- **Test helpers** (`tests/src/test_utils/`) are imported only by tests and other test helpers, so they never reach shipped code.
- **Markdown is never hard-wrapped.** Each paragraph, list item and table cell is one line; only real structure (blank lines, list items, headings, code blocks) gets line breaks. Code comments keep their normal wrapping. Code that writes Markdown writes it unwrapped too.
- **Scripts are strictly typed Python, never shell scripts** (Makefile recipes and one-line hooks aren't scripts; compiled test helpers may stay in their own language): clean under `pyright` in strict mode ([pyrightconfig.json](pyrightconfig.json)), as CI checks.
