import crypto from "node:crypto";
import fs from "node:fs";
import fsp from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { performance } from "node:perf_hooks";
import { spawn } from "node:child_process";
import { config } from "./config.js";
import { db } from "./db.js";
import { log } from "./logger.js";
import { getAppVersion } from "./version.js";
import { resolveNpmInvocation } from "./runtime/npmRuntime.js";
import { validateVerboseArchiveListing } from "./runtime/archiveValidation.js";

const MAX_PROCESS_OUTPUT = 2 * 1024 * 1024;
const MAX_APPLY_DELAY_MS = 15 * 60_000;
let activeSelfUpdateCommandId: string | null = null;

export function hasActiveSelfUpdate(): boolean {
  return activeSelfUpdateCommandId !== null;
}

export function getActiveSelfUpdateCommandId(): string | null {
  return activeSelfUpdateCommandId;
}

function assertPathInsideStage(stageDir: string, candidate: string, label: string): void {
  const resolvedStage = path.resolve(stageDir);
  const resolvedTarget = path.resolve(resolvedStage, candidate);
  const rel = path.relative(resolvedStage, resolvedTarget);
  if (rel.startsWith("..") || path.isAbsolute(rel)) {
    throw new Error(`Staged tsconfig.json ${label} resolves outside stage directory: ${candidate}`);
  }
}

function stripJsonCommentsAndTrailingCommas(raw: string): string {
  const input = raw.startsWith("\uFEFF") ? raw.slice(1) : raw;
  let withoutComments = "";
  let inString = false;
  let escaped = false;
  for (let i = 0; i < input.length; i += 1) {
    const ch = input[i];
    const next = i + 1 < input.length ? input[i + 1] : "";
    if (inString) {
      withoutComments += ch;
      if (escaped) {
        escaped = false;
      } else if (ch === "\\") {
        escaped = true;
      } else if (ch === "\"") {
        inString = false;
      }
      continue;
    }
    if (ch === "\"") {
      inString = true;
      withoutComments += ch;
      continue;
    }
    if (ch === "/" && next === "/") {
      i += 2;
      while (i < input.length && input[i] !== "\n" && input[i] !== "\r") {
        i += 1;
      }
      if (i < input.length) {
        withoutComments += input[i];
      }
      continue;
    }
    if (ch === "/" && next === "*") {
      i += 2;
      while (i < input.length) {
        if (input[i] === "*" && i + 1 < input.length && input[i + 1] === "/") {
          i += 1;
          break;
        }
        i += 1;
      }
      continue;
    }
    withoutComments += ch;
  }

  let out = "";
  inString = false;
  escaped = false;
  for (let i = 0; i < withoutComments.length; i += 1) {
    const ch = withoutComments[i];
    if (inString) {
      out += ch;
      if (escaped) {
        escaped = false;
      } else if (ch === "\\") {
        escaped = true;
      } else if (ch === "\"") {
        inString = false;
      }
      continue;
    }
    if (ch === "\"") {
      inString = true;
      out += ch;
      continue;
    }
    if (ch === ",") {
      let j = i + 1;
      while (j < withoutComments.length && /\s/.test(withoutComments[j])) {
        j += 1;
      }
      if (j < withoutComments.length && (withoutComments[j] === "}" || withoutComments[j] === "]")) {
        continue;
      }
    }
    out += ch;
  }
  return out;
}

async function validateStagedTsconfig(stageDir: string): Promise<void> {
  const tsconfigPath = path.join(stageDir, "tsconfig.json");
  const raw = await fsp.readFile(tsconfigPath, "utf8");
  let parsed: unknown;
  try {
    parsed = JSON.parse(stripJsonCommentsAndTrailingCommas(raw));
  } catch (error) {
    throw new Error(
      `Staged tsconfig.json is not valid JSON: ${error instanceof Error ? error.message : String(error)}`
    );
  }
  if (!parsed || typeof parsed !== "object" || Array.isArray(parsed)) {
    throw new Error("Staged tsconfig.json must be a JSON object.");
  }
  const record = parsed as Record<string, unknown>;
  const checkExtendsEntry = (entry: unknown, label: string) => {
    if (typeof entry !== "string") {
      throw new Error(`Staged tsconfig.json ${label} must be a string.`);
    }
    if (entry.startsWith(".") || path.isAbsolute(entry)) {
      assertPathInsideStage(stageDir, entry, label);
    }
  };
  if (record.extends !== undefined) {
    if (typeof record.extends === "string") {
      checkExtendsEntry(record.extends, "extends");
    } else if (Array.isArray(record.extends)) {
      record.extends.forEach((entry, index) => checkExtendsEntry(entry, `extends[${index}]`));
    } else {
      throw new Error("Staged tsconfig.json extends must be a string or string array.");
    }
  }
  const compilerOptions = record.compilerOptions;
  if (compilerOptions && typeof compilerOptions === "object" && !Array.isArray(compilerOptions)) {
    const opts = compilerOptions as Record<string, unknown>;
    if (typeof opts.outDir === "string") {
      assertPathInsideStage(stageDir, opts.outDir, "compilerOptions.outDir");
    }
    if (typeof opts.outFile === "string") {
      assertPathInsideStage(stageDir, opts.outFile, "compilerOptions.outFile");
    }
    if (typeof opts.declarationDir === "string") {
      assertPathInsideStage(stageDir, opts.declarationDir, "compilerOptions.declarationDir");
    }
    if (typeof opts.tsBuildInfoFile === "string") {
      assertPathInsideStage(stageDir, opts.tsBuildInfoFile, "compilerOptions.tsBuildInfoFile");
    }
  }
}

type UpdatePackageRow = {
  id: string;
  filename: string;
  sha256: string;
  size_bytes: string;
  archive: Buffer;
  signature?: string | null;
};

export function normalizePublicKeyPem(raw: string): string {
  return raw.replace(/\\n/g, "\n").trim();
}

export const UPDATE_SIGNATURE_DOMAIN_PREFIX = "nifibot-update-v1:";

export function buildUpdateSignaturePayload(sha256: string): Buffer {
  const normalizedSha = sha256.trim().toLowerCase();
  if (!/^[0-9a-f]{64}$/.test(normalizedSha)) {
    throw new Error("Update package SHA-256 digest has invalid format.");
  }
  return Buffer.from(`${UPDATE_SIGNATURE_DOMAIN_PREFIX}${normalizedSha}`, "utf8");
}

export function verifyUpdateSignature(
  archive: Buffer,
  sha256: string,
  signatureBase64: string | null | undefined,
  publicKeyPem: string
): void {
  const sigText = (signatureBase64 ?? "").trim();
  if (!sigText) {
    throw new Error(
      "CLUSTER_UPDATE_PUBLIC_KEY_PEM is configured, but the update package is missing an Ed25519 signature."
    );
  }
  const signature = Buffer.from(sigText, "base64");
  if (signature.length !== 64) {
    throw new Error("Update package Ed25519 signature has invalid length.");
  }
  const publicKey = crypto.createPublicKey(normalizePublicKeyPem(publicKeyPem));
  if (publicKey.asymmetricKeyType !== "ed25519") {
    throw new Error(
      `CLUSTER_UPDATE_PUBLIC_KEY_PEM must be an Ed25519 public key (got ${publicKey.asymmetricKeyType ?? "unknown"}).`
    );
  }
  const normalizedSha = sha256.trim().toLowerCase();
  const actualArchiveSha = crypto.createHash("sha256").update(archive).digest("hex");
  if (actualArchiveSha !== normalizedSha) {
    throw new Error("Update package archive SHA-256 digest does not match expected value.");
  }
  // Enforce domain separation ("nifibot-update-v1:<lowercase-sha256>") so
  // signatures from unrelated contexts cannot be replayed as update packages.
  const domainPayload = buildUpdateSignaturePayload(normalizedSha);
  const validDomain = crypto.verify(null, domainPayload, publicKey, signature);
  if (!validDomain) {
    throw new Error(
      `Update package Ed25519 signature verification failed (expected signature over "${UPDATE_SIGNATURE_DOMAIN_PREFIX}<sha256>").`
    );
  }
}

export type ApplySelfUpdateHooks = {
  onSettled?: () => void;
  onHandoff?: () => Promise<boolean> | boolean;
  onFailed?: (error: Error) => Promise<void> | void;
};

type PreparedUpdate = {
  version: string;
  filename: string;
  sha256: string;
  packageId: string;
  apply: (hooksOrOnSettled?: ApplySelfUpdateHooks | (() => void)) => () => boolean;
  cleanup: () => Promise<void>;
};

function hashFile(file: string): Promise<string> {
  return new Promise((resolve, reject) => {
    const hash = crypto.createHash("sha256");
    const stream = fs.createReadStream(file);
    stream.on("error", reject);
    stream.on("data", (chunk) => hash.update(chunk));
    stream.on("end", () => resolve(hash.digest("hex")));
  });
}

function sanitizedBuildEnv(): NodeJS.ProcessEnv {
  const env: NodeJS.ProcessEnv = { ...process.env };
  delete env.DISCORD_TOKEN;
  delete env.DATABASE_URL;
  return env;
}

function runProcess(
  file: string,
  args: string[],
  cwd: string,
  timeoutMs: number,
  env: NodeJS.ProcessEnv = process.env
): Promise<{ stdout: string; stderr: string; code: number; stdoutTruncated: boolean }> {
  return new Promise((resolve, reject) => {
    const child = spawn(file, args, {
      cwd,
      windowsHide: true,
      env,
      stdio: ["ignore", "pipe", "pipe"]
    });

    let stdout = "";
    let stderr = "";
    let stdoutTruncated = false;
    let settled = false;

    const append = (current: string, chunk: unknown, onTruncate?: () => void) => {
      const next = current + String(chunk);
      if (next.length > MAX_PROCESS_OUTPUT) {
        onTruncate?.();
        return next.slice(next.length - MAX_PROCESS_OUTPUT);
      }
      return next;
    };

    child.stdout.on("data", (chunk) => {
      stdout = append(stdout, chunk, () => {
        stdoutTruncated = true;
      });
    });
    child.stderr.on("data", (chunk) => {
      stderr = append(stderr, chunk);
    });

    const timer = setTimeout(() => {
      if (settled) return;
      settled = true;
      child.kill();
      reject(new Error(`${file} ${args.join(" ")} timed out after ${timeoutMs} ms`));
    }, timeoutMs);

    child.on("error", (error) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      reject(error);
    });

    child.on("close", (code) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      resolve({
        stdout: stdout.trim(),
        stderr: stderr.trim(),
        code: code ?? -1,
        stdoutTruncated
      });
    });
  });
}

async function requireSuccess(
  file: string,
  args: string[],
  cwd: string,
  timeoutMs: number,
  env: NodeJS.ProcessEnv = process.env
): Promise<void> {
  const result = await runProcess(file, args, cwd, timeoutMs, env);
  if (result.code !== 0) {
    throw new Error(
      [
        `${file} ${args.join(" ")} exited with ${result.code}.`,
        result.stderr,
        result.stdout
      ]
        .filter(Boolean)
        .join("\n")
        .slice(-6000)
    );
  }
}

function archiveTool(): string {
  return process.platform === "win32" ? "tar.exe" : "tar";
}

function npmInvocation(args: string[]): { file: string; args: string[] } {
  // Direct/Startup/watchdog launches do not inherit npm_execpath. Resolve the
  // installed CLI and invoke it through the current Node, never a .cmd shell.
  return resolveNpmInvocation(process.platform, process.execPath, process.env,
    candidate => { try { return fs.statSync(candidate).isFile(); } catch { return false; } }, args);
}

async function requireNpmSuccess(
  args: string[],
  cwd: string,
  timeoutMs: number,
  env: NodeJS.ProcessEnv = process.env
): Promise<void> {
  const invocation = npmInvocation(args);
  await requireSuccess(invocation.file, invocation.args, cwd, timeoutMs, env);
}

export { validateArchiveEntry, validateVerboseArchiveListing } from "./runtime/archiveValidation.js";

async function assertSafeExtractedTree(dir: string): Promise<void> {
  const entries = await fsp.readdir(dir);
  for (const name of entries) {
    const fullPath = path.join(dir, name);
    const stat = await fsp.lstat(fullPath);
    if (stat.isSymbolicLink()) {
      throw new Error(`Update archive contains a symbolic link: ${fullPath}`);
    }
    if (stat.isDirectory()) {
      await assertSafeExtractedTree(fullPath);
    } else if (stat.isFile()) {
      if (stat.nlink > 1) {
        throw new Error(`Update archive contains a hard link: ${fullPath}`);
      }
    } else {
      throw new Error(`Update archive contains an unsupported special file: ${fullPath}`);
    }
  }
}

const NODE_LOCAL_STATE_ENTRIES = new Set([
  ".env",
  "logs",
  "archives",
  "history-staging"
]);

async function resolveOverlayRoot(overlay: string): Promise<string> {
  const rootEntries = await fsp.readdir(overlay, { withFileTypes: true });
  const hasProjectShape = rootEntries.some((entry) =>
    ["src", "sql", "package.json", "package-lock.json"].includes(entry.name)
  );
  if (hasProjectShape) return overlay;

  const directories = rootEntries.filter((entry) => entry.isDirectory());
  if (directories.length === 1) {
    const candidate = path.join(overlay, directories[0].name);
    const entries = await fsp.readdir(candidate).catch(() => [] as string[]);
    if (entries.some((name) => ["src", "sql", "package.json"].includes(name))) {
      return candidate;
    }
  }

  return overlay;
}

async function writeApplyScript(
  baseDir: string,
  root: string,
  stage: string,
  replaceNodeModules: boolean,
  commandId: string
): Promise<{ scriptPath: string; readyPath: string; applyLogPath: string }> {
  const updateRoot = path.join(root, ".nifibot-updates");
  await fsp.mkdir(updateRoot, { recursive: true });

  // Use a detached Node helper instead of a temporary PowerShell script.
  // On some Windows systems PowerShell can exit before entering the script
  // (policy/security/argument-host quirks), producing no READY marker or log.
  // Every Nifibot node necessarily already has a working node.exe, so using
  // the same runtime removes that dependency and the quoting/policy surface.
  const scriptPath = path.join(baseDir, "apply-update.cjs");
  const readyPath = path.join(baseDir, "apply-ready.flag");
  const applyLogPath = path.join(updateRoot, `apply-${commandId}.log`);

  const script = String.raw`const fs = require("node:fs");
const path = require("node:path");
const { spawn } = require("node:child_process");

const [
  root,
  stage,
  waitPidText,
  readyPath,
  logPath,
  nodeExe,
  replaceNodeModulesText
] = process.argv.slice(2);

const waitPid = Number(waitPidText);
const watchdogPid = Number(process.env.NIFIBOT_WATCHDOG_PID || "0");
const replaceNodeModules = replaceNodeModulesText === "1";

function writeLog(message) {
  const stamp = new Date().toISOString();
  fs.mkdirSync(path.dirname(logPath), { recursive: true });
  fs.appendFileSync(logPath, "[" + stamp + "] " + message + "\r\n", "utf8");
}

function exists(target) {
  try {
    return fs.existsSync(target);
  } catch {
    return false;
  }
}

function remove(target) {
  if (!exists(target)) return;
  fs.rmSync(target, { recursive: true, force: true, maxRetries: 5, retryDelay: 250 });
}

function copy(source, destination) {
  fs.cpSync(source, destination, {
    recursive: true,
    force: true,
    dereference: false
  });
}

function processExists(pid) {
  if (!Number.isFinite(pid) || pid <= 0) return false;
  try {
    process.kill(pid, 0);
    return true;
  } catch (error) {
    return error && error.code === "EPERM";
  }
}

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

async function main() {
  writeLog("Node updater helper started. Waiting for Nifibot PID " + waitPid + " to exit.");
  fs.writeFileSync(readyPath, "ready", "ascii");

  const waitDeadline = Date.now() + 60000;
  while (processExists(waitPid) && Date.now() < waitDeadline) {
    await sleep(250);
  }
  if (processExists(waitPid)) {
    throw new Error("Timed out waiting for Nifibot PID " + waitPid + " to exit after 60 seconds.");
  }

  if (Number.isFinite(watchdogPid) && watchdogPid > 0) {
    writeLog("Nifibot child exited. Waiting for watchdog PID " + watchdogPid + " to exit for self-update.");
    const watchdogDeadline = Date.now() + 10000;
    while (processExists(watchdogPid) && Date.now() < watchdogDeadline) {
      await sleep(100);
    }
    if (processExists(watchdogPid)) {
      throw new Error("Timed out waiting for old watchdog PID " + watchdogPid + " to exit; aborting live-file replacement to prevent duplicate watchdogs.");
    } else {
      writeLog("Old watchdog exited for self-update.");
    }
  }

  await sleep(500);
  writeLog("Original Nifibot process exited. Beginning live-file replacement.");

  const updateRoot = path.join(root, ".nifibot-updates");
  const backupRoot = path.join(updateRoot, "backup-current");
  remove(backupRoot);
  fs.mkdirSync(backupRoot, { recursive: true });

  const preserve = new Set([
    ".env",
    ".nifibot-updates",
    "history-staging",
    "archives",
    "logs",
    "node_modules"
  ]);

  const stageEntries = fs.readdirSync(stage, { withFileTypes: true })
    .filter((entry) => !preserve.has(entry.name));
  const managedDirs = new Set(["src", "sql", "dist"]);
  for (const entry of stageEntries) {
    if (entry.isDirectory()) {
      managedDirs.add(entry.name);
    }
  }

  for (const name of managedDirs) {
    const source = path.join(root, name);
    if (exists(source)) {
      copy(source, path.join(backupRoot, name));
    }
  }

  for (const entry of fs.readdirSync(root, { withFileTypes: true })) {
    if (entry.isFile() && !preserve.has(entry.name)) {
      copy(path.join(root, entry.name), path.join(backupRoot, entry.name));
    }
  }

  const oldNodeModules = path.join(updateRoot, "node_modules-backup");
  remove(oldNodeModules);

  async function launchRestart(label) {
    // Keep a small manual fallback launcher for humans, but do NOT use cmd.exe
    // for the automatic restart. We observed cmd.exe being spawned successfully
    // while Nifibot itself never appeared. Launch node.exe directly instead.
    const watchdogEntry = path.join(root, "dist", "watchdog.js");
    const directEntry = path.join(root, "dist", "index.js");
    const restartEntry = exists(watchdogEntry) ? watchdogEntry : directEntry;

    const restartCmd = path.join(updateRoot, "restart-nifibot.cmd");
    const escapeCmdPercent = (value) => value.replace(/"/g, '""').replace(/%/g, "%%");
    const restartLines = [
      "@echo off",
      "chcp 65001 >nul",
      "setlocal DisableDelayedExpansion",
      'cd /d "' + escapeCmdPercent(root) + '"',
      '"' + escapeCmdPercent(nodeExe) + '" "' + escapeCmdPercent(restartEntry) + '"'
    ];
    fs.writeFileSync(restartCmd, restartLines.join("\r\n") + "\r\n", "utf8");

    const applyLogName = path.basename(logPath);
    const applyLogMatch = /^apply-(.+)\.log$/i.exec(applyLogName);
    const restartLog = path.join(
      path.dirname(logPath),
      applyLogMatch ? "restart-" + applyLogMatch[1] + ".log" : "restart-nifibot.log"
    );
    const restartFd = fs.openSync(restartLog, "a");

    const restartEnv = { ...process.env };
    delete restartEnv.NIFIBOT_WATCHDOG_PID;

    writeLog(
      "Launching " +
        label +
        " Nifibot through " +
        (restartEntry === watchdogEntry ? "watchdog" : "direct node") +
        "."
    );
    const restarted = spawn(
      nodeExe,
      [restartEntry],
      {
        cwd: root,
        detached: true,
        windowsHide: true,
        env: restartEnv,
        stdio: ["ignore", restartFd, restartFd]
      }
    );

    fs.closeSync(restartFd);
    restarted.unref();
    writeLog(
      "Restart process spawned with PID " +
        restarted.pid +
        ". Output: " +
        restartLog
    );

    // Catch the common case where the replacement process dies immediately.
    await sleep(3000);
    if (processExists(restarted.pid)) {
      writeLog("Restart supervisor process is still alive after 3 seconds.");
    } else {
      writeLog(
        "WARNING: Restart supervisor exited within 3 seconds. Inspect " +
          restartLog
      );
    }
  }

  async function rollbackAndRestart(reasonError, contextLabel) {
    writeLog(
      contextLabel + "; rolling back: " +
        (reasonError && reasonError.stack ? reasonError.stack : String(reasonError))
    );

    for (const name of managedDirs) {
      try {
        remove(path.join(root, name));
      } catch (rollbackErr) {
        writeLog("Rollback remove failed for dir " + name + ": " + String(rollbackErr));
      }
      const backup = path.join(backupRoot, name);
      if (exists(backup)) {
        try {
          copy(backup, path.join(root, name));
        } catch (rollbackErr) {
          writeLog("Rollback copy failed for dir " + name + ": " + String(rollbackErr));
        }
      }
    }

    for (const entry of stageEntries) {
      if (!managedDirs.has(entry.name) && !exists(path.join(backupRoot, entry.name))) {
        try {
          remove(path.join(root, entry.name));
        } catch (rollbackErr) {
          writeLog("Rollback remove failed for staged entry " + entry.name + ": " + String(rollbackErr));
        }
      }
    }

    let backupEntries = [];
    try {
      backupEntries = fs.readdirSync(backupRoot, { withFileTypes: true });
    } catch (rollbackErr) {
      writeLog("Rollback readdirSync failed for backupRoot: " + String(rollbackErr));
    }
    for (const entry of backupEntries) {
      if (entry.isFile()) {
        try {
          copy(path.join(backupRoot, entry.name), path.join(root, entry.name));
        } catch (rollbackErr) {
          writeLog("Rollback copy failed for file " + entry.name + ": " + String(rollbackErr));
        }
      }
    }

    if (replaceNodeModules && exists(oldNodeModules)) {
      try {
        remove(path.join(root, "node_modules"));
      } catch (rollbackErr) {
        writeLog("Rollback remove failed for node_modules: " + String(rollbackErr));
      }
      try {
        fs.renameSync(oldNodeModules, path.join(root, "node_modules"));
      } catch (rollbackErr) {
        writeLog("Rollback renameSync failed for node_modules: " + String(rollbackErr));
      }
    }

    writeLog("Rollback completed; restarting rolled-back Nifibot installation.");
    try {
      await launchRestart("rolled-back");
    } catch (restartError) {
      writeLog(
        "Failed to restart rolled-back Nifibot installation: " +
          (restartError && restartError.stack ? restartError.stack : String(restartError))
      );
    }

    throw reasonError;
  }

  try {
    for (const name of managedDirs) {
      remove(path.join(root, name));
    }

    if (replaceNodeModules) {
      const nodeModules = path.join(root, "node_modules");
      if (exists(nodeModules)) {
        fs.renameSync(nodeModules, oldNodeModules);
      }
    }

    for (const entry of stageEntries) {
      copy(path.join(stage, entry.name), path.join(root, entry.name));
    }

    if (replaceNodeModules) {
      copy(path.join(stage, "node_modules"), path.join(root, "node_modules"));
    }
  } catch (error) {
    await rollbackAndRestart(error, "Live-file replacement failed");
  }

  writeLog("Live files replaced successfully.");

  async function runPostSwapScript(scriptRelPath, envOverrides, label) {
    const scriptFullPath = path.join(root, scriptRelPath);
    if (!exists(scriptFullPath)) {
      writeLog("Skipping post-swap " + label + " (not found at " + scriptFullPath + ").");
      return { ok: true, skipped: true, code: 0, message: "skipped" };
    }
    writeLog("Running post-swap " + label + " (" + scriptRelPath + ").");
    return await new Promise((resolve) => {
      const env = { ...process.env, NIFIBOT_ISOLATED_ENV: "1" };
      delete env.DISCORD_TOKEN;
      delete env.DATABASE_URL;
      Object.assign(env, envOverrides);
      const child = spawn(nodeExe, [scriptFullPath], {
        cwd: root,
        windowsHide: true,
        env,
        stdio: ["ignore", "pipe", "pipe"]
      });
      let output = "";
      const append = (chunk) => {
        if (output.length < 16384) output += String(chunk).slice(0, 16384 - output.length);
      };
      child.stdout.on("data", append);
      child.stderr.on("data", append);
      let done = false;
      const finish = (ok, code, msg) => {
        if (done) return;
        done = true;
        clearTimeout(timer);
        writeLog(msg);
        resolve({ ok, skipped: false, code, message: msg });
      };
      const timer = setTimeout(() => {
        try { child.kill(); } catch {}
        finish(false, null, "ERROR: post-swap " + label + " timed out after 180s.");
      }, 180000);
      child.on("error", (err) => {
        finish(false, null, "ERROR: post-swap " + label + " failed to start: " + String(err));
      });
      child.on("close", (code) => {
        if (code === 0) {
          finish(true, 0, "Post-swap " + label + " succeeded.");
        } else {
          finish(false, code, "ERROR: post-swap " + label + " exited with " + code + (output.trim() ? ": " + output.trim() : ""));
        }
      });
    });
  }

  const migrateEnv = { DISCORD_TOKEN: "__not_provided_to_migrate__" };
  if (process.env.DATABASE_URL !== undefined) migrateEnv.DATABASE_URL = process.env.DATABASE_URL;
  const migrateResult = await runPostSwapScript(path.join("dist", "scripts", "migrate.js"), migrateEnv, "database migration");
  if (!migrateResult.ok) {
    await rollbackAndRestart(
      new Error(migrateResult.message || "Post-swap database migration failed."),
      "Post-swap database migration failed"
    );
  }

  if (replaceNodeModules) {
    try {
      remove(oldNodeModules);
    } catch (cleanupErr) {
      writeLog("WARNING: failed to remove old node_modules backup: " + String(cleanupErr));
    }
  }

  const deployEnv = { DATABASE_URL: "postgres://unused.invalid/unused" };
  if (process.env.DISCORD_TOKEN !== undefined) deployEnv.DISCORD_TOKEN = process.env.DISCORD_TOKEN;
  await runPostSwapScript(path.join("dist", "scripts", "deployCommands.js"), deployEnv, "slash command deployment");

  await launchRestart("restarted");
}

main()
  .catch((error) => {
    try {
      writeLog(
        "FATAL updater error: " +
          (error && error.stack ? error.stack : String(error))
      );
    } catch {}
    process.exitCode = 1;
  })
  .finally(() => {
    try {
      remove(path.dirname(stage));
    } catch {}
  });`;

  await fsp.writeFile(scriptPath, script, "utf8");
  return { scriptPath, readyPath, applyLogPath };
}

export async function prepareSelfUpdate(
  packageId: string,
  commandId: string,
  applyNotBeforeMs: number | null,
  requestGracefulRestart: (reason: string) => void,
  applyDelayMs: number | null = null
): Promise<PreparedUpdate> {
  if (process.platform !== "win32") {
    throw new Error("Cluster self-update is currently implemented for Windows nodes only.");
  }

  if (activeSelfUpdateCommandId !== null) {
    throw new Error(
      `Another self-update (command ${activeSelfUpdateCommandId}) is already in progress or scheduled on this node.`
    );
  }
  activeSelfUpdateCommandId = commandId;
  const prepareStartedAt = performance.now();

  const releaseSelfUpdateLock = () => {
    if (activeSelfUpdateCommandId === commandId) {
      activeSelfUpdateCommandId = null;
    }
  };

  let baseDir: string | null = null;
  let updatePackage: UpdatePackageRow;
  let root: string;
  let archivePath: string;
  let overlayDir: string;
  let stageDir: string;
  let signatureColumnMissing = false;
  try {
    let packageResult;
    try {
      packageResult = await db.query<UpdatePackageRow>(
        `
        SELECT id, filename, sha256, size_bytes, archive, signature
        FROM cluster_update_packages
        WHERE id = $1
        `,
        [packageId]
      );
    } catch (queryError) {
      const code = (queryError as { code?: string })?.code;
      if (code !== "42703") throw queryError;
      signatureColumnMissing = true;
      packageResult = await db.query<UpdatePackageRow>(
        `
        SELECT id, filename, sha256, size_bytes, archive
        FROM cluster_update_packages
        WHERE id = $1
        `,
        [packageId]
      );
    }
    const foundPackage = packageResult.rows[0];
    if (!foundPackage) throw new Error(`Update package ${packageId} no longer exists.`);
    updatePackage = foundPackage;

    root = process.cwd();
    baseDir = await fsp.mkdtemp(path.join(os.tmpdir(), `nifibot-update-${commandId}-`));
    archivePath = path.join(baseDir, "release.zip");
    overlayDir = path.join(baseDir, "overlay");
    stageDir = path.join(baseDir, "stage");
  } catch (error) {
    releaseSelfUpdateLock();
    if (baseDir) {
      await fsp.rm(baseDir, { recursive: true, force: true }).catch(() => undefined);
    }
    throw error;
  }
  const stagedBaseDir: string = baseDir;

  let replaceNodeModules = true;
  let version: string;
  let scriptPath: string;
  let readyPath: string;
  let applyLogPath: string;

  try {
    await fsp.writeFile(archivePath, updatePackage.archive);
    const actualSha = await hashFile(archivePath);
    if (actualSha.toLowerCase() !== updatePackage.sha256.toLowerCase()) {
      throw new Error(
        `Update SHA-256 mismatch. Expected ${updatePackage.sha256}, got ${actualSha}.`
      );
    }

    const publicKeyPem = config.CLUSTER_UPDATE_PUBLIC_KEY_PEM.trim();
    if (publicKeyPem) {
      if (signatureColumnMissing) {
        throw new Error(
          "CLUSTER_UPDATE_PUBLIC_KEY_PEM is configured, but cluster_update_packages.signature column does not exist."
        );
      }
      const signature = updatePackage.signature ?? null;
      verifyUpdateSignature(updatePackage.archive, actualSha, signature, publicKeyPem);
    } else if (!config.CLUSTER_UPDATE_ALLOW_UNSIGNED) {
      throw new Error(
        "Refusing unsigned self-update: CLUSTER_UPDATE_PUBLIC_KEY_PEM is not configured (set CLUSTER_UPDATE_ALLOW_UNSIGNED=true to explicitly allow unsigned updates)."
      );
    } else {
      log.warn("Applying unsigned self-update because CLUSTER_UPDATE_ALLOW_UNSIGNED=true and CLUSTER_UPDATE_PUBLIC_KEY_PEM is empty");
    }

    const buildEnv = sanitizedBuildEnv();
    const listResult = await runProcess(archiveTool(), ["-tvf", archivePath], root, 30_000, buildEnv);
    if (listResult.code !== 0) {
      throw new Error(`Unable to inspect update ZIP: ${listResult.stderr || listResult.stdout}`);
    }
    if (listResult.stdoutTruncated) {
      throw new Error("Update ZIP listing exceeded the maximum output limit and cannot be safely validated.");
    }
    validateVerboseArchiveListing(listResult.stdout);

    await fsp.mkdir(overlayDir, { recursive: true });
    await fsp.mkdir(stageDir, { recursive: true });
    await requireSuccess(archiveTool(), ["-xf", archivePath, "-C", overlayDir], root, 60_000, buildEnv);
    await assertSafeExtractedTree(overlayDir);

    const overlayRoot = await resolveOverlayRoot(overlayDir);
    const overlayExcluded = new Set([
      "node_modules",
      "dist",
      ".nifibot-updates",
      ...NODE_LOCAL_STATE_ENTRIES
    ]);
    await fsp.cp(overlayRoot, stageDir, {
      recursive: true,
      force: true,
      filter(source) {
        const rel = path.relative(overlayRoot, source);
        if (!rel) return true;
        const top = rel.split(path.sep)[0];
        return !overlayExcluded.has(top);
      }
    });
    for (const required of ["package.json", "src", "sql", "tsconfig.json"]) {
      if (!fs.existsSync(path.join(stageDir, required))) {
        throw new Error(`Staged release is missing required project item: ${required}`);
      }
    }

    const currentLock = path.join(root, "package-lock.json");
    const stagedLock = path.join(stageDir, "package-lock.json");
    const rootNodeModules = path.join(root, "node_modules");

    if (
      fs.existsSync(currentLock) &&
      fs.existsSync(stagedLock) &&
      fs.existsSync(rootNodeModules) &&
      (await hashFile(currentLock)) === (await hashFile(stagedLock))
    ) {
      await fsp.symlink(rootNodeModules, path.join(stageDir, "node_modules"), "junction");
      replaceNodeModules = false;
    } else {
      if (!fs.existsSync(stagedLock)) {
        throw new Error("Staged release is missing package-lock.json required for npm ci.");
      }
      await requireNpmSuccess(["ci", "--ignore-scripts"], stageDir, 10 * 60_000, buildEnv);
    }

    // Invoke the current trusted install's TypeScript compiler directly instead
    // of `npm run build` or untrusted staged binaries so package.json lifecycle
    // scripts and untrusted staged node_modules code cannot execute during staging.
    const trustedTscBin = path.join(root, "node_modules", "typescript", "bin", "tsc");
    const stagedTscBin = path.join(stageDir, "node_modules", "typescript", "bin", "tsc");
    const tscBin = fs.existsSync(trustedTscBin) ? trustedTscBin : stagedTscBin;
    if (!fs.existsSync(tscBin)) {
      throw new Error(`TypeScript compiler not found at ${trustedTscBin} or ${stagedTscBin}`);
    }
    await validateStagedTsconfig(stageDir);
    await requireSuccess(process.execPath, [tscBin, "-p", "tsconfig.json"], stageDir, 5 * 60_000, buildEnv);
    // Do NOT run migrate.js or deployCommands.js during staging before live
    // files are swapped: a failed/aborted staging or rollback must never mutate
    // the live database or slash commands. apply-update.cjs runs both scripts
    // from the swapped installation right before restarting Nifibot.

    version = getAppVersion(stageDir);
    ({ scriptPath, readyPath, applyLogPath } = await writeApplyScript(
      baseDir,
      root,
      stageDir,
      replaceNodeModules,
      commandId
    ));
  } catch (error) {
    releaseSelfUpdateLock();
    await fsp.rm(baseDir, { recursive: true, force: true }).catch(() => undefined);
    throw error;
  }

  let applied = false;
  let spawned = false;
  let cancelled = false;
  let handoffCompleted = false;
  let spawnedPid: number | null = null;
  let applyTimer: ReturnType<typeof setTimeout> | null = null;
  let onApplySettled: (() => void) | null = null;
  const notifySettled = () => {
    const cb = onApplySettled;
    onApplySettled = null;
    try {
      cb?.();
    } catch {
      // ignore settle callback errors
    }
  };
  const cancelScheduledApply = (): boolean => {
    if (handoffCompleted) {
      return false;
    }
    cancelled = true;
    try {
      if (applyTimer !== null) {
        clearTimeout(applyTimer);
        applyTimer = null;
        if (!spawned) {
          releaseSelfUpdateLock();
          void fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
        }
        return true;
      }
      if (spawned && spawnedPid !== null) {
        try {
          process.kill(spawnedPid, "SIGTERM");
        } catch {
          // ignore ESRCH / EPERM
        }
        return true;
      }
      return false;
    } finally {
      if (!spawned) {
        notifySettled();
      }
    }
  };
  const apply = (hooksOrOnSettled?: ApplySelfUpdateHooks | (() => void)): (() => boolean) => {
    const hooks: ApplySelfUpdateHooks =
      typeof hooksOrOnSettled === "function"
        ? { onSettled: hooksOrOnSettled }
        : (hooksOrOnSettled ?? {});
    if (applied || activeSelfUpdateCommandId !== commandId) {
      hooks.onSettled?.();
      return () => false;
    }
    applied = true;
    onApplySettled = hooks.onSettled ?? null;
    const rawDelay =
      typeof applyDelayMs === "number" && Number.isFinite(applyDelayMs)
        ? applyDelayMs - (performance.now() - prepareStartedAt)
        : typeof applyNotBeforeMs === "number" && Number.isFinite(applyNotBeforeMs)
          ? applyNotBeforeMs - Date.now()
          : 0;
    const delay = Math.min(MAX_APPLY_DELAY_MS, Math.max(0, rawDelay));
    applyTimer = setTimeout(() => {
      applyTimer = null;
      if (cancelled || activeSelfUpdateCommandId !== commandId) {
        releaseSelfUpdateLock();
        void fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
        notifySettled();
        return;
      }
      spawned = true;
      const applyArgs = [
        scriptPath,
        root,
        stageDir,
        String(process.pid),
        readyPath,
        applyLogPath,
        process.execPath,
        replaceNodeModules ? "1" : "0"
      ];

      const applyEnv: NodeJS.ProcessEnv = { ...sanitizedBuildEnv() };
      for (const key of ["DATABASE_URL", "DISCORD_TOKEN", "DISCORD_CLIENT_ID", "DISCORD_GUILD_ID", "NIFIBOT_WATCHDOG_PID", "NIFIBOT_WATCHDOG_SCRIPT"]) {
        if (process.env[key] !== undefined) applyEnv[key] = process.env[key];
      }
      let child: ReturnType<typeof spawn>;
      try {
        child = spawn(process.execPath, applyArgs, {
          detached: true,
          windowsHide: true,
          stdio: "ignore",
          env: applyEnv
        });
      } catch (error) {
        releaseSelfUpdateLock();
        log.error(
          { err: error, packageId, version, applyLogPath },
          "Failed to spawn detached Node self-update helper; keeping Nifibot online"
        );
        void fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
        void Promise.resolve(
          hooks.onFailed?.(error instanceof Error ? error : new Error(String(error)))
        )
          .catch(() => undefined)
          .finally(() => notifySettled());
        return;
      }
      spawnedPid = child.pid ?? null;
      child.unref();

      child.once("error", (error) => {
        log.error(
          { err: error, packageId, version, applyLogPath },
          "Failed to launch detached Node self-update helper; keeping Nifibot online"
        );
      });

      child.once("exit", (code, signal) => {
        if (!fs.existsSync(readyPath)) {
          log.error(
            { packageId, version, applyLogPath, helperExitCode: code, helperSignal: signal },
            "Node self-update helper exited before acknowledging startup"
          );
        }
      });

      const waitForHelperReady = async () => {
        try {
        const isHelperAlive = () => {
          if (!child.pid) return false;
          try {
            process.kill(child.pid, 0);
            return true;
          } catch (error) {
            return (error as NodeJS.ErrnoException)?.code === "EPERM";
          }
        };

        const killHelper = async () => {
          if (!isHelperAlive() || !child.pid) return;
          try {
            process.kill(child.pid, "SIGTERM");
          } catch {
            // ignore ESRCH / EPERM
          }
          await new Promise((resolve) => setTimeout(resolve, 250));
          if (isHelperAlive()) {
            try {
              process.kill(child.pid, "SIGKILL");
            } catch {
              // ignore ESRCH / EPERM
            }
          }
        };

        const abortCancelledHelper = async () => {
          await killHelper();
          releaseSelfUpdateLock();
          await fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
        };

        const completeHandoff = async () => {
          if (cancelled) {
            await abortCancelledHelper();
            return;
          }
          if (hooks.onHandoff) {
            let proceed = false;
            try {
              proceed = Boolean(await hooks.onHandoff());
            } catch (handoffError) {
              log.error(
                { err: handoffError, packageId, version, applyLogPath },
                "Self-update handoff callback failed; aborting restart and keeping Nifibot online"
              );
              proceed = false;
            }
            if (!proceed || cancelled) {
              await killHelper();
              releaseSelfUpdateLock();
              await fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
              return;
            }
          }
          handoffCompleted = true;
          log.warn(
            { packageId, version, delayMs: delay, applyLogPath },
            "Self-update staged; updater helper is ready; restarting Nifibot to apply release"
          );
          setTimeout(() => requestGracefulRestart(`self-update ${version}`), 500);
        };

        const deadline = Date.now() + 5_000;
        while (Date.now() < deadline) {
          if (cancelled) {
            await abortCancelledHelper();
            return;
          }
          if (fs.existsSync(readyPath)) {
            await completeHandoff();
            return;
          }
          await new Promise((resolve) => setTimeout(resolve, 100));
        }

        if (cancelled) {
          await abortCancelledHelper();
          return;
        }

        let helperAlive = isHelperAlive();
        if (helperAlive && child.pid) {
          if (fs.existsSync(readyPath)) {
            await completeHandoff();
            return;
          }
          await killHelper();
          helperAlive = isHelperAlive();
        }

        log.error(
          { packageId, version, applyLogPath, helperPid: child.pid ?? null, helperAlive },
          "Self-update helper did not acknowledge startup within timeout; aborted update and Nifibot will stay online"
        );
        releaseSelfUpdateLock();
        await fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
        await Promise.resolve(
          hooks.onFailed?.(new Error("Self-update helper did not acknowledge startup within timeout."))
        ).catch(() => undefined);
        } finally {
          notifySettled();
        }
      };

      void waitForHelperReady().catch((error) => {
        log.error(
          { err: error, packageId, version, applyLogPath },
          "Unexpected error while waiting for self-update helper readiness"
        );
      });
    }, delay);
    applyTimer.unref();
    return cancelScheduledApply;
  };

  const cleanup = async () => {
    if (applyTimer !== null) {
      clearTimeout(applyTimer);
      applyTimer = null;
    }
    releaseSelfUpdateLock();
    await fsp.rm(stagedBaseDir, { recursive: true, force: true }).catch(() => undefined);
  };

  return {
    version,
    filename: updatePackage.filename,
    sha256: updatePackage.sha256,
    packageId: updatePackage.id,
    apply,
    cleanup
  };
}
