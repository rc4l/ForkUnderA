// [rc4l] One command's lines of the CLI's usage text, so `fuactl <cmd> --help` answers without acting.

// [rc4l] The usage lines whose first word is cmd, or the whole text when none is (or no command was given).
export function usageFor(usage, cmd) {
  const lines = String(usage).split("\n").filter((l) => cmd && l.trim().split(/\s+/)[0] === cmd && /^\s/.test(l));
  return lines.length ? lines.join("\n") : usage;
}

// [Doruk-Aksoy] The flags given that cmd's usage lines never name (--help aside), so a command can refuse one rather than drop it unread.
export function unknownFlags(usage, cmd, flags) {
  const own = usageFor(usage, cmd);
  const known = new Set(own === usage ? [] : [...own.matchAll(/--([a-z0-9][a-z0-9-]*)/g)].map((m) => m[1]));
  return Object.keys(flags).filter((k) => k !== "help" && !known.has(k));
}
