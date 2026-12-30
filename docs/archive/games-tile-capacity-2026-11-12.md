# Game tiles: resource capacity and row shape

Follow-up to [the October 28 RSS presentation baseline](games-rss-layout-2026-10-28.md).
That change made Default Genshin, HSR, ZZZ and WuWa tiles reuse RSS's
typography **and** RSS's entry capacity (one/two/three on Medium/Wide/Large).
The typography was wanted; the capacity was not. A Large tile lost two of its
five resources and was left half empty, and Medium lost one of two.

## Capacity

Default keeps RSS's base title / captionSubtle value styles and line limits,
but every preset now admits the compact game capacity again:

| Size | Resource rows admitted |
| --- | --- |
| Medium | 2 |
| Wide | 3 |
| Large | 5 |

A game snapshot is a list of short label/value pairs, not headlines with
summaries, so RSS's headline budget does not describe it. The leading
freshness/status row is still counted separately. Each row remains its own
adaptive group, which Windows shows whole or not at all, and the bitmap path
still measures and prunes rows that do not fit. The number is therefore an
upper bound, not a promise: a title that wraps on Medium, or a status header
on Wide, can still cost the last row.

RSS itself is unchanged.

## Large row gap

Measured on the reporting machine's Start layout (Large tile 252 px at 100%
DPI, base 15 px titles), a two-line row with artwork has a 45 px pitch at the
default `TextRowSpacing=6`, and the fifth row ends within a few pixels of the
branding strip. `GameEffectiveRowSpacing` therefore narrows the Default gap to
at most 2 on a Large tile **only when more than four rows are admitted**. Four
rows or fewer, Medium, Wide and every Custom presentation keep the configured
value exactly; a smaller configured gap is never widened. Native XML and the
bitmap renderer use the same effective value.

## Row shape

WuWa's resource row was the outlier. HoYo rows put the count in the title and
the recovery state on the single line below (`Resin 200/200` / `Full`), while
WuWa used three lines (`Waveplates` / `240/240` / `Full`). WuWa now composes
`Waveplates 240/240` with `Full`, `Full in 1h 0m` or `Recovery unavailable`
below it. Secondary resources were already consistent across all four games
(label as title, value below) and are unchanged. `line1`/`line2` keep their
previous values for the non-row text path.

## Row artwork

Row icons are compiled-in bytes from
`dependencies/third_party/RealTimeNotesAssets` (genshin-real-time-notes 0.0.8,
MIT), looked up by topic. Nothing is downloaded at run time, and the WuWa
launcher API returns numbers only. That upstream set covers Genshin, HSR and
ZZZ, so WuWa rows have no artwork yet. Adding it needs a decision on where the
images come from; no placeholder or other game's art is substituted.

## Validation boundary

Native-content and generated-image cache markers advanced from `GameRows2` to
`GameRows3`. Rebuilt and run after a clean Defender scan: `GameTileLayoutTests`
(61 checks), `KuroNotesTests` (99), `NotesTileRowsTests` (42),
`MediaTileLayoutTests` (132) and the `ContentRuntimeTests` host fixture
(24420 checks). All transports and accounts were inert.

Correction (November 15): this section first said `ContentRuntimeTests`
covered the typed game routes, native XML, contents adapter and bitmap path.
It does not. Those host checks are compiled only into
`ContentNewSourceHostTests`, which was not run on November 12. It was built
and run on November 15 against this same code and passes: 2596 checks, 0
failures.

## Local candidate 27.0.0.6 (November 14)

Built from commit `40cfcad` in an isolated export of `DesktopStub` and
`dependencies`, so the three executables carry their canonical names and
version 27.0.0.6. They scanned clean with Defender and `--version` printed
`DesktopStub-v27 (27.0.0.6)`. The resident was asked to exit with `--exit`,
the previous 27.0.0.5 payload was backed up under
`artifacts/desktopstub-games-update-20261114-114524`, the three executables
were replaced, and the host was started again. Settings, assets and the
registered package (still `27.0.0.5`) were left alone. The INI was rewritten
once, by the resident itself while it shut down, at an unchanged size.

After the restart the first batch published all four pinned source tiles
(`frames=4 completed=4`), and the host generated `Assets/GameRows/v1/Gap-290x2.png`.
That asset exists only when a Large Default game tile admits more than four
rows, so the Genshin tile is on the new five-row path.

Still not done: nothing was looked at on the live Start menu, so whether the
fifth Large row actually clears the branding strip under Windows' own renderer
remains an estimate from one screenshot. The WuWa row shape could not be seen
either: every Kuro refresh since at least November 5 is rejected at OAuth
(code -3), which is an account sign-in problem unrelated to this change.

## The blank tile (November 14 and 15)

### What was seen

The first look at the live Start menu, late on November 14, showed the Genshin
tile empty: its name and corner logo, and no rows. The update had reported
success and Windows held the notification (5,520 bytes; Medium, Wide and Large
bindings; 17 images). The WuWa, Battery and Now Playing tiles were drawn.

### A wrong diagnosis, reverted

The empty tile was first blamed on Windows' documented 5 KB notification
limit. Commit `7e50e6f` (candidate 27.0.0.7) shortened the game XML to 4,848
bytes and added a 5000-byte budget that gave up alternate text, gap images and
then rows. After that install the tile was empty again, so the premise was
tested directly and it is false. `7e50e6f` is reverted; the code is again what
`40cfcad` shipped.

### What was measured

Marked test notifications were sent straight to the pinned tile from the
package context (`Invoke-CommandInDesktopPackage` running a small PowerShell
publisher) and read back from Start:

| Probe | Bytes | Images | Result |
| --- | --- | --- | --- |
| 27.0.0.5 shape, 1 + 2 + 3 rows | 2,953 | 9 | drawn |
| Large binding alone, five rows | 2,550 | 9 | drawn, all five rows clear the name strip |
| Same, padded with spaces | 4,848 | 9 | drawn |
| 27.0.0.7 payload, all three sizes | 4,850 | 17 | drawn |
| 27.0.0.6 payload, all three sizes | 5,516 | 17 | drawn |
| Same, padded | 9,000 | 17 | drawn |
| Clear, wait two seconds, then update | 4,853 | 17 | drawn |

Windows accepts a tile notification of up to 25,599 bytes on this build
(26200) and rejects 25,600 with "The size of the notification content is too
large" thrown by `Update`. An oversized payload is therefore a logged delivery
failure, not an empty tile, and nothing a game tile sends comes close.

The five-row Large layout is confirmed on the real renderer: with the 2 px gap
the fifth row ends well above the tile name.

### What made the rows appear

The user resized the tile (Large, Wide, Large) and Start drew the notification
it already held. Every notification sent afterwards was drawn normally,
including the app's own after a plain restart and after `AppxManifest.xml` was
rewritten (the host republishes every tile when the manifest fingerprint
changes).

### Still unexplained

Both empty episodes followed the first start after the executables were
swapped under an unchanged package registration. In both, the host rewrote the
manifest version, relaunched through the package entry, and sent the tile
exactly one notification; all of the account's resources were capped, so
nothing changed afterwards and no second notification came. A plain restart
sent two batches and was drawn. Clear-then-update and a manifest rewrite did
not reproduce it either. The cause on the Start side is not known.

Until it is, a tile that stays empty after an update of the executables is
repaired by anything that makes Start redraw it: resizing it, or any republish.

## Local candidates 27.0.0.7 and 27.0.0.8 (November 15)

27.0.0.7 was built from `7e50e6f` and installed at 03:32. 27.0.0.8 was built
from the revert `bfab126`, scanned clean with Defender, and installed at 13:07
the same way as 27.0.0.6: the resident was asked to exit, the three
executables were replaced, and the host was started again. Settings and the
registered 27.0.0.5 package were left alone. The earlier payloads are backed
up under `artifacts/desktopstub-games-update-20261115-033204` and
`artifacts/desktopstub-games-update-20261115-130710`. The active build folder
holds 27.0.0.8.

After the 27.0.0.8 start the Genshin tile was drawn with all five rows, from a
single startup notification and with no help. An executable swap alone
therefore does not empty the tile.

What the two empty episodes may share instead is that nobody was at the
machine. The 03:32 notification was published during modern standby (the
System log shows standby from 23:30 until 03:32:32, and the tile was published
at 03:32:07). For November 14 the log shows no standby at 11:45, and whether
the screen was locked is not recorded.

A lock alone is not it: with the screen locked, the tile was cleared and a
marked notification with images was sent two seconds later; after five minutes
locked and an unlock it was drawn. A notification that arrives during modern
standby and is not followed by another is the remaining suspect. That has not
been tested.

Closed on November 15 at the user's request: treated as a Start quirk and not
pursued further. What comes next is in
[the November 15 handoff](handoff-findings-2026-11-15.md).
