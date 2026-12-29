import os from "node:os";
import { spawn } from "node:child_process";
import { db } from "./db.js";
import { isRetryableDbError } from "./dbRetry.js";
import { config } from "./config.js";
import { log } from "./logger.js";
import { APP_VERSION } from "./version.js";
import { BUILD_FINGERPRINT } from "./buildFingerprint.js";
import { getActiveSelfUpdateCommandId, hasActiveSelfUpdate, prepareSelfUpdate } from "./selfUpdate.js";

const wait = (ms: number, signal?: AbortSignal) =>
  new Promise<void>((resolve) => {
    if (signal?.aborted) {
      resolve();
      return;
    }
    const onAbort = () => {
      clearTimeout(timer);
      resolve();
    };
    const timer = setTimeout(() => {
      signal?.removeEventListener("abort", onAbort);
      resolve();
    }, ms);
    signal?.addEventListener("abort", onAbort, { once: true });
  });

function allowedUsers(): Set<string> {
  return new Set(
    config.COMPUTER_CONTROL_USER_IDS.split(",")
      .map((value) => value.trim())
      .filter(Boolean)
  );
}

export type ComputerCommandRow = {
  id: string;
  guild_id: string;
  requested_by: string;
  target_node_id: string;
  action: string;
  payload: Record<string, unknown>;
  reason: string;
};

type ActionResult = {
  summary: string;
  details?: Record<string, unknown>;
  deferredAction?: () => void;
  cleanupAction?: () => Promise<void>;
  completeOnHandoff?: boolean;
};

function windowsBuildNumber(): number | null {
  if (process.platform !== "win32") return null;
  const parts = os.release().split(".");
  const build = Number(parts[2]);
  return Number.isFinite(build) ? build : null;
}

function runProcess(
  file: string,
  args: string[],
  timeoutMs = 20_000,
  signal?: AbortSignal
): Promise<{ stdout: string; stderr: string; code: number }> {
  return new Promise((resolve, reject) => {
    if (signal?.aborted) {
      reject(new Error(`${file} aborted before start`));
      return;
    }

    const child = spawn(file, args, {
      windowsHide: true,
      stdio: ["ignore", "pipe", "pipe"]
    });

    const maxOutputBytes = 1_048_576;
    let stdout = "";
    let stderr = "";
    let settled = false;

    const onAbort = () => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      child.kill();
      reject(new Error(`${file} aborted during shutdown`));
    };

    const cleanup = () => {
      clearTimeout(timer);
      signal?.removeEventListener("abort", onAbort);
    };

    const timer = setTimeout(() => {
      if (settled) return;
      settled = true;
      cleanup();
      child.kill();
      reject(new Error(`${file} timed out after ${timeoutMs} ms`));
    }, timeoutMs);

    signal?.addEventListener("abort", onAbort, { once: true });

    child.stdout.on("data", (chunk) => {
      if (stdout.length < maxOutputBytes) {
        stdout += String(chunk).slice(0, maxOutputBytes - stdout.length);
      }
    });
    child.stderr.on("data", (chunk) => {
      if (stderr.length < maxOutputBytes) {
        stderr += String(chunk).slice(0, maxOutputBytes - stderr.length);
      }
    });

    child.on("error", (error) => {
      if (settled) return;
      settled = true;
      cleanup();
      reject(error);
    });

    child.on("close", (code) => {
      if (settled) return;
      settled = true;
      cleanup();
      resolve({ stdout: stdout.trim(), stderr: stderr.trim(), code: code ?? -1 });
    });
  });
}

async function powershell(script: string, signal?: AbortSignal): Promise<string> {
  if (process.platform !== "win32") {
    throw new Error("This computer action is currently implemented for Windows only.");
  }

  const result = await runProcess(
    "powershell.exe",
    [
      "-NoLogo",
      "-NoProfile",
      "-NonInteractive",
      "-ExecutionPolicy",
      "Bypass",
      "-Command",
      script
    ],
    20_000,
    signal
  );

  if (result.code !== 0) {
    throw new Error(result.stderr || result.stdout || `PowerShell exited with ${result.code}`);
  }

  return result.stdout;
}

function scheduleWindowsSleep(
  onDone?: () => void,
  onBeforeSleep?: () => Promise<void>
): ReturnType<typeof setTimeout> {
  return setTimeout(() => {
    onDone?.();
    const script = String.raw`
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class NifibotPower {
    [DllImport("powrprof.dll", SetLastError=true)]
    public static extern bool SetSuspendState(bool hibernate, bool forceCritical, bool disableWakeEvent);
}
'@
if (-not [NifibotPower]::SetSuspendState($false, $false, $false)) {
    throw "SetSuspendState returned false. Win32=$([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
}
`;

    void (async () => {
      if (onBeforeSleep) {
        try {
          await onBeforeSleep();
        } catch (error) {
          log.warn({ err: error, node: config.NODE_ID }, "Pre-sleep cleanup hook failed; proceeding with sleep");
        }
      }
      await powershell(script);
    })().catch((error) => {
      log.error({ err: error, node: config.NODE_ID }, "Deferred sleep action failed");
    });
  }, 4_000);
}

async function lockWindows(signal?: AbortSignal): Promise<string> {
  if (process.platform !== "win32") {
    throw new Error("Lock is currently implemented for Windows only.");
  }

  const result = await runProcess("rundll32.exe", ["user32.dll,LockWorkStation"], 10_000, signal);
  if (result.code !== 0) {
    throw new Error(result.stderr || `LockWorkStation exited with ${result.code}`);
  }
  return "Windows workstation locked.";
}

const POWER_MODE_GUIDS: Record<string, { guid: string; label: string }> = {
  better_battery: {
    guid: "961cc777-2547-4f9d-8174-7d86181b8a7a",
    label: "Best power efficiency / Better battery"
  },
  balanced: {
    guid: "00000000-0000-0000-0000-000000000000",
    label: "Balanced"
  },
  best_performance: {
    guid: "ded574b5-45a0-4f42-8737-46345c09c238",
    label: "Best performance"
  }
};

async function setWindowsPowerMode(
  payload: Record<string, unknown>,
  signal?: AbortSignal
): Promise<ActionResult> {
  if (process.platform !== "win32") {
    throw new Error("Power-mode control is currently implemented for Windows only.");
  }

  const build = windowsBuildNumber();
  if (build !== null && build < 22000) {
    throw new Error(
      `Persistent AC/DC power-mode selection currently uses the Windows 11 power-mode API. This host is build ${build}. Sleep/lock/status still work; Win10 overlay compatibility can be added separately.`
    );
  }

  const key = String(payload.key ?? "");
  const value = String(payload.value ?? "");
  const appliesTo = String(payload.appliesTo ?? "").toUpperCase();

  if (key !== "power_mode") {
    throw new Error(`Unsupported settings key: ${key || "(missing)"}`);
  }

  if (!Object.hasOwn(POWER_MODE_GUIDS, value)) {
    throw new Error(`Unsupported power mode value: ${value || "(missing)"}`);
  }
  const mode = POWER_MODE_GUIDS[value];
  if (!["AC", "DC", "BOTH"].includes(appliesTo)) {
    throw new Error(`applies_to must be AC, DC, or BOTH (received ${appliesTo || "missing"}).`);
  }

  const ac = appliesTo === "AC" || appliesTo === "BOTH";
  const dc = appliesTo === "DC" || appliesTo === "BOTH";

  const script = String.raw`
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class NifibotPowerMode {
    [DllImport("powrprof.dll", EntryPoint="PowerSetUserConfiguredACPowerMode")]
    public static extern uint SetAC(ref Guid mode);
    [DllImport("powrprof.dll", EntryPoint="PowerSetUserConfiguredDCPowerMode")]
    public static extern uint SetDC(ref Guid mode);
}
'@
$mode = [Guid]'${mode.guid}'
$results = New-Object System.Collections.Generic.List[string]
${ac ? "$r=[NifibotPowerMode]::SetAC([ref]$mode); if($r -ne 0){throw \"PowerSetUserConfiguredACPowerMode failed: $r\"}; $results.Add('AC=OK')" : ""}
${dc ? "$r=[NifibotPowerMode]::SetDC([ref]$mode); if($r -ne 0){throw \"PowerSetUserConfiguredDCPowerMode failed: $r\"}; $results.Add('DC=OK')" : ""}
$results -join '; '
`;

  const output = await powershell(script, signal);

  return {
    summary: `Power mode set to ${mode.label} for ${appliesTo}.`,
    details: {
      key,
      value,
      label: mode.label,
      appliesTo,
      nativeResult: output
    }
  };
}

async function executeAction(
  command: ComputerCommandRow,
  onScheduleSleep: () => void,
  signal?: AbortSignal
): Promise<ActionResult> {
  if (command.action === "status") {
    return {
      summary: `Host ${os.hostname()} is online.`,
      details: {
        nodeId: config.NODE_ID,
        hostname: os.hostname(),
        platform: process.platform,
        release: os.release(),
        arch: os.arch(),
        node: process.version,
        pid: process.pid,
        osUptimeSeconds: Math.floor(os.uptime()),
        processUptimeSeconds: Math.floor(process.uptime()),
        totalMemoryMiB: Math.round(os.totalmem() / 1024 / 1024),
        freeMemoryMiB: Math.round(os.freemem() / 1024 / 1024)
      }
    };
  }

  if (command.action === "lock") {
    return { summary: await lockWindows(signal) };
  }

  if (command.action === "sleep") {
    if (process.platform !== "win32") {
      throw new Error("Sleep is currently implemented for Windows only.");
    }
    return {
      summary: "Sleep accepted. Windows will enter sleep in about 4 seconds.",
      details: { delaySeconds: 4 },
      deferredAction: onScheduleSleep
    };
  }

  if (command.action === "settings") {
    return setWindowsPowerMode(command.payload, signal);
  }

  throw new Error(`Unsupported computer action: ${command.action}`);
}

export class ComputerAgent {
  private stopping = false;
  private stopController = new AbortController();
  private loopPromise: Promise<void> | null = null;
  private sleepTimers = new Set<ReturnType<typeof setTimeout>>();
  private cancelHandles = new Set<() => void | Promise<void>>();
  private heartbeatInFlight = false;

  constructor(
    private readonly requestGracefulRestart: (reason: string) => void = () => {
      process.exit(0);
    },
    private readonly onBeforeSleep?: () => Promise<void>
  ) {}

  async start(): Promise<void> {
    if (!config.COMPUTER_CONTROL_ENABLED || this.loopPromise) return;

    this.stopping = false;
    this.stopController = new AbortController();
    await this.heartbeat();
    this.loopPromise = this.runLoop(Date.now());

    log.info(
      { node: config.NODE_ID, hostname: os.hostname() },
      "Computer control agent started"
    );
  }

  async stop(): Promise<void> {
    this.stopping = true;
    this.stopController.abort();
    for (const timer of this.sleepTimers) {
      clearTimeout(timer);
    }
    this.sleepTimers.clear();
    const cancels = [...this.cancelHandles];
    this.cancelHandles.clear();
    await Promise.allSettled(
      cancels.map(async (cancel) => {
        try {
          await cancel();
        } catch {
          // ignore cancel errors during shutdown
        }
      })
    );
    if (this.loopPromise) {
      await Promise.race([this.loopPromise, wait(config.COMPUTER_AGENT_POLL_MS + 500)]).catch(
        () => undefined
      );
      this.loopPromise = null;
    }
  }

  private async heartbeat(): Promise<void> {
    await db.query(
      `
      INSERT INTO computer_nodes (
        node_id, hostname, platform, os_release, arch, process_id,
        started_at, last_seen, current_version, metadata
      )
      VALUES ($1, $2, $3, $4, $5, $6, clock_timestamp(), clock_timestamp(), $7, $8::jsonb)
      ON CONFLICT (node_id) DO UPDATE
      SET hostname = EXCLUDED.hostname,
          platform = EXCLUDED.platform,
          os_release = EXCLUDED.os_release,
          arch = EXCLUDED.arch,
          process_id = EXCLUDED.process_id,
          started_at = CASE
            WHEN computer_nodes.process_id IS DISTINCT FROM EXCLUDED.process_id THEN clock_timestamp()
            ELSE computer_nodes.started_at
          END,
          last_seen = clock_timestamp(),
          current_version = EXCLUDED.current_version,
          metadata = EXCLUDED.metadata
      `,
      [
        config.NODE_ID,
        os.hostname(),
        process.platform,
        os.release(),
        os.arch(),
        process.pid,
        APP_VERSION,
        JSON.stringify({
          nodeVersion: process.version,
          processUptimeSeconds: Math.floor(process.uptime()),
          osUptimeSeconds: Math.floor(os.uptime()),
          totalMemoryMiB: Math.round(os.totalmem() / 1024 / 1024),
          freeMemoryMiB: Math.round(os.freemem() / 1024 / 1024),
          windowsBuild: windowsBuildNumber(),
          buildFingerprint: BUILD_FINGERPRINT.full,
          buildFingerprintShort: BUILD_FINGERPRINT.short,
          buildFingerprintFiles: BUILD_FINGERPRINT.files
        })
      ]
    );
  }

  private async claimNext(): Promise<ComputerCommandRow | null> {
    const skipSelfUpdate = hasActiveSelfUpdate();
    const result = await db.query<ComputerCommandRow>(
      `
      WITH candidate AS (
        SELECT id
        FROM computer_commands
        WHERE target_node_id = $1
          AND status = 'pending'
          AND expires_at > clock_timestamp()
          AND (NOT $2::boolean OR action <> 'self_update')
        ORDER BY requested_at, id
        FOR UPDATE SKIP LOCKED
        LIMIT 1
      )
      UPDATE computer_commands AS command
      SET status = 'claimed',
          claimed_by = $1,
          claimed_at = clock_timestamp()
      FROM candidate
      WHERE command.id = candidate.id
      RETURNING command.id, command.guild_id, command.requested_by,
                command.target_node_id, command.action, command.payload,
                command.reason
      `,
      [config.NODE_ID, skipSelfUpdate]
    );

    return result.rows[0] ?? null;
  }

  private async complete(
    command: ComputerCommandRow,
    status: "completed" | "failed",
    result: Record<string, unknown>
  ): Promise<boolean> {
    const maxAttempts = 3;
    const retryDelayMs = 500;
    let lastError: unknown;

    for (let attempt = 1; attempt <= maxAttempts; attempt += 1) {
      try {
        const updateResult = await db.query(
          `
          UPDATE computer_commands
          SET status = $2,
              completed_at = clock_timestamp(),
              result = $3::jsonb
          WHERE id = $1
            AND claimed_by = $4
            AND status = 'claimed'
          `,
          [command.id, status, JSON.stringify(result), config.NODE_ID]
        );
        return (updateResult.rowCount ?? 0) > 0;
      } catch (error) {
        lastError = error;
        if (!isRetryableDbError(error) || attempt >= maxAttempts) {
          throw error;
        }
        log.warn(
          { err: error, commandId: command.id, status, attempt, maxAttempts },
          "Transient DB error recording computer command completion; retrying"
        );
        await wait(retryDelayMs * attempt);
      }
    }

    throw lastError;
  }

  private async refreshClaimedCommand(commandId: string): Promise<void> {
    if (this.stopping || this.stopController.signal.aborted) return;
    try {
      await db.query(
        `
        UPDATE computer_commands
        SET claimed_at = clock_timestamp()
        WHERE id = $1
          AND claimed_by = $2
          AND status = 'claimed'
        `,
        [commandId, config.NODE_ID]
      );
    } catch (error) {
      if (!this.stopping && !this.stopController.signal.aborted) {
        log.warn(
          { err: error, commandId, node: config.NODE_ID },
          "Failed to refresh claimed_at lease for active computer command"
        );
      }
    }
  }

  private async releaseClaimed(commandId: string): Promise<void> {
    try {
      await db.query(
        `
        UPDATE computer_commands
        SET status = 'pending',
            claimed_by = NULL,
            claimed_at = NULL
        WHERE id = $1
          AND claimed_by = $2
          AND status = 'claimed'
        `,
        [commandId, config.NODE_ID]
      );
    } catch (error) {
      if (this.stopping || this.stopController.signal.aborted) {
        log.debug(
          { err: error, commandId, node: config.NODE_ID },
          "Ignoring DB error while releasing claimed command during shutdown"
        );
        return;
      }
      throw error;
    }
  }

  private async prepareUpdateAction(command: ComputerCommandRow): Promise<ActionResult> {
    const packageId = String(command.payload.packageId ?? "");
    if (!packageId) throw new Error("self_update payload is missing packageId.");

    const applyNotBeforeRaw = command.payload.applyNotBeforeMs;
    const applyNotBeforeMs =
      typeof applyNotBeforeRaw === "number" && Number.isFinite(applyNotBeforeRaw)
        ? applyNotBeforeRaw
        : null;
    const applyDelayRaw = command.payload.applyDelayMs;
    const applyDelayMs =
      typeof applyDelayRaw === "number" && Number.isFinite(applyDelayRaw)
        ? applyDelayRaw
        : null;

    const prepared = await prepareSelfUpdate(
      packageId,
      command.id,
      applyNotBeforeMs,
      (reason) => this.requestGracefulRestart(reason),
      applyDelayMs
    );

    const summary = `Update ${prepared.filename} staged and validated as v${prepared.version}. This node will restart automatically to apply it.`;
    const details = {
      packageId: prepared.packageId,
      filename: prepared.filename,
      version: prepared.version,
      sha256: prepared.sha256,
      applyNotBeforeMs,
      applyDelayMs
    };

    return {
      summary,
      details,
      completeOnHandoff: true,
      deferredAction: () => {
        if (this.stopping) {
          void prepared.cleanup();
          void this.releaseClaimed(command.id).catch(() => undefined);
          return;
        }
        let settled = false;
        let trackedCancel: (() => Promise<void>) | null = null;
        const rawCancel = prepared.apply({
          onSettled: () => {
            settled = true;
            if (trackedCancel) {
              this.cancelHandles.delete(trackedCancel);
            }
          },
          onHandoff: async () => {
            const recorded = await this.complete(command, "completed", {
              ok: true,
              summary,
              details,
              executedBy: config.NODE_ID,
              hostname: os.hostname()
            });
            if (!recorded) {
              log.warn(
                { commandId: command.id, action: command.action },
                "Self-update command was no longer in claimed state at handoff; aborting restart"
              );
            }
            return recorded;
          },
          onFailed: async (error) => {
            await this.complete(command, "failed", {
              ok: false,
              error: error.message,
              executedBy: config.NODE_ID,
              hostname: os.hostname()
            }).catch((completeError) => {
              log.error(
                { err: completeError, commandId: command.id },
                "Failed to record failed self-update handoff status"
              );
            });
          }
        });
        if (!settled) {
          trackedCancel = async () => {
            const wasPending = !settled;
            let cancelledBeforeHandoff = false;
            try {
              cancelledBeforeHandoff = rawCancel();
            } finally {
              if (trackedCancel) {
                this.cancelHandles.delete(trackedCancel);
              }
            }
            if (wasPending && cancelledBeforeHandoff) {
              await this.releaseClaimed(command.id).catch((releaseError) => {
                log.warn(
                  { err: releaseError, commandId: command.id },
                  "Failed to release cancelled staggered self-update command back to pending"
                );
              });
            }
          };
          this.cancelHandles.add(trackedCancel);
        }
      },
      cleanupAction: prepared.cleanup
    };
  }

  private async execute(command: ComputerCommandRow): Promise<void> {
    let result: ActionResult;
    try {
      const allowlist = allowedUsers();
      if (allowlist.size === 0 || !allowlist.has(command.requested_by)) {
        throw new Error(
          allowlist.size === 0
            ? "Rejected command: local COMPUTER_CONTROL_USER_IDS is empty."
            : `Rejected command: requester ${command.requested_by} is not in local COMPUTER_CONTROL_USER_IDS.`
        );
      }

      result =
        command.action === "self_update"
          ? await this.prepareUpdateAction(command)
          : await executeAction(
              command,
              () => {
                if (this.stopping) return;
                const timer = scheduleWindowsSleep(() => {
                  this.sleepTimers.delete(timer);
                }, this.onBeforeSleep);
                this.sleepTimers.add(timer);
              },
              this.stopController.signal
            );
    } catch (error) {
      const message = error instanceof Error ? error.message : String(error);
      await this.complete(command, "failed", {
        ok: false,
        error: message,
        executedBy: config.NODE_ID,
        hostname: os.hostname()
      }).catch((completeError) => {
        log.error(
          { err: completeError, commandId: command.id },
          "Failed to record failed computer command status"
        );
      });
      log.warn({ err: error, commandId: command.id }, "Computer command failed");
      return;
    }

    if (result.completeOnHandoff) {
      result.deferredAction?.();
      return;
    }

    let recorded = false;
    try {
      recorded = await this.complete(command, "completed", {
        ok: true,
        summary: result.summary,
        details: result.details ?? null,
        executedBy: config.NODE_ID,
        hostname: os.hostname()
      });
    } catch (error) {
      await result.cleanupAction?.();
      log.error(
        { err: error, commandId: command.id },
        "Computer command succeeded locally but completion reporting failed; aborted deferred action"
      );
      return;
    }

    if (!recorded) {
      await result.cleanupAction?.();
      log.warn(
        { commandId: command.id, action: command.action },
        "Computer command was no longer in claimed state; aborted deferred action"
      );
      return;
    }

    result.deferredAction?.();
  }

  private async runLoop(initialHeartbeatAt = 0): Promise<void> {
    let lastHeartbeat = initialHeartbeatAt;

    while (!this.stopping && !this.stopController.signal.aborted) {
      try {
        if (Date.now() - lastHeartbeat >= config.COMPUTER_AGENT_HEARTBEAT_MS) {
          await this.heartbeat();
          const activeUpdateId = getActiveSelfUpdateCommandId();
          if (activeUpdateId) {
            await this.refreshClaimedCommand(activeUpdateId);
          }
          lastHeartbeat = Date.now();
        }

        if (this.stopping || this.stopController.signal.aborted) break;

        await db.query(
          `
          UPDATE computer_commands
          SET status = 'expired', completed_at = clock_timestamp()
          WHERE target_node_id = $1
            AND (
              (status = 'pending' AND expires_at <= clock_timestamp())
              OR (
                status = 'claimed'
                AND (
                  expires_at <= clock_timestamp()
                  OR claimed_at <= clock_timestamp() - CASE
                    WHEN action = 'self_update' THEN interval '45 minutes'
                    ELSE interval '25 minutes'
                  END
                )
              )
            )
          `,
          [config.NODE_ID]
        );

        if (this.stopping || this.stopController.signal.aborted) break;

        const command = await this.claimNext();
        if (command) {
          const heartbeatTimer = setInterval(() => {
            if (this.stopping || this.stopController.signal.aborted || this.heartbeatInFlight) return;
            this.heartbeatInFlight = true;
            void this.heartbeat()
              .then(async () => {
                await this.refreshClaimedCommand(command.id);
                const activeUpdateId = getActiveSelfUpdateCommandId();
                if (activeUpdateId && activeUpdateId !== command.id) {
                  await this.refreshClaimedCommand(activeUpdateId);
                }
                lastHeartbeat = Date.now();
              })
              .catch((hbError) => {
                if (!this.stopping && !this.stopController.signal.aborted) {
                  log.warn({ err: hbError, node: config.NODE_ID }, "Periodic heartbeat during command execution failed");
                }
              })
              .finally(() => {
                this.heartbeatInFlight = false;
              });
          }, config.COMPUTER_AGENT_HEARTBEAT_MS);
          heartbeatTimer.unref();
          try {
            await this.execute(command);
          } finally {
            clearInterval(heartbeatTimer);
          }
          continue;
        }
      } catch (error) {
        if (!this.stopping && !this.stopController.signal.aborted) {
          log.warn({ err: error, node: config.NODE_ID }, "Computer agent poll failed");
        }
      }

      await wait(config.COMPUTER_AGENT_POLL_MS, this.stopController.signal);
    }
  }
}
