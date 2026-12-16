# 🤖 Nifibot (`discord-ha-bot-starter`)

A standalone Node.js / TypeScript high-availability Discord bot with watchdog recovery, gateway/voice lease coordination, and cluster self-updates.

## 🚀 Quick Start

1. Create a local `.env` file with your bot token, database URL, and a unique `NODE_ID` per cluster node *(never commit or package `.env` in release ZIPs)*.
2. Install, build, migrate, deploy commands, and start:
   ```cmd
   npm ci
   npm run build
   npm run db:migrate
   npm run commands:deploy
   npm start
   ```
3. Once nodes are on v0.5.1+, deploy future release ZIPs directly from Discord with `/cluster-update package:<zip> reason:<reason>` (see `README-V0.5.1.md`).

## ⚠️ Safety

This bot can run computer-control actions and apply uploaded cluster updates under its Windows account permissions. Keep `.env`, logs, message-history exports, `archives/`, and release packages private, and restrict access with `COMPUTER_CONTROL_USER_IDS` and Discord command permissions (`COMPUTER_CONTROL_ENABLED=0` disables both `/computer` and `/cluster-update`, along with the local computer-control/self-update agent).

## 🛠️ Build, Watchdog & Offline Tests

- `npm start` and `run-bot.cmd` run under the crash-backoff watchdog (`npm run start:direct` runs unsupervised for debugging).
- Run bounded offline regression tests (never reads `.env` or connects to Discord/PostgreSQL):
  ```cmd
  npm test
  ```
- Version-specific notes live in `README-V0.5*.md` and `CHANGELOG.md`.
