import crypto from "node:crypto";
import {
  MessageFlags,
  PermissionFlagsBits,
  SlashCommandBuilder
} from "discord.js";
import { config } from "../config.js";
import { db } from "../db.js";
import { verifyUpdateSignature } from "../selfUpdate.js";
import type { BotCommand } from "./types.js";

const ONLINE_WITHIN_MS = 20_000;
const MAX_UPDATE_BYTES = 8 * 1024 * 1024;

type ComputerNode = {
  node_id: string;
  hostname: string;
  current_version: string | null;
  last_seen: Date;
  is_online: boolean;
};

type LeaseRow = {
  lease_name: string;
  holder_id: string;
};

function allowedUsers(): Set<string> {
  return new Set(
    config.COMPUTER_CONTROL_USER_IDS.split(",")
      .map((value) => value.trim())
      .filter(Boolean)
  );
}

function ensureHomeGuild(interaction: { guildId: string | null }): void {
  const configuredGuildId = config.DISCORD_GUILD_ID?.trim();
  if (!configuredGuildId || interaction.guildId !== configuredGuildId) {
    throw new Error(
      "`/cluster-update` is only allowed from Nifibot's configured home guild."
    );
  }
}

function isOnline(node: ComputerNode): boolean {
  return Boolean(node.is_online);
}

async function listNodes(): Promise<ComputerNode[]> {
  const result = await db.query<ComputerNode>(
    `
    SELECT node_id, hostname, current_version, last_seen,
           (clock_timestamp() - last_seen) <= ($1::int * interval '1 millisecond') AS is_online
    FROM computer_nodes
    ORDER BY last_seen DESC, node_id
    `,
    [ONLINE_WITHIN_MS]
  );
  return result.rows;
}

async function activeLeaseHolders(): Promise<Map<string, string>> {
  const result = await db.query<LeaseRow>(
    `
    SELECT lease_name, holder_id
    FROM cluster_leases
    WHERE lease_until > clock_timestamp()
      AND lease_name IN ('discord-gateway', 'discord-voice')
    `
  );
  return new Map(result.rows.map((row) => [row.lease_name, row.holder_id]));
}

async function storePackage(
  filename: string,
  bytes: Buffer,
  sha256: string,
  uploadedBy: string,
  reason: string,
  signature: string | null
): Promise<string> {
  let result: { rows: Array<{ id: string }> };
  try {
    result = await db.query<{ id: string }>(
      `
      INSERT INTO cluster_update_packages (
        filename, sha256, size_bytes, archive, uploaded_by, reason, signature
      )
      VALUES ($1, $2, $3, $4, $5, $6, $7)
      ON CONFLICT (sha256) DO UPDATE
      SET filename = EXCLUDED.filename,
          uploaded_by = EXCLUDED.uploaded_by,
          reason = EXCLUDED.reason,
          signature = COALESCE(EXCLUDED.signature, cluster_update_packages.signature),
          created_at = clock_timestamp()
      RETURNING id
      `,
      [filename, sha256, bytes.length, bytes, uploadedBy, reason, signature]
    );
  } catch (error) {
    const code = (error as { code?: string })?.code;
    if (code === "42703" && signature === null) {
      result = await db.query<{ id: string }>(
        `
        INSERT INTO cluster_update_packages (
          filename, sha256, size_bytes, archive, uploaded_by, reason
        )
        VALUES ($1, $2, $3, $4, $5, $6)
        ON CONFLICT (sha256) DO UPDATE
        SET filename = EXCLUDED.filename,
            uploaded_by = EXCLUDED.uploaded_by,
            reason = EXCLUDED.reason,
            created_at = clock_timestamp()
        RETURNING id
        `,
        [filename, sha256, bytes.length, bytes, uploadedBy, reason]
      );
    } else if (code === "42703") {
      throw new Error(
        "Cannot store signed update package because cluster_update_packages.signature column does not exist."
      );
    } else {
      throw error;
    }
  }

  const packageId = result.rows[0].id;

  // Release ZIPs are small, but don't let the Postgres transport turn into an
  // unbounded archive. Keep the ten newest packages; historical source should
  // live in the user's normal backup/Syncthing/Git workflow instead.
  await db.query(
    `
    DELETE FROM cluster_update_packages AS package
    WHERE package.id NOT IN (
      SELECT id FROM cluster_update_packages ORDER BY created_at DESC LIMIT 10
    )
      AND package.id <> $1
      AND NOT EXISTS (
        SELECT 1
        FROM computer_commands AS command
        WHERE command.action = 'self_update'
          AND command.status IN ('pending', 'claimed')
          AND command.payload->>'packageId' = package.id::text
      )
    `,
    [packageId]
  );

  return packageId;
}

async function queueNodeUpdate(
  guildId: string,
  requestedBy: string,
  nodeId: string,
  packageId: string,
  reason: string,
  applyNotBeforeMs: number,
  applyDelayMs: number
): Promise<string> {
  const result = await db.query<{ id: string }>(
    `
    INSERT INTO computer_commands (
      guild_id, requested_by, target_node_id, action, payload, reason,
      expires_at
    )
    VALUES (
      $1, $2, $3, 'self_update', $4::jsonb, $5,
      clock_timestamp() + interval '30 days'
    )
    RETURNING id
    `,
    [
      guildId,
      requestedBy,
      nodeId,
      JSON.stringify({ packageId, applyNotBeforeMs, applyDelayMs }),
      reason
    ]
  );
  return result.rows[0].id;
}

export const clusterUpdateCommand: BotCommand = {
  data: new SlashCommandBuilder()
    .setName("cluster-update")
    .setDescription("Stage and roll out a Nifibot ZIP update to cluster nodes.")
    .setDefaultMemberPermissions(PermissionFlagsBits.Administrator)
    .addAttachmentOption((option) =>
      option
        .setName("package")
        .setDescription("Nifibot release/overlay ZIP. Never include .env.")
        .setRequired(true)
    )
    .addStringOption((option) =>
      option
        .setName("reason")
        .setDescription("Why this cluster update is being deployed.")
        .setRequired(true)
        .setMaxLength(400)
    )
    .addStringOption((option) =>
      option
        .setName("target")
        .setDescription("Node to update, or leave blank for every registered node.")
        .setAutocomplete(true)
        .setMaxLength(128)
    )
    .addStringOption((option) =>
      option
        .setName("signature")
        .setDescription("Optional base64 Ed25519 signature for the update package.")
        .setMaxLength(256)
    ),

  async autocomplete(interaction) {
    try {
      ensureHomeGuild(interaction);
    } catch {
      await interaction.respond([]);
      return;
    }

    if (
      !interaction.guildId ||
      !config.COMPUTER_CONTROL_ENABLED ||
      !interaction.memberPermissions?.has(PermissionFlagsBits.Administrator) ||
      !allowedUsers().has(interaction.user.id)
    ) {
      await interaction.respond([]);
      return;
    }

    const focused = interaction.options.getFocused(true);
    if (focused.name !== "target") {
      await interaction.respond([]);
      return;
    }

    const query = String(focused.value ?? "").toLowerCase().trim();
    const nodes = await listNodes();
    const choices = [
      { name: "🌐 All registered Nifibot nodes (offline nodes update when they return)", value: "*" },
      ...nodes
        .filter((node) => {
          if (!query) return true;
          return (
            node.hostname.toLowerCase().includes(query) ||
            node.node_id.toLowerCase().includes(query)
          );
        })
        .map((node) => ({
          name: `${isOnline(node) ? "🟢" : "⚫"} ${node.hostname} — ${node.node_id}${
            node.current_version ? ` — v${node.current_version}` : ""
          }`.slice(0, 100),
          value: node.node_id
        }))
    ]
      .filter((choice) => !query || choice.value.toLowerCase().includes(query) || choice.name.toLowerCase().includes(query))
      .slice(0, 25);

    await interaction.respond(choices);
  },

  async execute(interaction) {
    if (!interaction.guildId) {
      await interaction.reply({
        content: "This command only works in a server.",
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    try {
      ensureHomeGuild(interaction);
    } catch (error) {
      await interaction.reply({
        content: error instanceof Error ? error.message : String(error),
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    if (!config.COMPUTER_CONTROL_ENABLED) {
      await interaction.reply({
        content: "Computer control is disabled on this Nifibot deployment.",
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    if (!interaction.memberPermissions?.has(PermissionFlagsBits.Administrator)) {
      await interaction.reply({
        content: "Administrator permission is required for `/cluster-update`.",
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    const allowlist = allowedUsers();
    if (allowlist.size === 0 || !allowlist.has(interaction.user.id)) {
      await interaction.reply({
        content: allowlist.size === 0
          ? "`COMPUTER_CONTROL_USER_IDS` is empty; `/cluster-update` is locked down until an operator user ID is configured."
          : "You are not in `COMPUTER_CONTROL_USER_IDS`.",
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    const attachment = interaction.options.getAttachment("package", true);
    const reason = interaction.options.getString("reason", true).trim();
    const requestedTarget = interaction.options.getString("target") ?? "*";
    const signature = interaction.options.getString("signature")?.trim() || null;

    if (!attachment.name.toLowerCase().endsWith(".zip")) {
      await interaction.reply({
        content: "The update package must be a `.zip` file.",
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    if (attachment.size > MAX_UPDATE_BYTES) {
      await interaction.reply({
        content: `Update ZIP is ${(attachment.size / 1024 / 1024).toFixed(1)} MiB; the current safety limit is ${MAX_UPDATE_BYTES / 1024 / 1024} MiB.`,
        flags: MessageFlags.Ephemeral
      });
      return;
    }

    await interaction.deferReply({ flags: MessageFlags.Ephemeral });

    const response = await fetch(attachment.url, { signal: AbortSignal.timeout(30_000) });
    if (!response.ok) {
      throw new Error(`Unable to download update attachment: HTTP ${response.status}.`);
    }
    const bytes = Buffer.from(await response.arrayBuffer());
    if (bytes.length > MAX_UPDATE_BYTES) {
      throw new Error("Downloaded update exceeds the configured safety limit.");
    }

    const sha256 = crypto.createHash("sha256").update(bytes).digest("hex");
    const publicKeyPem = config.CLUSTER_UPDATE_PUBLIC_KEY_PEM.trim();
    if (publicKeyPem) {
      try {
        verifyUpdateSignature(bytes, sha256, signature, publicKeyPem);
      } catch (error) {
        await interaction.editReply(
          `Update rejected: ${error instanceof Error ? error.message : String(error)}`
        );
        return;
      }
    } else if (!config.CLUSTER_UPDATE_ALLOW_UNSIGNED) {
      await interaction.editReply(
        "Update rejected: `CLUSTER_UPDATE_PUBLIC_KEY_PEM` is not configured and `CLUSTER_UPDATE_ALLOW_UNSIGNED` is false."
      );
      return;
    }

    const packageId = await storePackage(
      attachment.name,
      bytes,
      sha256,
      interaction.user.id,
      reason,
      signature
    );

    const allNodes = await listNodes();
    let targets =
      requestedTarget === "*"
        ? allNodes
        : allNodes.filter((node) => node.node_id.toLowerCase() === requestedTarget.toLowerCase());

    if (!targets.length) {
      await interaction.editReply(
        requestedTarget === "*"
          ? "No computer agents have registered yet."
          : `No registered node matches \`${requestedTarget}\`.`
      );
      return;
    }

    // Roll normal standbys first. Gateway and voice owners go last so another
    // freshly-updated node has time to become available before they restart.
    const leases = await activeLeaseHolders();
    const gatewayOwner = leases.get("discord-gateway");
    const voiceOwner = leases.get("discord-voice");
    const priority = (node: ComputerNode) =>
      (node.node_id === gatewayOwner ? 2 : 0) +
      (node.node_id === voiceOwner ? 1 : 0);
    targets = targets.sort((a, b) => priority(a) - priority(b));

    const baseApplyAt = Date.now() + 5_000;
    const scheduled: string[] = [];
    let onlineStaggerIndex = 0;
    for (const node of targets) {
      const online = isOnline(node);
      const staggerIndex = online ? onlineStaggerIndex++ : 0;
      const applyDelayMs = 5_000 + staggerIndex * 45_000;
      const applyNotBeforeMs = baseApplyAt + staggerIndex * 45_000;
      const commandId = await queueNodeUpdate(
        interaction.guildId,
        interaction.user.id,
        node.node_id,
        packageId,
        reason,
        applyNotBeforeMs,
        applyDelayMs
      );
      scheduled.push(
        `• ${online ? "🟢" : "⚫"} **${node.hostname}** (\`${node.node_id}\`)${
          node.current_version ? ` currently v${node.current_version}` : ""
        } — command \`${commandId}\` — restart not before <t:${Math.floor(applyNotBeforeMs / 1000)}:T>`
      );
    }

    await interaction.editReply(
      [
        "🚀 **Cluster update queued.**",
        `**Package:** ${attachment.name}`,
        `**SHA-256:** \`${sha256}\``,
        `**Stored package ID:** \`${packageId}\``,
        `**Reason:** ${reason}`,
        "",
        ...scheduled,
        "",
        "Each node validates the ZIP, stages a full local copy, and runs the TypeScript build (`tsc`) **before** replacing its live files, then runs migrations and slash-command deployment after the swap. `.env` and local archives/logs are preserved. Standbys/offline nodes are queued first; active gateway/voice owners are delayed. Offline registered nodes keep the command for up to 30 days and update when their agent returns."
      ]
        .join("\n")
        .slice(0, 1900)
    );
  }
};
