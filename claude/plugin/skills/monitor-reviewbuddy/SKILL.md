---
name: monitor-reviewbuddy
description: Fix and push PR feedback from ReviewBuddy MCP, then repeat on each new head until ReviewBuddy is clear and CI passes. Use when the user asks to address ReviewBuddy feedback or iterate until green.
---

# Monitor ReviewBuddy

Work through the findings for the user's PR. Use ReviewBuddy MCP for review feedback and GitHub for PR metadata and CI. If the user omits the PR, use the PR for the current branch when it is unambiguous.

## Claude Code

Invoke `/aaron:monitor-reviewbuddy <PR>`. Use the configured `reviewbuddy` MCP server. If the tools are deferred, search for them with ToolSearch.

- Call `mcp__reviewbuddy__add_pr` with the PR URL or `owner/repo#number` as `pr` before reading feedback. Continue if ReviewBuddy already tracks it. If registration fails, report the error.
- Call `mcp__reviewbuddy__latest_analysis` and `mcp__reviewbuddy__list_issues` with the same `pr`. Request `openOnly: true` and `sortByPriority: "asc"` for issues.
- Use `mcp__reviewbuddy__list_subagents` with `includeReports: true` when a specialist report or its run status matters.
- Call `mcp__reviewbuddy__respond_to_issue` with `pr`, `issueId`, and `message` to dispute a finding. While its status is `pending`, call `mcp__reviewbuddy__issue_response` with the same `pr` and the returned `response_id` as `responseId`, and repeat until it is `answered` or `failed`.
- Follow the shared loop below.

## Shared loop

1. Confirm the PR's remote head SHA and find its local branch or worktree. Poll the ReviewBuddy analysis and open issues until both `head_sha` and `last_reviewed_sha` match the remote head. For specialist reports, check `report_head_sha` too. If you cannot get current feedback, report what is blocking the review before acting on any findings.
2. Verify reported findings against the current source and any prior fixes. Address actionable findings, run the repository's required checks, and commit and push the fixes to the existing PR branch. If the same feedback remains valid after an earlier fix, keep it in scope.
3. Dispute a finding when it is wrong, out of scope for the PR, or costs more than it is worth. Send one short message with the evidence, such as the file and line or the existing test, then act on the reply and the returned issue. Do not dispute a finding just to avoid the work. ReviewBuddy answers two responses per issue. If you still disagree after that, the response fails, or the user filed the issue, leave it open and report it to the user.
4. Record the pushed head. Poll ReviewBuddy MCP for a fresh analysis and issue changes on that head. Allow the automatic follow-up to run or use ReviewBuddy's Sync for the PR if a refresh is needed. Check CI for the same head. Treat feedback on an older commit as historical evidence until the current review is ready.
5. Repeat when refreshed feedback is actionable or CI fails because of the change. Finish when ReviewBuddy has reviewed the current head, there is no outstanding actionable feedback other than disputes left for the user, and all configured CI checks for that head pass. If the repository has no configured CI, report that. Report the PR, final commit, fixes, disputed findings and their outcomes, and check results. If progress is blocked, state exactly what is pending or unavailable.

ReviewBuddy must be running to register the PR. If `add_pr` is unavailable, check that the configured MCP server supports it and is registered with `--allow-add-pr`. The same flag enables `respond_to_issue`. If that tool is missing, report disputed findings to the user instead. The loop updates the user's existing PR branch through Git.

## Codex translation

Invoke `$aaron:monitor-reviewbuddy <PR>`. Discover the configured ReviewBuddy MCP tools by server name. Use the same operations and arguments as in the Claude Code section. When tools are exposed through `functions.exec`, find them in `ALL_TOOLS` and call the corresponding `tools.mcp__reviewbuddy__*` methods.

Use GitHub tooling for the PR head and CI. Continue polling ReviewBuddy MCP after each push. If the server is unavailable in the current session, report that blocker explicitly.
