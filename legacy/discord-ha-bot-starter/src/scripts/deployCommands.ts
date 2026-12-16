import { REST, Routes } from "discord.js";
import { config } from "../config.js";
import { commands } from "../commands/index.js";

async function main() {
  const configuredGuildId = config.DISCORD_GUILD_ID?.trim();
  if (!configuredGuildId) {
    console.log("DISCORD_GUILD_ID is not set; skipping guild command deployment.");
    return;
  }

  const rest = new REST({ version: "10" }).setToken(config.DISCORD_TOKEN);
  const body = commands.map((command) => command.data.toJSON());

  await rest.put(
    Routes.applicationGuildCommands(
      config.DISCORD_CLIENT_ID,
      configuredGuildId
    ),
    { body }
  );

  console.log(`Deployed ${body.length} guild command(s).`);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
