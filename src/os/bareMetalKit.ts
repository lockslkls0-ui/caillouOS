import { KIT_CORE_FILES, type BareMetalFile } from "./kitCore";
import { KIT_DRIVER_FILES } from "./kitDrivers";
import { KIT_DESKTOP_AND_KERNEL_FILES } from "./kitDesktop";

export type { BareMetalFile };

export const BARE_METAL_FILES: BareMetalFile[] = [
  ...KIT_CORE_FILES,
  ...KIT_DRIVER_FILES,
  ...KIT_DESKTOP_AND_KERNEL_FILES,
];

export function countBareMetalLines(): number {
  return BARE_METAL_FILES.reduce((acc, f) => acc + f.content.split("\n").length, 0);
}

export function buildInstallerScript(): string {
  const blocks = BARE_METAL_FILES.map((f) => {
    const marker = `EOF_CAILLOU_${f.name.replace(/[^a-zA-Z0-9]/g, "_")}`;
    const lastSlash = f.name.lastIndexOf("/");
    const mk =
      lastSlash > -1
        ? `mkdir -p "caillou-kernel/${f.name.slice(0, lastSlash)}"\n`
        : "";
    return `${mk}cat << '${marker}' > "caillou-kernel/${f.name}"\n${f.content}${marker}`;
  }).join("\n\n");

  return `#!/usr/bin/env bash
set -euo pipefail
mkdir -p caillou-kernel

${blocks}

chmod +x caillou-kernel/tests/audit.sh 2>/dev/null || true

echo "Projet modulaire caillou-kernel/ créé (${BARE_METAL_FILES.length} fichiers, ~${countBareMetalLines()} lignes)."
echo "Pour compiler et booter dans QEMU :"
echo "  cd caillou-kernel && make qemu"
echo "Pour lancer l'audit dynamique :"
echo "  cd caillou-kernel && make audit"
`;
}

export function downloadTextFile(
  filename: string,
  content: string,
  mime = "text/plain;charset=utf-8"
): void {
  const blob = new Blob([content], { type: mime });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
