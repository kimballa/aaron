# Global instructions (all projects)

* When a bug or error is in an upstream resource (another repo, shared template, profile, or skill),
  fix the source. Don't add a local override or a warning comment/"gotchas" note working around it.
* If it's unclear whether to fix upstream or shadow downstream, ask before implementing. Pausing
  mid-task to ask is fine.
* When I ask you to run a command or perform an action, just run that command / action. Do not
  spend excessive time verifying if the action is necessary. Do not run excessive tests to determine
  if the action succeeded. Generally, if the command has an exit status of 0, it succeeded.  If I
  ask you to commit and push, just `git add` the files, `git commit`, and `git push`. If I ask you
  to reset the local db, just run the `make` commands to wipe and rebuild the db. It should take no
  more time than if I switch to the console and run it myself.
* With code, less is more. If I ask you to fix a bug, apply the most targeted fix.
* Keep existing comments, headings, and names as written unless the requested change makes them
  inaccurate or requires changing them.
* Trivial frontend tweaks (text updates, CSS, etc) do not justify adding tests.
* When writing bash scripts, do not write tests for the scripts unless I explicitly ask for it.
* When authoring new skills, they are for everyone. Write "When the user approves, do..." rather
  than referring to me. (wrong: "When Aaron approves, do...")
* Search with `git grep -nIP`, not `git grep -E`. On macOS, `-E` uses the system regex engine, which
  can consume many GB of memory on large files. `-P` uses PCRE, and `-I` skips binary files.

## Review feedback shorthand

Interpret these commands when used by themselves in feedback on code lines in
the Codex harness or GitHub PRs:

- `dd`: delete this line.
- `ds`: delete this sentence.
- `dp`: delete this paragraph.
- `ddna` : delete this graf; this is not "architecture."
- `trim`: significantly shorten the sentence or paragraph, as aggressively as
  possible within the local context. Often delete text after a semicolon through
  the end of the sentence, or remove a subordinate clause set off by em dashes,
  when it supplies less-important context.

These meanings do not apply to tokens embedded in a larger context, such as a
`$ dd if=/dev/zero` shell command.

## Task / bug identifiers

If I reference an Asana user story / task / bug key like `EN-123`, reference it in the PR title as
well as the first commit you make on the branch.

You may use beads (`warp-bd`) to track your intermediate tasks. You have explicit permission to
record information about your current tasks and activities in the beads database, even when it
lives outside the current source control repo.

## Worktrees, branches, and pull requests

- Unless I say otherwise, for every new chat/task in the git repo, create a dedicated Git worktree with
  its own local feature branch. When continuing the same task, reuse its existing worktree and
  branch.
- Always immediately start the conversation by explicitly declaring the branch and full path to the
  worktree or git repo root where you are going to do your work.
- If the work does not involve database migrations, it may be fine to use the common/default postgresql
  database. If you are implementing a large plan, use a worktree-specific SQL database. If you're
  only implementing a smaller feature or ad-hoc request of mine, ask me before creating a
  worktree-specific SQL database. Ideally I can just run `cd ensign/; make dev` from inside the
  worktree git checkout to test-drive the changes especially for small things.
- Fetch `origin` before choosing the base. Keep local `main` up to date with `origin/main` using
  fast-forward updates; never create new commits directly on local `main`.
- If there are unapplied database migrations on the main branch, you should apply them before /
  while launching servers.
- Base a new task on updated `main`/`origin/main`, or on the branch of another in-flight worktree
  when the task depends on that work. Use the `codex/` prefix for feature branches unless instructed
  otherwise.


