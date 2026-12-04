// [Doruk-Aksoy] `scenarios --expect-fail FILE`: the failures a gate knows of, each a scenario and the start of one FAIL line, so a scenario failing only those is not run again alone and does not fail the run.

// [Doruk-Aksoy] Runs of whitespace as one space, since a line pads its columns and the measured values after them vary.
const squash = (s) => String(s).replace(/\s+/g, " ").trim();

// [Doruk-Aksoy] A scenario's failing lines: its FAIL lines and the error a throwing scenario becomes.
export function failingLines(out) {
  return (out.lines || []).filter((l) => /^(FAIL|error:)/.test(l));
}

// [Doruk-Aksoy] Each `scenario FAIL ...` line of text as { scenario, prefix, line }, blank lines and # comments skipped; throws naming the line that names no failing line.
export function parseExpectFail(text) {
  const entries = [];
  String(text).split(/\r?\n/).forEach((raw, i) => {
    const line = squash(raw);
    if (!line || line.startsWith("#")) return;
    const space = line.indexOf(" ");
    const prefix = space < 0 ? "" : line.slice(space + 1);
    if (!/^(FAIL|error:)/.test(prefix)) throw new Error(`line ${i + 1}: "${line}" wants a scenario then the start of its FAIL line, such as "netsync FAIL MAP01 client 1"`);
    entries.push({ scenario: line.slice(0, space), prefix, line: i + 1 });
  });
  return entries;
}

// [Doruk-Aksoy] A run of scenario as "pass", "expected" (every failing line one an entry starts) or "unexpected", with the entries it matched; a failure with no failing line to match is unexpected.
export function classifyOutcome(scenario, out, entries) {
  const matched = new Set();
  if (out.code === 0) return { kind: "pass", matched };
  const mine = entries.filter((e) => e.scenario === scenario);
  const lines = failingLines(out).map(squash);
  let unmatched = lines.length === 0;
  for (const l of lines) {
    const hits = mine.filter((e) => l.startsWith(e.prefix));
    hits.forEach((e) => matched.add(e));
    if (!hits.length) unmatched = true;
  }
  return { kind: unmatched ? "unexpected" : "expected", matched };
}

// [Doruk-Aksoy] The entries whose scenario ran and matched no failing line in any of its runs, which the list should drop.
export function staleEntries(entries, ran, matched) {
  return entries.filter((e) => ran.has(e.scenario) && !matched.has(e));
}
