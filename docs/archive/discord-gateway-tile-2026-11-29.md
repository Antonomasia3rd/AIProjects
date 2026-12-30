# Discord tile: Gateway presence fixed, November 29-30

The Discord tile showed "Error / Gateway connection cancelled." every ~5 s.
That tile's advanced profile uses `transport_mode = "gateway"`: DesktopStub
logs into Discord's Gateway with the user's DPAPI-protected personal token.
Local RPC (`discord-ipc-0`, served here by arRPC) is not on that path.

## Causes (all in code)

1. HELLO never recognised (`14cfcd1`). Since `396a894` (June 5) DiscordRPC
   uses the shared `aip::FindJsonFieldValue`, which reads only the object it
   is given. `HandleMessage` looked up `heartbeat_interval` on the whole
   HELLO, where Discord nests it under `d`. The client waited for a HELLO it
   had received, never sent IDENTIFY, and the tile's 5,000 ms operation
   deadline turned that into "Gateway connection cancelled.". A pktmon
   capture of the tile's own connections showed HELLO arriving within 0.4 s
   and nothing sent for 4.5 s, then the close.
2. READY too large and too slow (`d193f0b`). One approved, read-only live login
   with the tile's profile measured READY at 10,016,398 bytes (9.55 MiB, the
   guild list 8.9 MiB) arriving 5,984 ms after the connect started (IDENTIFY
   at 1,206 ms). The 1 MiB inbound cap and the 5,000 ms per-update deadline
   would each have killed the login. The login now runs in
   `Transport::Prepare`, outside the update deadline, bounded by the Gateway's
   own timeouts and aborted only by Stop or Reload; the inbound cap is 64 MiB.
3. Login storms (`36edb94`). Every failure or dropped connection logged in
   again on the next refresh. `gateway_login_pacer.h` waits 15 s after a failed
   or short-lived login, doubling to 15 min, resets after a 10 min connection
   and stops after Discord's 4004 until the profile changes. Only attempts that
   sent IDENTIFY count. Auto mode no longer drops an open Gateway before IPC
   works.

## Checks

- DiscordServiceTests 165, DiscordAccountReaderTests 147 (including Discord's
  real HELLO bytes), ContentRuntimeTests 24,420.
- The real service with a deliberately invalid token (no account): before the
  fix "Gateway connection cancelled." at 5,347 ms; after it Discord's 4004 at
  1,419-1,652 ms. With a 1 s refresh for 12 s: one login, then "Gateway login
  is paused" on every refresh, two HTTPS connections in total.
- `ContentNewSourceHostTests` fails one check, "Calendar static generation
  stages synthetic launcher bytes with an injected deployment callback". It
  fails identically at `a6488c2` and at `bfab126`, the source of the 27.0.0.8
  build that was running; the November 15 notes record that code passing. So
  it depends on the machine and predates these changes. Not investigated.

## Local candidate 28.0.0.0 (November 30, 05:27)

Built from `36edb94` in an isolated export of `DesktopStub` and `dependencies`
with `DESKTOPSTUB_VERSION=28.0.0.0` (the CI beta line), scanned clean with
Defender; `--version` printed `DesktopStub-v28 (28.0.0.0)`. SHA-256:

- `DesktopStub.exe` 002FBB586913BA45CD5498420B35966DA2F7609D6A7954D6E5D6EC6FDADE8F59
- `DesktopStubLiveTileBroker.exe` BB947E2CE48A58A3EA24CC998845CD5DC2A405A516F1FB7353C6225C9EFDED81
- `DesktopStubTileLauncher.exe` 8C19B648484EBEDD8C0690E3CF9892F8A8E477CCD951ED530C3E6056DA819F8E

Installed with the user's go-ahead the same way as 27.0.0.6-27.0.0.8: the
resident was asked to `--exit`, the three executables were replaced, the INI
was unchanged across the swap, and the host was started again, this time
through Explorer so it runs at the user's normal integrity level. It rewrote
the manifest version to 28.0.0.0 and relaunched through the package entry; the
registered package still says 27.0.0.5. The 27.0.0.8 payload, INI and manifest
are backed up under `artifacts/desktopstub-discord-gateway-update-20261130-052742`.
The build also carries `7eef7cc` (the opt-in payload limit, off by default)
and `3cf2a46`, which had not been installed before.

Result: within seconds every Discord tile update read "Sending" with the
foreground window and CPU/RAM text, and one Gateway connection stayed open
(checked again two minutes later, no reconnects).

## Still open

- Auto mode's Gateway fallback still logs in inside the 5 s update deadline, so
  it cannot complete for an account with this READY (paced, not a storm).
- The writer never RESUMEs: every reconnect is a full IDENTIFY and READY.
- The account reader's own decoder rejects READY above 1 MiB, so Gateway reader
  tiles cannot use this account's READY.
- One-shot (`--generate` once) runs wait only the operation timeout plus 1 s
  for the Discord source; a Gateway login takes ~6 s here.
- arRPC's IPC reader expects the frame header and payload in one read;
  DesktopStub writes them separately. Untested; matters only for IPC mode.
