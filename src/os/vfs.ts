import type { VfsNode } from "./types";

const VFS_STORAGE_KEY = "caillou-os-vfs-v3";

function now(): number {
  return Date.now();
}

export function createInitialVfs(): VfsNode {
  const ts = now();
  return {
    type: "dir",
    name: "/",
    mode: "755",
    owner: "root",
    updatedAt: ts,
    children: {
      boot: {
        type: "dir",
        name: "boot",
        mode: "755",
        owner: "root",
        updatedAt: ts,
        children: {
          "grub.cfg": {
            type: "file",
            name: "grub.cfg",
            mode: "644",
            owner: "root",
            readonly: true,
            updatedAt: ts,
            content: `set timeout=2\nset default=0\n\nmenuentry "CaillouOS (x86 Multiboot2)" {\n    multiboot2 /boot/kernel.bin\n    boot\n}\n`,
          },
          "kernel.map": {
            type: "file",
            name: "kernel.map",
            mode: "644",
            owner: "root",
            readonly: true,
            updatedAt: ts,
            content: `0x00100000  .multiboot_header\n0x00100040  .text (R-X, W^X)\n0x00104000  .rodata (R--)\n0x00106000  .data (RW-)\n0x00108000  .bss (kernel_stack 16 Ko, RW-)\n`,
          },
        },
      },
      etc: {
        type: "dir",
        name: "etc",
        mode: "755",
        owner: "root",
        updatedAt: ts,
        children: {
          hostname: {
            type: "file",
            name: "hostname",
            mode: "644",
            owner: "root",
            updatedAt: ts,
            content: "caillou-os\n",
          },
          "security.conf": {
            type: "file",
            name: "security.conf",
            mode: "600",
            owner: "root",
            updatedAt: ts,
            content: "RING3_ISOLATION=1\nGATEKEEPER_SHA256=1\nWX_MEMORY=1\nASLR=1\nFIREWALL_DEFAULT=DROP_INBOUND\n",
          },
          motd: {
            type: "file",
            name: "motd",
            mode: "644",
            owner: "root",
            updatedAt: ts,
            content:
              "CaillouOS 0.5.0 — Architecture 6 piliers + Sécurité Linux/macOS.\nTape `help` pour découvrir les commandes : exec, sign, chmod, ring3, mutex, pci, net...\n",
          },
        },
      },
      home: {
        type: "dir",
        name: "home",
        mode: "755",
        owner: "root",
        updatedAt: ts,
        children: {
          lockss: {
            type: "dir",
            name: "lockss",
            mode: "755",
            owner: "lockss",
            updatedAt: ts,
            children: {
              "readme.txt": {
                type: "file",
                name: "readme.txt",
                mode: "644",
                owner: "lockss",
                updatedAt: ts,
                content:
                  "Commandes sympas à tester :\n  exec /bin/demo-game         (binaire ELF signé)\n  exec /home/lockss/suspect   (bloqué par Gatekeeper !)\n  sign /home/lockss/suspect   (calcul SHA-256 réel)\n  ring3 outb                  (bloqué par INT 13 #GP)\n  cat /etc/security.conf      (refusé tant que non-root !)\n  mutex off / mutex on        (race condition vs verrou)\n  pci / net                   (bus PCI & pile TCP/IP)\n",
              },
              suspect: {
                type: "file",
                name: "suspect",
                mode: "755",
                owner: "lockss",
                isElf: true,
                signed: false,
                updatedAt: ts,
                content: "\\x7fELF CaillouOS_ELF64 untrusted_payload=true entry=0x401000\n",
              },
              "secret.txt": {
                type: "file",
                name: "secret.txt",
                mode: "600",
                owner: "lockss",
                updatedAt: ts,
                content: "Clé locale personnelle (mode 600 : lisible par lockss et root uniquement).\n",
              },
            },
          },
        },
      },
      bin: {
        type: "dir",
        name: "bin",
        mode: "755",
        owner: "root",
        updatedAt: ts,
        children: {
          init: { type: "file", name: "init", mode: "755", owner: "root", readonly: true, isElf: true, signed: true, updatedAt: ts, content: "\\x7fELF CaillouOS_ELF64 name=init ring=0" },
          sh: { type: "file", name: "sh", mode: "755", owner: "root", readonly: true, isElf: true, signed: true, updatedAt: ts, content: "\\x7fELF CaillouOS_ELF64 name=shell ring=3" },
          "demo-game": { type: "file", name: "demo-game", mode: "755", owner: "root", readonly: true, isElf: true, signed: true, updatedAt: ts, content: "\\x7fELF CaillouOS_ELF64 name=demo-game ring=3 framebuffer=1" },
          compositor: { type: "file", name: "compositor", mode: "755", owner: "root", readonly: true, isElf: true, signed: true, updatedAt: ts, content: "\\x7fELF CaillouOS_ELF64 name=compositor ring=3" },
        },
      },
      proc: {
        type: "dir",
        name: "proc",
        mode: "555",
        owner: "root",
        readonly: true,
        updatedAt: ts,
        children: {},
      },
    },
  };
}

export function formatMode(mode = "644", isDir = false): string {
  const digits = mode.padStart(3, "0").slice(-3);
  const map = (ch: string) => {
    const n = Number(ch) || 0;
    return `${n & 4 ? "r" : "-"}${n & 2 ? "w" : "-"}${n & 1 ? "x" : "-"}`;
  };
  return `${isDir ? "d" : "-"}${map(digits[0])}${map(digits[1])}${map(digits[2])}`;
}

export function canAccess(
  node: VfsNode,
  user: "lockss" | "root",
  op: "r" | "w" | "x"
): boolean {
  if (user === "root") return true;
  const mode = (node.mode || (node.type === "dir" ? "755" : "644")).padStart(3, "0");
  const owner = node.owner || "root";
  const digit = Number(owner === user ? mode[0] : mode[2]) || 0;
  if (op === "r") return (digit & 4) !== 0;
  if (op === "w") return (digit & 2) !== 0;
  return (digit & 1) !== 0;
}

export function loadVfs(): VfsNode {
  try {
    const raw = localStorage.getItem(VFS_STORAGE_KEY);
    if (!raw) return createInitialVfs();
    const parsed = JSON.parse(raw) as VfsNode;
    if (parsed && parsed.type === "dir" && parsed.children) return parsed;
    return createInitialVfs();
  } catch {
    return createInitialVfs();
  }
}

export function saveVfs(root: VfsNode): void {
  try {
    localStorage.setItem(VFS_STORAGE_KEY, JSON.stringify(root));
  } catch {
    // ignore quota errors
  }
}

export function resetVfsStorage(): VfsNode {
  const fresh = createInitialVfs();
  saveVfs(fresh);
  return fresh;
}

export function normalizePath(cwd: string, target: string): string {
  const base = target.startsWith("/") ? target : `${cwd}/${target}`;
  const parts = base.split("/").filter(Boolean);
  const stack: string[] = [];
  for (const part of parts) {
    if (part === ".") continue;
    if (part === "..") stack.pop();
    else stack.push(part);
  }
  return "/" + stack.join("/");
}

export function resolveNode(root: VfsNode, path: string): VfsNode | null {
  const clean = normalizePath("/", path);
  if (clean === "/") return root;
  const parts = clean.split("/").filter(Boolean);
  let cur: VfsNode = root;
  for (const part of parts) {
    if (cur.type !== "dir" || !cur.children || !cur.children[part]) return null;
    cur = cur.children[part];
  }
  return cur;
}

export function splitParent(path: string): { parent: string; name: string } {
  const clean = normalizePath("/", path);
  const idx = clean.lastIndexOf("/");
  if (idx <= 0) return { parent: "/", name: clean.slice(1) };
  return { parent: clean.slice(0, idx), name: clean.slice(idx + 1) };
}

export function listTreeLines(node: VfsNode, prefix = "", isLast = true, lines: string[] = []): string[] {
  const connector = prefix === "" ? "" : isLast ? "└── " : "├── ";
  lines.push(`${prefix}${connector}${node.name}${node.type === "dir" && node.name !== "/" ? "/" : ""}`);
  if (node.type === "dir" && node.children) {
    const entries = Object.values(node.children).sort((a, b) => a.name.localeCompare(b.name));
    entries.forEach((child, i) => {
      const nextPrefix = prefix === "" ? "" : prefix + (isLast ? "    " : "│   ");
      listTreeLines(child, nextPrefix, i === entries.length - 1, lines);
    });
  }
  return lines;
}
