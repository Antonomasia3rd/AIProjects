export function validateArchiveEntry(entry: string): void {
  const clean = entry.replace(/\\/g, "/").replace(/^(?:\.\/)+/, "");
  if (!clean) return;
  if (clean.startsWith("/") || /^[A-Za-z]:/.test(clean)) {
    throw new Error(`Update archive contains an absolute or drive-relative path: ${entry}`);
  }
  const parts = clean.split("/").filter(Boolean);
  if (parts.includes("..")) {
    throw new Error(`Update archive contains path traversal: ${entry}`);
  }
  if (
    parts.some((part) => {
      const base = part.split(":", 1)[0].replace(/[\s.]+$/, "").toLowerCase();
      return base === ".env";
    })
  ) {
    throw new Error("Update archive must never contain .env; node-local secrets are preserved.");
  }
}

export const MAX_ARCHIVE_ENTRIES = 2000;
export const MAX_ARCHIVE_UNCOMPRESSED_BYTES = 64 * 1024 * 1024;

export function validateVerboseArchiveListing(
  stdout: string,
  limits: { maxEntries?: number; maxUncompressedBytes?: number } = {}
): void {
  const maxEntries = limits.maxEntries ?? MAX_ARCHIVE_ENTRIES;
  const maxUncompressedBytes = limits.maxUncompressedBytes ?? MAX_ARCHIVE_UNCOMPRESSED_BYTES;
  let entryCount = 0;
  let totalUncompressedBytes = 0;

  for (const rawLine of stdout.split(/\r?\n/)) {
    const line = rawLine.trimEnd();
    if (!line.trim()) continue;
    entryCount += 1;
    if (entryCount > maxEntries) {
      throw new Error(`Update archive exceeds maximum entry count (${maxEntries}).`);
    }
    const typeChar = line[0];
    if (typeChar === "l") {
      throw new Error(`Update archive contains a symbolic link: ${line}`);
    }
    if (typeChar === "h") {
      throw new Error(`Update archive contains a hard link: ${line}`);
    }
    if (typeChar !== "-" && typeChar !== "d") {
      throw new Error(`Update archive contains an unsupported entry type (${typeChar}): ${line}`);
    }
    // Support both GNU tar (-rw-r--r-- user/group 123 2026-10-15 12:34 path)
    // and BSD/Windows tar.exe (-rw-r--r--  0 user group 123 Oct 15 12:34 path
    // or non-US locales like 15 Okt 12:34), including Windows usernames/groups
    // containing spaces.
    const gnuMatch = /^[-d][rwxstST-]{9}[+@.]?\s+.+?\s+(\d+)\s+\d{4}-\d{2}-\d{2}\s+\d{2}:\d{2}(?::\d{2})?\s+(.+)$/.exec(line);
    const bsdMatch = /^[-d][rwxstST-]{9}[+@.]?\s+\d+\s+.+?\s+(\d+)\s+(?:[^\s\d]\S*\s+\d{1,2}\.?|\d{1,2}\.?\s+[^\s\d]\S*)\s+(?:\d{2}:\d{2}|\d{4})\s+(.+)$/.exec(line);
    const sizeText = gnuMatch?.[1] ?? bsdMatch?.[1];
    const entryPath = (gnuMatch?.[2] ?? bsdMatch?.[2])?.trim();
    if (!entryPath || !sizeText) {
      throw new Error(`Unable to parse update archive listing entry: ${line}`);
    }
    const entryBytes = Number(sizeText);
    if (!Number.isSafeInteger(entryBytes) || entryBytes < 0) {
      throw new Error(`Unable to parse update archive entry size: ${line}`);
    }
    totalUncompressedBytes += entryBytes;
    if (totalUncompressedBytes > maxUncompressedBytes) {
      throw new Error(
        `Update archive exceeds maximum uncompressed size (${maxUncompressedBytes} bytes).`
      );
    }
    validateArchiveEntry(entryPath);
  }
}
