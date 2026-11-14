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
`ContentNewSourceHostTests`, which was not run for this change, so the edited
host tests went unexercised until the payload fix below.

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

## Payload limit (November 15)

The first look at the live Start menu, late on November 14, showed the Genshin
tile empty: its name and corner logo, and no rows. The update had reported
success. Windows had stored the notification, and at 5,520 UTF-8 bytes it was
over the platform's tile payload limit (about 5 KB; WNS documents 5000 bytes).
Start answers an oversized local notification by drawing nothing.

The limit covers the whole notification, so the Medium, Wide and Large
bindings count together: 2 + 3 + 5 illustrated rows at about 450 bytes each.
27.0.0.5 sent six rows, about 3.4 KB, and was unaffected. 27.0.0.6 therefore
turned "fewer rows" into "no rows" on any HoYo tile with five resources.

The fix has two parts.

- **Compact encoding.** Game bindings no longer restate Windows' defaults.
  `hint-textStacking="top"` is left out wherever it was implied. Under the
  Default preset `hint-align` is left out too: Default's alignment is never a
  user choice, so the text follows the reading direction like any unstyled
  tile text. Custom and RssHeadlines still write the alignment they name. The
  reported payload drops from 5,520 to 4,848 bytes with nothing removed.
- **A budget.** `BuildLiveTileXml` measures the finished XML against
  `PlatformXmlUtf8Bytes` (5000). A game notification that is over is rebuilt
  one `GameBindingTrim` step at a time: the artwork's alternate text (it
  repeats the title), then the row-gap images, then resources, largest size
  first, down to one per size. The log says what was given up. Any other
  oversized payload is still published, but now with a warning in the log
  instead of a plain success line.

Cache markers moved from `GameRows3` to `GameRows4`.

Rebuilt and run after clean Defender scans: `GameTileLayoutTests` (78 checks),
`TileNotificationPayloadTests` (965), `ContentNewSourceHostTests` (2604, the
fixture that holds the game host checks) and `ContentRuntimeTests` (24420).
The real builder reports 4,841 bytes for a full illustrated Genshin
notification with nothing trimmed, 4,846 for the same tile with a long
"refresh delayed" header after giving up alternate text and gaps, and 3,919
for six 120-character rows after capping. `ContentRuntimeTests` takes about
42 seconds here against its own 45-second watchdog and timed out in two of
four runs under load; the group that costs the time is the Discord advanced
profile, not this change.

### Other sources

A read-only audit of the remaining builders, counted from string literals and
not measured, puts the same limit within reach of ordinary content elsewhere:
RSS under the Default preset with non-Latin feeds (about 5.7 KB for Cyrillic,
7 KB for CJK), RSS under Custom (about 5.2 KB in English), Prayer under Custom
with gap lines and the timetable (about 6.1 KB regardless of content), Mail
with snippets, Discord with a raised preview length, and the legacy
single-source Notes path through `AppendDetailRowsBinding`. None of these is
trimmed yet. They get the log warning only.
