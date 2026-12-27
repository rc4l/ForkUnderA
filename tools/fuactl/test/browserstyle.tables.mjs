// [Doruk-Aksoy] The FUABROWS defaults read out of browserstyle_compute.cpp's tables, and the listing docs/modding/lumps/FUABROWS.html shows of them.

const hex = (nums) => nums.map((n) => Number(n).toString(16).padStart(2, "0")).join("").toUpperCase();
const share = (v) => String(Number(v.toFixed(3)));
const alpha = (text) => share(text.replace(/f$/, "").split("/").map((n) => parseFloat(n)).reduce((a, b) => a / b));

// [Doruk-Aksoy] Every row of the three tables, in order.
export function styleTables(src) {
  const color = "\\{ (\\d+), (\\d+), (\\d+), (\\d+) \\}";
  const parts = [...src.matchAll(new RegExp(`\\{ "(\\w+)", "(\\w+)", ${color}, ${color}, (?:"(\\w+)"|NULL) \\}`, "g"))]
    .map((m) => ({ kind: m[1], state: m[2], top: `${hex(m.slice(3, 6))} ${share(m[6] / 255)}`, bottom: `${hex(m.slice(7, 10))} ${share(m[10] / 255)}`, text: m[11] }));
  const tints = [...src.matchAll(/\{ "(\w+)", "(\w+)", \{ (\d+), (\d+), (\d+), ([\d./ f]+) \} \}/g)]
    .map((m) => ({ block: m[1], key: m[2], value: `${hex(m.slice(3, 6))} ${alpha(m[6])}` }));
  const inks = [...src.matchAll(/\{ "(\w+)", (?:"(\w+)"|NULL), SkinInk::(\w+) \}/g)]
    .map((m) => ({ key: m[1], color: m[2], follows: m[3].toLowerCase() }));
  // [Doruk-Aksoy] The two tables of plain names: a label's words and a sound.
  const names = (table) => [...src.slice(src.indexOf(`NameRow ${table}[]`)).split("\n};")[0].matchAll(/\{ "(\w+)", "([^"]*)" \}/g)].map((m) => ({ key: m[1], value: m[2] }));
  return { parts, tints, inks, labels: names("kLabels"), sounds: names("kSounds"), icons: names("kIcons") };
}

// [Doruk-Aksoy] The shipped look as a lump: what a mod copies and edits.
export function listing({ parts, tints, inks, labels, sounds }) {
  const out = ["font SmallFont", "titlefont BigFont", "corners 100", "layout split"];
  let last = "";
  for (const p of parts) {
    if (p.kind !== last) out.push("");
    last = p.kind;
    out.push(`${`${p.kind} ${p.state}`.padEnd(19)}{ top ${p.top.padEnd(12)}  bottom ${p.bottom.padEnd(12)}${p.text ? `  text ${p.text}` : ""} }`);
  }
  out.push("");
  for (const block of new Set(tints.map((t) => t.block))) {
    const own = tints.filter((t) => t.block === block);
    const lines = own.map((t) => `${t.key} ${t.value}`);
    out.push(lines.join("  ").length < 90 ? `${block} { ${lines.join("  ")} }` : `${block}\n{\n${lines.map((l) => `    ${l}`).join("\n")}\n}`);
  }
  const block = (name, rows) => out.push("", name, "{", ...rows.map((r) => `    ${r}`), "}");
  block("text", inks.filter((i) => i.color).map((i) => `${i.key} ${i.color}`));
  block("label", labels.map((l) => `${l.key} "${l.value}"`));
  block("sound", sounds.map((s) => `${s.key} "${s.value}"`));
  return out.join("\n") + "\n";
}

// [Doruk-Aksoy] Every gradient end's stored opacity beside the one the listing shows.
export function rawTables(src) {
  const { parts } = styleTables(src);
  const raw = [...src.matchAll(/\{ "\w+", "\w+", \{ \d+, \d+, \d+, (\d+) \}, \{ \d+, \d+, \d+, (\d+) \}/g)].flatMap((m) => [Number(m[1]), Number(m[2])]);
  const listed = parts.flatMap((p) => [p.top, p.bottom]).map((v) => Number(v.split(" ")[1]));
  return raw.map((r, i) => ({ raw: r, listed: listed[i] }));
}
