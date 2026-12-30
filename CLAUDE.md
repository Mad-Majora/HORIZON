# Working on HORIZON

## Keep the roadmap current

Ryan follows progress on the roadmap page: https://claude.ai/artifact/A5BLrZHCggHkufzWkTTdT3 (slug `497798c1-4e39-4829-9adb-c0c936a87246`).

Update it once per finished piece of work: when a change that a player would notice is merged, when a stage's test is passed, or when what is being built now changes. Skip it for fixes and refactors.

Everything that changes is in the page's `roadmap.json`. Read that file with the artifact tools, then change it with `edit_version` and `path: roadmap.json`, in one call. Do not rebuild the page. Change only what applies:

- `updated`: the time now, in UTC.
- `systems`: the row's `phone` and `unreal`, each one of `yes` (the player can use it), `part`, `doing`, `under` (runs in Unreal, but cannot be seen or used), `no`, `na`. Add a row for a new system. Keep `note` true.
- `stages`: move lines from `left` to `done`. `state` is one of `nearly`, `started`, `current`, `early`, `later`, `passed`. Set `passed` only when the stage's test has been met; where the test needs Ryan, only Ryan can say so.
- `now`, `next`, `you`: what is being built, what follows, and what waits for Ryan.
- `log`: add one line at the top with the date. The page shows the newest eight.
- `summary`: one or two sentences, only when the stage changes.

Write for a designer who has never used Unreal. No percentages and no ship dates.
