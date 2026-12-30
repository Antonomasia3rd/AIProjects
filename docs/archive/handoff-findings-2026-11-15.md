# Handoff: findings and plan (November 15, 2026)

Written by the session that did the game-tile work, for whoever continues it.
The user asked for the roles to be split: this document finds and suggests,
the next executor builds. Nothing below is started unless it says so.

Read sections 1 and 2 before touching anything. Section 3 is the one piece of
requested work that is designed and not built. Sections 4 to 7 are findings
with suggested fixes. Section 8 lists everything else that is open.

## 1. Rules that apply here

From `AGENTS.md` and from the user in this session:

- One checkout, on `main`. No branches or worktrees. Other chats use the same
  folder: recheck the branch and the staged paths before every commit, stage
  only your own paths, and never stash, discard, move or commit another task's
  unfinished changes.
- Do not push. Six local commits are waiting on the user's decision (section 2).
- Do not commit the Luna-written Windhawk mods or
  `docs/luna-windhawk-review-2026-11-13.md` without the user's go-ahead.
- Do not modify `legacy/WindhawkMods/local@soft-lock-screen-native.wh.cpp`.
  The user deferred that rework ("do NOT modify soft-lock-screen for now").
- Installing a build, registering a package, account sign-ins, Startup,
  hardware and LogonUI tests each need the user's explicit go-ahead. The
  earlier "build and install" covered candidates 27.0.0.6 to 27.0.0.8 only.
- Preserve `analysis/`, ignored build folders, credentials and runtime
  settings (`DesktopStub\build\DesktopStub.ini`).
- The Windhawk UI runs elevated. An agent cannot click or type in it; the user
  pastes and compiles mods.
- The blank Genshin tile is closed. The user called it a Windows quirk and
  asked not to chase it. A resize or any republish repairs it.
- Commit subjects in this history end with `[ci-artifacts-only]`. Keep that
  unless the user says otherwise.
- Usage is tight. Wide or parallel agent workflows exhausted the user's limit
  three times in this project. Work inline, read large files in parts.

Environment facts that are not in the repository:

- `git` is not on PATH: `%LOCALAPPDATA%\GitHubDesktop\app-3.6.7\resources\app\git\cmd\git.exe`
  (the `app-x.y.z` folder changes with GitHub Desktop updates).
- `tools\ReviewValidation.ps1` needs PowerShell 7, also not on PATH:
  `%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\native\powershell\pwsh.exe`.
- Test convention: build a fixture, Defender-scan it (`Assert-ReviewScan`),
  then run it (`Invoke-ReviewProcess`). `tools\BuildContentIntegrationTests.cmd <Target>`
  writes to `build\content-integration`; `tools\BuildGameTileTests.cmd` writes
  `build\review-validation\GameTileLayoutAgentTests.exe`.
- The game, RSS-parity, date/time and Kuro host checks are compiled only into
  `ContentNewSourceHostTests`, not `ContentRuntimeTests`. Run both for any
  tile XML change. `ContentRuntimeTests` takes about 42 s against its own 45 s
  watchdog and exits 124 under load; rerun it alone before calling that a
  failure.
- Helper scripts from this session were copied to the ignored folder
  `build\handoff-tools\` (fixture runner, candidate scan and install, the
  notification-database reader, a saved 5,520-byte Genshin payload). The
  live-tile probe scripts are in `build\tile-payload-tests\`.

## 2. State

- `main` is ahead of `origin/main` by six commits plus this document:
  `40cfcad` (game capacity), `8e6abb3`, `7e50e6f` (wrong 5 KB fix), `bfab126`
  (its revert), `12965f1`, `fa83beb`. The code equals `40cfcad`.
- Not committed, and not this session's to commit: the Luna Windhawk work under
  `legacy/WindhawkMods/` (five deleted files, four modified, seven new mods and
  `LogonUITweaksResources/`), `docs/luna-windhawk-review-2026-11-13.md`,
  `docs/soft-lock-screen-native-path-audit.md`, and three stray object files in
  the repository root (`DIA2Dump.obj`, `PrintSymbol.obj`, `regs.obj`).
  November 22: the Windhawk work and review were committed with the user's
  go-ahead (`fc5bdbe`), and the audit note was folded into the review's
  soft-lock section.
- The machine runs DesktopStub 27.0.0.8 from `DesktopStub\build` (the `40cfcad`
  code). The registered package still says 27.0.0.5; the host rewrites the
  manifest version itself. Backups of earlier payloads are under `artifacts\`.
  November 30: local candidate 28.0.0.0 from `36edb94` replaced it (Discord
  Gateway fix); see `docs/discord-gateway-tile-2026-11-29.md`.

## 3. Requested, not built: a payload-limit option

Status, November 22: built, in the commit that adds `dependencies/tile_payload_limit.h`.
The tray group is titled "Older Windows limits" (finding T9). Differences from
the design below: after a row or size is removed, stage 3 is retried on the
original text, so text is cut no more than the kept rows need; a text is cut
only when that saves bytes; an empty `<text/>` counts as a blank line; removing
an element also removes its indentation. Not tried on Windows 10 1809.

### The request

"How about making this an option (make a new category called Compatibility or
something, or put it somewhere that makes sense) to prevent the tiles from
exceeding Windows' limit, with Disabled as the default." The user suspects
the limit is why the Desktop tile does not appear on their Windows 10 1809
machine.

### What is measured

Tile XML held by Windows on this machine (build 26200), November 15:

| Tile | Bytes |
| --- | --- |
| Desktop (primary, three image bindings, no text) | 706 |
| WuWa (error text) | 1,239 |
| Now Playing | 1,947 |
| Battery | 2,089 to 2,101 |
| Genshin, five rows | 5,520 |

Build 26200 draws all of them and accepts up to 25,599 bytes. Microsoft
documents 5 KB (WNS rejects above 5,000 bytes). What 1809 enforces is not
measured; nobody here has access to that machine.

So the option is worth having for the game tiles and for the sources in the
table below, but it cannot be what fixes the Desktop tile: 706 bytes is under
any limit. Section 4 has a better suspect. Tell the user this plainly.

Sources that can pass 5,000 bytes, from a read-only audit of the builders
(counted from string literals, not measured; game tiles excluded there):

| Source | Typical | When it passes 5,000 |
| --- | --- | --- |
| Game rows (measured) | 5,520 | Five rows on Large, three sizes in one notification |
| RSS, default layout | 4,090 | Non-Latin feeds: about 5,700 Cyrillic, 7,000 CJK |
| RSS, `TextPreset=Custom` | 5,150 | Plain English with 240-character summaries |
| Prayer times, Custom with `TextGapLines` 1 or 2 | 6,080 | Always (markup, not content) |
| Mail, `Preview=Snippet`, four or five messages | 3,540 | Non-Latin mail |
| Discord channel, `PreviewCharacters` raised | 2,370 | Above about 350 CJK or 1,050 ASCII characters |
| Legacy single-source Notes rows | 5,250 | Eleven illustrated rows |

Everything else (Clock, Calendar, Battery, Now Playing, wrapped text, image
tiles, Windows 8.1 presets) passes only with contrived content. Every builder
writes the full text into each size binding, so text is paid for two to four
times; `hint-maxLines` hides text but does not shorten the payload.

### Design

Setting. One new row in `TilePolicyFields` (`dependencies/tile_delivery_policy.h`):

    {L"Compatibility.PayloadLimit",L"Settings",L"LiveTilePayloadLimit",L"Disabled",
     L"Keep notifications within Windows' size limit",TilePolicyValueKind::Choice,0,0,L"Disabled|5KB"},

- Per tile: `[Tile.<id>] Compatibility.PayloadLimit`. Global and legacy
  profiles: `[Settings] LiveTilePayloadLimit`.
- `5KB` means 5,000 UTF-8 bytes of tile XML. The private transport header that
  `aip::tile_notification::Encode` adds is not part of what Windows stores.
- A Choice, not a Boolean, so a measured 1809 figure can become another value.
- Tray: a new group after Delivery in `AppendTileInstancePolicyMenu`
  (`dependencies/DesktopStub/ga_tile_instance_tray.inc`, the `appendGroup`
  calls near line 275): `appendGroup(L"Compatibility.",L"Compatibility");`.
  A new prefix stays clear of the `backend` rule on line 258, which hides
  unknown `Delivery.` keys unless the tile uses Registration.

Behaviour. `Disabled` must leave every byte of today's output unchanged, so no
builder is edited and no cache marker moves (`GameRows3` stays). With `5KB`,
`BuildLiveTileXml` (`dependencies/DesktopStub/ga_live_tile.inc:292`) passes the
finished XML, after `ApplyTextPresentationXml` and before `Encode`, through one
new pure function in a new portable header `dependencies/tile_payload_limit.h`:

    std::wstring FitTileXml(const std::wstring& xml, std::size_t limit,
        const std::vector<std::wstring>& decorativeImageUris, FitReport& report);

Each stage runs only while the XML is still over the limit, in this order
(cheapest loss first):

1. Remove `alt="..."` from every `<image>`.
2. Remove decoration: `<image>` elements whose `src` is in
   `decorativeImageUris`, and `<text>` elements whose content is only
   whitespace (the gap lines). The decorative URIs are the game row-gap
   images: keep the value `GameRowSpacingUri` returns on line 418 in a local
   vector instead of passing it straight through.
3. Shorten text. Find the largest cap N, not below 24 characters, such that
   cutting every `<text>` content longer than N to N-1 characters plus an
   ellipsis fits. Binary search between 24 and the longest node. Count an
   entity (`&amp;`, `&#x2026;`) as one character; never split an entity or a
   surrogate pair; trim trailing whitespace before the ellipsis.
4. Drop rows. Repeatedly remove the last `<group>` that is a direct child of
   the binding with the most bytes. Never remove a binding's only group.
5. Drop bindings. Remove the largest binding while more than one remains.
6. Still over: publish anyway and log a warning. Some payloads cannot shrink
   (an RSS item link of up to 2,048 characters goes into `arguments`).

Text shortening comes before row dropping so RSS keeps all its headlines and
loses summary text that `hint-maxLines` was hiding anyway. Game rows have
short text, so they fall through to stage 4, which matches what the reverted
game-only ladder did.

Logging. One line when anything was given up, naming the stages used and the
sizes before and after, and a `[!]` line for stage 6.

Byte counting. Reuse `XmlUtf8Bytes` from the reverted commit:
`git show 7e50e6f:dependencies/tile_notification_payload.h`.

Republishing. Toggling the option must republish. Per tile,
`TileDeliveryPolicyKey` already covers every policy value. For the global
setting add it beside `liveTileTemplateStyle=` in `BuildGenerationStateKey`
(`dependencies/DesktopStub/ga_generation.inc`, near line 1435).

### Steps

1. Add the header and a portable test `tools/TilePayloadLimitTests.cpp`.
   Register it where `TileNotificationPayloadTests` is registered:
   `tools/CMakeLists.txt`, `tools/BuildContentIntegrationTests.cmd`,
   `tools/TestContentIntegration.ps1`.
2. Add the policy row. For the `[Settings]` side, copy what `TileIconFont`
   does, since it is the newest Choice with a global key: the default in
   `ga_config_defaults.inc` (near line 105), the typed normaliser in
   `ga_command_line.inc` (line 818), and its test in
   `DesktopStub/tools/ResumeContractsHostTests.inc` (lines 25 and 26).
3. Wire `BuildLiveTileXml`. Read the value from the frame's policy when
   `g_renderContent->policy.included`, otherwise from `[Settings]`.
4. Add the tray group and check `DesktopStub/tools/TileInstanceTrayHostTests.inc`.
5. Host tests in `DesktopStub/tools/GameRssParityHostTests.inc`. The reverted
   commit's tests are a starting point: `git show 7e50e6f -- DesktopStub/tools/GameRssParityHostTests.inc`.
6. Document it: the category table in `docs/tile-instances-2026-10-20.md`
   (line 243) and `DesktopStub/README.md` (near line 419).

### Tests that must exist

- Under the limit: output is byte-identical to input and the report is empty.
- The saved 5,520-byte Genshin payload fits and stays well-formed.
- Each stage is reached in order by a payload built to need it.
- Entities, surrogate pairs and CRLF-indented XML (older builders) survive.
- The result is never larger than the input, and fitting twice changes nothing.
- An impossible limit returns the smallest result and reports failure.
- Host: with `settings.livetilepayloadlimit=5KB` the five-row game frame is
  at most 5,000 bytes; with `Disabled` the XML equals today's exactly.
- Parse every fitted sample with a real XML parser once (PowerShell `[xml]`).

Run `GameTileLayoutTests`, `TileNotificationPayloadTests`, `TileInstanceTests`,
`ContentRuntimeTests` and `ContentNewSourceHostTests` after a clean scan.

### Things to check while building

- Other producers. Search for `tile_notification::Encode(` and make sure no
  path (gallery, secondary tiles, the pending-XML file) bypasses
  `BuildLiveTileXml`.
- A new policy field changes every tile's policy key once, so expect one
  republish after the upgrade. Check whether that key also feeds the image
  cache; if it does, every image is regenerated once.
- `EnsureTileInstanceProfile` (`ga_tile_instance_runtime.inc`, line 24) writes
  each missing policy key into `[Gallery.Tile.N]`, so the host will add
  `Compatibility.PayloadLimit=Disabled` to existing gallery sections.
- Do not bring back the compact encoding from `7e50e6f`. It changed default
  output (dropped `hint-align` and `hint-textStacking`) and is not needed.
- Unverified: whether Windows counts the submitted string or its own
  re-serialisation. 5,000 leaves 120 bytes of slack against 5,120.

### Done means

Default output is byte-identical and existing fixtures pass unchanged. With
`5KB`, every fixture payload is at most 5,000 bytes or is named in the log.
The fixtures above pass. Nothing is installed or pushed. One commit on `main`.

## 4. The Desktop tile on Windows 10 1809

Not verified; there is no access to that machine.

The Desktop tile's notification here is three bindings, each one background
image from the package (`ms-appx:///Assets/Live<Size>Tile.<hash>.png`,
`hint-overlay="0"`), 706 bytes in all. Payload size is ruled out.

The image files are the better suspect:

| File | Bytes | Pixels |
| --- | --- | --- |
| `LiveMediumTile.<hash>.png` | 63,244 | 150 x 150 |
| `LiveWideTile.<hash>.png` | 134,537 | 310 x 150 |
| `LiveLargeTile.<hash>.png` | 220,978 | 310 x 310 |

Microsoft's tile documentation limits a tile image to 200 KB and 1024 x 1024
pixels. This is from memory; confirm the wording before relying on it. The
Large image is over that, nothing in the code enforces either number (a search
for 200 KB or 1024 handling finds none), and a photographic wallpaper saved as
PNG at 125% or 150% scale would be far over. Build 26200 draws the 221 KB
image, so newer Windows is lenient where 1809 may not be.

A test the user can run on the 1809 machine, in order of cost:

1. Set a solid-colour wallpaper (the PNGs become a few kilobytes). If the
   Desktop tile appears, the image limit is the cause.
2. Otherwise send the DesktopStub log from that machine and the sizes of the
   `Live*Tile.*.png` files in its `Assets` folder.

If the test confirms it, a second Compatibility option is the natural fix:
keep each live image at or below 200 KB (re-encode as JPEG, or reduce colours
or size until it fits). Do not build that before the test.

## 5. Tray menu

The user reports that the tray menu confuses people. These findings are read
from the menu construction code (`ga_tray_menu.inc`, `ga_tile_instance_tray.inc`),
not from watching anyone use it.

A tile's submenu today, in order: pin or unpin, Refresh this tile now, alerts
or reminders for some types, Tile name, Source settings, Appearance, Text
size, wrapping and layout, then the policy groups (Delivery and exit behavior,
Image cache, Generated assets and scales, Text on tile sizes, Image fitting,
decode and capture), Click action, Remove.

| # | Finding | Suggestion |
| --- | --- | --- |
| T1 | Everyday actions and engine settings sit at one level. About a dozen entries, no separators, five or six of them policy groups most people never need. | Keep Pin, Refresh, Name, Source settings, Appearance, Text, Click action, Remove. Put every policy group under one Advanced submenu. `AppendTileInstanceDetails` line 656 is the one place. |
| T2 | One setting, two scopes, two vocabularies. Root "Windows tile delivery" says Mode: Auto, Live Tile updates, Static tile updates, and Windows 10 template: Adaptive, Windows 8.1 preset catalog. Each tile's "Delivery and exit behavior" says Tile delivery: Auto, LiveTile, Registration, and Native notification template: Adaptive, Windows81Preset. Nothing says which wins. | Verify precedence first. Per-tile values live in each tile's policy, so the root switch probably only seeds new tiles, as the icon-font entry admits in its label ("legacy and newly added tiles"). Then label the root entries as defaults or remove them, and use one vocabulary. |
| T3 | Choices are shown as raw INI values (`choices.emplace_back(choice,choice)` in `AppendTileInstancePolicyMenu`): `Registration`, `Windows81Preset`, `OnChange`, `TranscodedImageCache`, `DesktopWallpaperCOM`. | Give `TilePolicyField` a display label per choice. |
| T4 | Developer wording: "Registration backend", "Isolate COM registration in a helper", "Windows manifest compatibility target", "Generated assets and scales", "Text delivery". Units and ranges are packed into labels. | Reword for what the user gets, not the mechanism. |
| T5 | Three text entries: "Text size, wrapping and layout", its last item "Text delivery", and the separate group "Text on tile sizes". | Move the per-size switches into the text submenu. |
| T6 | Depth. Advanced, Profile package setup, Manifest and its six submenus is five levels. Numbers are edited one menu item at a time. | A `Settings...` window already exists (`ga_settings_window.inc`). Inventory what it covers, move per-tile editing there, and leave the tray for actions and a few switches. Largest change; needs the user's steer first. |
| T7 | A tile's entry shows only its name: no type, pinned state or error mark. An error is a greyed line inside the submenu. Later tiles are behind "Previous tiles..." and "Next tiles...". | Mark state in the label. |
| T8 | Status lines posed as commands: "Main tile (cannot remove)", "Pin status requires the registered app". | Show them as plain disabled status text, or omit. |
| T9 | "Compatibility" already means two other things: "Compatibility modes" under quick layouts and "Windows compatibility" under the manifest. | Title the new per-tile group from section 3 by what it does, for example "Older Windows limits". The INI key can stay `Compatibility.PayloadLimit`. |

A trap for whoever rewords: user overrides of menu text are keyed by a hash
of the default submenu title (`MenuTitleKey` in `ga_menu_wording.inc`) or by
command ID, so changing a default title orphans a user's override of it.
`DesktopStub/tools/TileInstanceTrayHostTests.inc` asserts menu contents.

Suggested order: T3 and T2 (wording), T1 and T5 (regrouping), then T6 as its
own piece of work once the user has decided.

## 6. Tile design consistency

From the builder audit (`build\handoff-tools\tile-builder-audit.json`) and the
game layout code. Only the game rows were checked on a real Start menu.

| Tile | Medium | Wide | Large | Small |
| --- | --- | --- | --- | --- |
| Games | 2 rows | 3 | 5 | no |
| Notes rows, legacy path | 3 | 3 | 5 | no |
| RSS, default | 1 headline | 2 | 3 | no |
| RSS, Custom | 3 titles | 3 | 5 with summaries | no |
| Mail | 1 message | 1 | up to 5, last frame only | no |
| Discord channel | 1 row | 1 | 3 | no |
| Discord profile | 3 rows | 3 | 6 | no |
| Prayer times | header | header | header and 5 to 6 timetable rows | no |
| Calendar | next event | next event or agenda | 3 events | yes |
| Clock | time | time | time | no |
| Battery | 4 fields | more | more | yes |

| # | Finding |
| --- | --- |
| C1 | Capacity follows no stated rule. Wide shows three game rows but one mail message and one Discord row; Large shows five game rows and three RSS headlines. Decide a rule or record why each differs. |
| C2 | Only Battery and Calendar publish a Small binding. Clock is the obvious gap. |
| C3 | The same game data has two looks. Through the legacy single-source path it is drawn by `AppendDetailRowsBinding` (3, 3, 5 rows) instead of `AppendGameTileBinding` (2, 3, 5), and gets none of the game layout work. |
| C4 | Spacing is done three ways: gap images (games), blank `<text> </text>` lines (`TextGapLines`), or nothing. `TextRowSpacing` exists only for game types. |
| C5 | Text bounds differ: RSS 180 and 240 characters, Mail 256 and 512, Discord 128 plus `PreviewCharacters`; Now Playing, Calendar, wrapped and custom text only at 4,096. Long text is written whole into every size. |
| C6 | XML style differs: older builders indent with CRLF, newer ones write one line, and some always write `hint-textStacking` and `hint-align` at Windows' defaults. Invisible on screen, but it costs bytes. |
| C7 | Custom text presentation is applied by a post-pass for some sources and inside the builder for others. The split is a long exclusion list in `BuildLiveTileXml` (line 452) that a new source must be added to by hand. |
| C8 | Genshin, HSR and ZZZ rows have artwork; WuWa has none, waiting on the user's choice of image source. |
| C9 | Prayer times with Custom text and gap lines is about 6,080 bytes whatever the content, the heaviest markup of any source. |

Suggested approach: one page in `docs/` that states rows per size, the type
ramp, spacing and text bounds, then bring sources into line one at a time,
each with its fixture. C1 and C2 need the user's decision.

## 7. Repository rules

| # | Gap | Suggestion |
| --- | --- | --- |
| R1 | `AGENTS.md` has the coordination rules but nothing an agent needs to work: where git and PowerShell 7 are, how fixtures are built, scanned and run, which fixture holds the game checks. That missing note caused a false validation claim on November 12. | Move the environment facts from section 1 into `AGENTS.md` or a linked `docs/agent-environment.md`. |
| R2 | `[ci-artifacts-only]` is not explained. In `.github/workflows/build-windows.yml` it stops a push to `main` from publishing a stable release and keeps the build as artifacts. | Say so in `AGENTS.md`, and say when a commit may omit it. |
| R3 | Nothing says when to push. Agents commit locally and wait. | State it, for example: never push without the user's word. |
| R4 | "Do not publish local artifacts" sits beside three recorded local installs. | Say a local candidate is for this machine only, and how its version number is chosen. |
| R5 | `DIA2Dump.obj`, `PrintSymbol.obj` and `regs.obj` in the root are untracked and not ignored. | Ask their owner, then delete or ignore them. |
| R6 | Another agent's unfinished work sits in the tree with no owner note (section 2). | A short note or a commit from its owner. |
| R7 | No rule separates measured from inferred. This session shipped a fix for a documented limit this machine does not have. | A tile behaviour claim needs a probe on a live tile (method in `build\tile-payload-tests\`) or the word "inferred". |
| R8 | Authorizations and holds (installs, computer use, the soft-lock deferral) live in separate chats. | A short "Current authorizations and holds" list in `AGENTS.md` that the user edits. |

## 8. Everything else that is open

Waiting on the user:

- Push the local commits. The history includes the wrong commit and its revert.
- Commit the reviewed Luna mods and the review note.
- Open the elevated Windhawk UI, then paste and compile
  `local@explorerpatcher-tablet-mode-toggle.wh.cpp` (0.4.0) and
  `local@window-band-preference.wh.cpp` (0.2.0). After that the checks can be
  run from outside Windhawk.
- WuWa: sign in to Kuro again (every refresh fails at OAuth, code -3), and
  choose where WuWa row icons come from.
- Whether RSS tiles should admit more headlines.
- The soft-lock rework. Deferred. The user wants the current behaviour and
  rules discarded and the mod made to behave like the soft lock Windows itself
  uses for modern standby and slideshow when "require password on wakeup" is
  Never.
- Mount the VHDX images so offsets for other Windows builds can be checked.

Open in `docs/luna-windhawk-review-2026-11-13.md`: L2 (Battery override
allow-list), L3, L4, E1 to E3, T6 to T8, S3 to S5. No Windhawk mod has been
installed or exercised.

Not verified in the DesktopStub work: the WuWa row shape on a live tile, and
anything at all on Windows 10 1809.

Left on the machine: `build\tile-payload-tests\`, `build\handoff-tools\`, and
three backups under `artifacts\`.
