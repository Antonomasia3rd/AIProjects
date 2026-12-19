export interface PgConnectionOptions {
  connectionString: string;
  ssl: { rejectUnauthorized: boolean } | undefined;
}

/**
 * Resolves PostgreSQL connectionString and TLS options consistently across all
 * pools (main, gateway lease, voice lease).
 *
 * - Requires explicit DATABASE_SSL_REJECT_UNAUTHORIZED=false (or false param)
 *   to disable PostgreSQL certificate verification; does not silently inherit
 *   global NODE_TLS_REJECT_UNAUTHORIZED=0.
 * - When rejectUnauthorized is false, strips any `sslmode` query parameter from
 *   DATABASE_URL (e.g. `?sslmode=require`) so node-postgres / pg-connection-string
 *   does not override `ssl: { rejectUnauthorized: false }` with strict verification.
 */
export function buildPgConnectionOptions(
  databaseUrl: string,
  databaseSsl: boolean,
  databaseSslRejectUnauthorized: boolean,
  env: Record<string, string | undefined> = process.env
): PgConnectionOptions {
  if (!databaseSsl) {
    return { connectionString: databaseUrl, ssl: undefined };
  }

  const explicitReject = env.DATABASE_SSL_REJECT_UNAUTHORIZED?.trim().toLowerCase();
  const rejectUnauthorized =
    explicitReject === "true" || explicitReject === "1" || explicitReject === "yes"
      ? true
      : explicitReject === "false" || explicitReject === "0" || explicitReject === "no"
        ? false
        : databaseSslRejectUnauthorized;

  let connectionString = databaseUrl;
  if (!rejectUnauthorized) {
    try {
      const parsed = new URL(databaseUrl);
      if (parsed.searchParams.has("sslmode")) {
        parsed.searchParams.delete("sslmode");
        connectionString = parsed.toString();
      }
    } catch {
      // Non-URL libpq connection string; keep as-is and rely on ssl option.
    }
  }

  return {
    connectionString,
    ssl: { rejectUnauthorized }
  };
}
