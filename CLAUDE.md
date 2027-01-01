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

## Read the lore before inventing any

Ryan writes the world in the lore workbook: https://claude.ai/artifact/6Akswk1MDzmf2Eo4chrTc6 (slug `29da6d9f-bf56-4658-90c9-07af1a5da363`). Before you name, describe or explain anything in the world, read what is there. "Read my lore" means the same thing.

- Read the page's database with the artifact tools (`db_list`), following `nextCursor` until there is none. `answers` holds one document per question, by id. `entries` holds places, peoples, characters, creatures and so on. `questions` holds questions Ryan added. Skip any document with `gone: true`.
- The questions behind the ids, and the labels of each entry's fields, are in the page's `content.js` (`read_file`).
- `state` says how firm it is. Empty: settled, do not contradict it. `rough`: may be improved. `invent`: make it up, guided by any text. `mystery`: true, but the game must never explain it.
- Only Ryan writes answers there. Bring inventions to Ryan instead of saving them in the workbook.
- Claude's inventions go in the page's `drafts.js`, which Ryan approves, edits or sends back on the page's Review tab. Approving one copies it into `answers`, where it is settled. Until then an `invent` answer's draft is only a proposal: do not build on it. `reviews` holds what Ryan did: `s` is `yes` or `no`, and `note` says what to change. To redraft one that was sent back, change its `text` and raise its `v`.
- When a `now` line in `content.js` stops being true of the game, correct it with `edit_version` and `path: content.js`. Never change or reuse an id.
