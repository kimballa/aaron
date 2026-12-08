---
name: refresh-skills
description: Refresh the user's installed local Codex or Claude Code plugins, verify their skill files, and discover new skills in the current chat. Use after adding or editing skills or when the user asks to refresh skills.
---

# Refresh skills

Refresh the user's installed local plugins from their source directories. This request authorizes refreshing those plugins; it does not authorize updating their Git repositories, changing unrelated plugins, or restarting the running client.

Follow the section for the client you are running in: **Codex instructions** or **Claude instructions**. Then follow **Make the skills usable now**.

## Codex instructions

1. Run `codex plugin marketplace list` and `codex plugin list --json`. Unless the user names a narrower scope, target installed, enabled plugins with local marketplace and plugin sources. Discover their identifiers and source paths from the current configuration. Inspect each target marketplace's catalog at `.agents/plugins/marketplace.json` and resolve local `source.path` relative to the marketplace root.
2. Confirm the target is installed and enabled with `codex plugin list --marketplace <marketplace> --json`. Report missing or disabled targets rather than silently installing or enabling them. If a marketplace is missing, locate the source and report the missing registration; do not substitute an unrelated plugin with the same name.
3. For each installed, enabled target, run `codex plugin add <plugin>@<marketplace> --json`. Re-adding a local plugin refreshes its installed cache even when its version is unchanged. Use the normal escalation mechanism if the sandbox prevents writing the Codex cache or configuration. Do not manually edit cached skill files, remove and reinstall plugins, or bump source versions just to refresh. `codex plugin marketplace upgrade` refreshes Git marketplace snapshots; it does not refresh these local sources.
4. Use `installedPath` from each successful result to verify that the source skill files and resources match the installed copies, including the set of `SKILL.md` paths. Report differences or errors; do not claim a successful refresh from the command's exit status alone. Continue independently refreshable targets if one fails.

## Claude instructions

Claude Code runs plugins from a snapshot copied into `~/.claude/plugins/cache/<marketplace>/<plugin>/<version>/`, so source edits are invisible until that snapshot is refreshed.

1. Run `claude plugin marketplace list` and `claude plugin list --json`. Unless the user names a narrower scope, target installed, enabled plugins whose marketplace has a local `directory` source. Resolve each plugin's source from the marketplace catalog at `.claude-plugin/marketplace.json`, relative to the marketplace root (`~/.claude/plugins/known_marketplaces.json` records each `installLocation`).
2. Report missing or disabled targets rather than silently installing or enabling them. Do not substitute an unrelated plugin with the same name.
3. Run `claude plugin marketplace update <marketplace>` to re-read the catalog, then `claude plugin update <plugin>@<marketplace>` for each target. Do not manually edit cached skill files or bump source versions just to refresh. Updating does not apply to the running session.
4. Use the `installPath` in `claude plugin list --json` to verify that the source `skills/` tree and resources match the installed copy, including the set of `SKILL.md` paths. If they still differ, report the differences; do not claim a successful refresh from the command's exit status alone, and do not remove and reinstall the plugin without asking. Continue independently refreshable targets if one fails.
5. Skills with `disable-model-invocation: true` are intentionally absent from the model's skill list. Count them as present when they exist in the installed copy.

## Make the skills usable now

Read the installed skills' frontmatter names and descriptions to discover additions and changes in this chat. Treat those entries as available candidates and read the appropriate `SKILL.md` before applying one. Load supporting references only when needed.

Refreshing disk files and reading their descriptions does not prove that the client's injected skill catalog or picker has reloaded. Use a supported live reload if one is available and verify its result. Otherwise report that the installed files are refreshed and the current chat has read their descriptions; advise restarting the client and starting a new chat to reload the automatic catalog. Do not restart the app or replace the user's chat yourself.

Finish with the refreshed plugin names, verified skill counts, and any remaining client reload step or failed target.
