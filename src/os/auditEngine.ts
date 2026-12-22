import type { BareMetalFile } from "./kitCore";

export type AuditStatus = "ok" | "warn" | "fail";

export interface AuditCheck {
  id: string;
  label: string;
  status: AuditStatus;
  detail: string;
}

export interface AuditReport {
  timestamp: string;
  filesTotal: number;
  linesTotal: number;
  cCount: number;
  asmCount: number;
  headerCount: number;
  globalFunctions: number;
  estBssMB: number;
  mappedMB: number;
  okCount: number;
  warnCount: number;
  failCount: number;
  checks: AuditCheck[];
}

export function runDynamicAudit(files: BareMetalFile[]): AuditReport {
  const byName = new Map(files.map((f) => [f.name, f.content]));
  const cFiles = files.filter((f) => f.name.endsWith(".c"));
  const hFiles = files.filter((f) => f.name.endsWith(".h"));
  const asmFiles = files.filter((f) => f.name.endsWith(".s"));
  const linesTotal = files.reduce((acc, f) => acc + f.content.split("\n").length, 0);

  const checks: AuditCheck[] = [];

  // 1. Makefile dynamic coverage
  const mk = byName.get("Makefile") || "";
  const missingMk = [...cFiles, ...asmFiles]
    .filter((f) => !mk.includes(f.name))
    .map((f) => f.name);
  checks.push({
    id: "makefile",
    label: "Couverture Makefile",
    status: missingMk.length === 0 ? "ok" : "fail",
    detail:
      missingMk.length === 0
        ? `${cFiles.length + asmFiles.length}/${cFiles.length + asmFiles.length} sources .c/.s enregistrées`
        : `Manquants : ${missingMk.join(", ")}`,
  });

  // 2. Non-executable stack in all ASM stubs
  const badAsm = asmFiles.filter((f) => !f.content.includes(".note.GNU-stack"));
  checks.push({
    id: "nx-stack",
    label: "Pile non exécutable (.note.GNU-stack)",
    status: badAsm.length === 0 ? "ok" : "fail",
    detail:
      badAsm.length === 0
        ? `${asmFiles.length}/${asmFiles.length} fichiers ASM protégés`
        : `Manquant dans ${badAsm.map((f) => f.name).join(", ")}`,
  });

  // 3. Pure ASCII UI strings (8x8 font safety) + balanced braces
  const nonAscii: string[] = [];
  const badBraces: string[] = [];
  const forbiddenHits: string[] = [];
  const forbiddenRules: Array<[RegExp, string]> = [
    [/#include\s*<stdio\.h>/, "stdio.h"],
    [/#include\s*<stdlib\.h>/, "stdlib.h"],
    [/\bprintf\s*\(/, "printf()"],
    [/\bmalloc\s*\(/, "malloc()"],
    [/__udivdi3|\/\s*1024ULL/, "div64/libgcc"],
  ];

  for (const f of [...cFiles, ...hFiles]) {
    const noCmt = f.content.replace(/\/\*[\s\S]*?\*\//g, "");
    const noChar = noCmt.replace(/'(?:\\.|[^'\\])'/g, "X");
    for (const m of noChar.matchAll(/"((?:\\.|[^"\\])*)"/g)) {
      if (/[^\x00-\x7F]/.test(m[1])) nonAscii.push(`${f.name}: "${m[1].slice(0, 28)}"`);
      if (m[1].includes("\n")) nonAscii.push(`${f.name}: saut de ligne brut`);
    }
    const stripped = noChar.replace(/"(?:\\.|[^"\\])*"/g, '""');
    let depth = 0;
    for (const ch of stripped) {
      if (ch === "{") depth++;
      else if (ch === "}") depth--;
      if (depth < 0) break;
    }
    if (depth !== 0) badBraces.push(f.name);
    for (const [re, tag] of forbiddenRules) {
      if (re.test(noCmt)) forbiddenHits.push(`${f.name} (${tag})`);
    }
  }

  checks.push({
    id: "ascii-ui",
    label: "Chaînes UI ASCII (police 8×8)",
    status: nonAscii.length === 0 ? "ok" : "fail",
    detail:
      nonAscii.length === 0
        ? "0 caractère UTF-8 risquant un rendu « ??? »"
        : nonAscii.slice(0, 2).join(" · "),
  });

  checks.push({
    id: "syntax-braces",
    label: "Structure blocs C & ABI freestanding",
    status: badBraces.length === 0 && forbiddenHits.length === 0 ? "ok" : "fail",
    detail:
      badBraces.length === 0 && forbiddenHits.length === 0
        ? "Accolades équilibrées, zéro LibC/div64 interdite"
        : [...badBraces, ...forbiddenHits].join(", "),
  });

  // 4. Header prototypes vs .c definitions + duplicate global symbols
  const allC = cFiles.map((f) => f.content).join("\n");
  const missingDefs: string[] = [];
  for (const hp of hFiles) {
    const cleanH = hp.content
      .replace(/\/\*[\s\S]*?\*\//g, "")
      .replace(/static\s+inline[\s\S]*?\n\}/g, "")
      .replace(/typedef\s+[^;]+;/g, "");
    for (const m of cleanH.matchAll(/\b([a-zA-Z_]\w*)\s*\([^;]*\)\s*;/g)) {
      const fn = m[1];
      if (!new RegExp(`\\b${fn}\\s*\\([^;]*\\)\\s*\\{`).test(allC)) missingDefs.push(fn);
    }
  }

  const defs = new Map<string, string>();
  const dups: string[] = [];
  for (const f of cFiles) {
    const clean = f.content.replace(/\/\*[\s\S]*?\*\//g, "");
    for (const m of clean.matchAll(
      /^(?:void|int|size_t|uint32_t|uint8_t|char\*|void\*|const\s+char\*|const\s+hw_info_t\*|const\s+pci_dev_t\*|const\s+theme_t\*)\s+([a-zA-Z_]\w*)\s*\([^;]*\)\s*\{/gm
    )) {
      if (defs.has(m[1])) dups.push(`${m[1]} (${defs.get(m[1])}, ${f.name})`);
      else defs.set(m[1], f.name);
    }
  }

  checks.push({
    id: "symbols",
    label: "Contrat headers & symboles globaux",
    status: missingDefs.length === 0 && dups.length === 0 ? "ok" : "fail",
    detail:
      missingDefs.length === 0 && dups.length === 0
        ? `${defs.size} fonctions globales uniques, tous prototypes définis`
        : [...missingDefs.map((x) => `non défini: ${x}`), ...dups].slice(0, 3).join(" · "),
  });

  // 5. Dynamic BSS memory & paging budget forecast
  const paging = byName.get("mm/paging.c") || "";
  const tm = paging.match(/low_tables\[(\d+)\]/);
  const mappedMB = tm ? Number(tm[1]) * 4 : 0;

  let estBssBytes = 1024 * 1024; // base 1M kernel load + code/stack safety
  const fb = byName.get("drivers/fb.c") || "";
  if (fb.includes("backbuf[")) estBssBytes += 1024 * 768 * 4;
  if (fb.includes("wallbuf[")) estBssBytes += 1024 * 768 * 4;
  const heap = byName.get("mm/heap.c") || "";
  if (heap.includes("HEAP_SIZE")) estBssBytes += 2 * 1024 * 1024;
  const desk = byName.get("kernel/desktop.c") || "";
  const pm = desk.match(/#define\s+PAINT_W\s+(\d+)[\s\S]*?#define\s+PAINT_H\s+(\d+)/);
  if (pm) estBssBytes += Number(pm[1]) * Number(pm[2]) * 4;
  const estBssMB = Number((estBssBytes / (1024 * 1024)).toFixed(1));
  const memOk = mappedMB >= estBssMB + 4;
  checks.push({
    id: "mem-budget",
    label: "Budget mémoire / pagination CR3",
    status: memOk ? "ok" : estBssMB < mappedMB ? "warn" : "fail",
    detail: `~${estBssMB} Mo estimés / ${mappedMB} Mo mappés (marge ${(mappedMB - estBssMB).toFixed(1)} Mo)`,
  });

  // 6. Pixel-art icon grid integrity
  const iconMatch = fb.match(/app_icons\[(\d+)\]\[(\d+)\]\s*=\s*\{([\s\S]*?)\n\};/);
  let iconStatus: AuditStatus = "warn";
  let iconDetail = "Table app_icons introuvable";
  if (iconMatch) {
    const count = Number(iconMatch[1]);
    const size = Number(iconMatch[2]);
    const rows = [...iconMatch[3].matchAll(/"([^"]*)"/g)].map((m) => m[1]);
    const bad = rows.filter((r) => r.length !== size);
    iconStatus = rows.length === count * size && bad.length === 0 ? "ok" : "fail";
    iconDetail =
      iconStatus === "ok"
        ? `${count} icônes × ${size}×${size} pixels valides`
        : `${bad.length} lignes mal dimensionnées`;
  }
  checks.push({ id: "icons", label: "Intégrité des icônes pixel-art", status: iconStatus, detail: iconDetail });

  // 7. ACPI QEMU shutdown & GitHub CI readiness
  const mainC = byName.get("kernel/main.c") || "";
  const hasAcpi = mainC.includes("outw(0x604");
  const hasCi = byName.has(".github/workflows/ci.yml") && byName.has("tests/audit.sh");
  checks.push({
    id: "acpi-ci",
    label: "Extinction ACPI & suite CI/GitHub",
    status: hasAcpi && hasCi ? "ok" : "warn",
    detail: `${hasAcpi ? "ACPI 0x604 OK" : "ACPI absent"} · ${hasCi ? "tests/audit.sh + GitHub CI prêts" : "CI incomplète"}`,
  });

  return {
    timestamp: new Date().toISOString(),
    filesTotal: files.length,
    linesTotal,
    cCount: cFiles.length,
    asmCount: asmFiles.length,
    headerCount: hFiles.length,
    globalFunctions: defs.size,
    estBssMB,
    mappedMB,
    okCount: checks.filter((c) => c.status === "ok").length,
    warnCount: checks.filter((c) => c.status === "warn").length,
    failCount: checks.filter((c) => c.status === "fail").length,
    checks,
  };
}
