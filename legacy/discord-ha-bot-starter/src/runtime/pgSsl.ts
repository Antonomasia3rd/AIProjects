export interface PgConnectionOptions {
  connectionString: string;
  ssl: { rejectUnauthorized: boolean } | undefined;
}

/**
 * Resolves PostgreSQL connectionString and TLS options consistently across all
 * pools (main, gateway lease, voice lease).
 *
 * - Respects NODE_TLS_REJECT_UNAUTHORIZED=0 unless DATABASE_SSL_REJECT_UNAUTHORIZED
 *   is explicitly set to a truthy value ("true", "1", "yes").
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
  const nodeTlsDisabled = env.NODE_TLS_REJECT_UNAUTHORIZED?.trim() === "0";
  const rejectUnauthorized =
    explicitReject === "true" || explicitReject === "1" || explicitReject === "yes"
      ? true
      : nodeTlsDisabled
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
