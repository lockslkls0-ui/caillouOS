import type {
  IrqVector,
  KernelLogEntry,
  KernelSnapshot,
  MemoryFrame,
  MutexTestResult,
  PciDevice,
  PrivilegeRing,
  ProcessInfo,
  SecurityPolicy,
  VfsNode,
} from "./types";
import {
  canAccess,
  formatMode,
  listTreeLines,
  loadVfs,
  normalizePath,
  resetVfsStorage,
  resolveNode,
  saveVfs,
  splitParent,
} from "./vfs";

const TOTAL_FRAMES = 64; // 64 x 4 Ko = 256 Ko RAM physique simulée
const KERNEL_FRAMES = 8; // Frames 0..7 réservées au noyau
const BASE_PHYS_ADDR = 0x00100000;

const PROC_COLORS = [
  "#10b981", // emerald
  "#38bdf8", // sky
  "#f59e0b", // amber
  "#fb7185", // rose
  "#a78bfa", // violet (memory tag only)
  "#2dd4bf", // teal
  "#f97316", // orange
];

export const AVAILABLE_COMMANDS = [
  "help",
  "uname",
  "whoami",
  "su",
  "pwd",
  "ls",
  "cd",
  "cat",
  "stat",
  "chmod",
  "tree",
  "mkdir",
  "touch",
  "echo",
  "write",
  "rm",
  "exec",
  "sign",
  "verify",
  "ring3",
  "sec",
  "mutex",
  "pci",
  "net",
  "ifconfig",
  "ping",
  "ps",
  "spawn",
  "kill",
  "nice",
  "mem",
  "alloc",
  "free",
  "irq",
  "dmesg",
  "sched",
  "clear",
  "reboot",
];

function createPciDevices(): PciDevice[] {
  return [
    {
      slot: "00:00.0",
      vendorId: "8086",
      deviceId: "1237",
      className: "Host Bridge",
      name: "Intel 440FX PMC",
      driver: "acpi-core",
      status: "ACTIVE",
    },
    {
      slot: "00:02.0",
      vendorId: "1234",
      deviceId: "1111",
      className: "Display",
      name: "VGA / Linear Framebuffer",
      driver: "fbdev-vga",
      status: "ACTIVE",
    },
    {
      slot: "00:03.0",
      vendorId: "8086",
      deviceId: "100E",
      className: "Network",
      name: "Intel PRO/1000 Ethernet",
      driver: "e1000-tcpip",
      status: "ACTIVE",
    },
    {
      slot: "00:04.0",
      vendorId: "8086",
      deviceId: "2922",
      className: "Storage",
      name: "ICH9 AHCI SATA / NVMe",
      driver: "ahci-vfs",
      status: "ACTIVE",
    },
    {
      slot: "00:05.0",
      vendorId: "1B36",
      deviceId: "000D",
      className: "USB",
      name: "QEMU xHCI USB 3.0",
      driver: "xhci-hid",
      status: "READY",
    },
    {
      slot: "00:06.0",
      vendorId: "8086",
      deviceId: "2668",
      className: "Audio",
      name: "Intel HDA Controller",
      driver: "hda-stub",
      status: "NO_DRIVER",
    },
  ];
}

async function computeSha256Hex(text: string): Promise<string> {
  if (typeof crypto !== "undefined" && crypto.subtle) {
    const data = new TextEncoder().encode(text);
    const digest = await crypto.subtle.digest("SHA-256", data);
    return Array.from(new Uint8Array(digest))
      .map((b) => b.toString(16).padStart(2, "0"))
      .join("");
  }
  // Fallback déterministe si Web Crypto est indisponible
  let h1 = 0x811c9dc5;
  let h2 = 0x01000193;
  for (let i = 0; i < text.length; i++) {
    const c = text.charCodeAt(i);
    h1 ^= c;
    h1 = Math.imul(h1, 0x01000193);
    h2 ^= c + i;
    h2 = Math.imul(h2, 0x85ebca6b);
  }
  const part = (n: number) => (n >>> 0).toString(16).padStart(8, "0");
  return `${part(h1)}${part(h2)}${part(h1 ^ 0x9e3779b9)}${part(h2 ^ 0x7f4a7c15)}`.padEnd(64, "0");
}

function defaultWxFlag(kind: MemoryFrame["kind"], index: number, enforceWx: boolean): MemoryFrame["flags"] {
  if (!enforceWx) return "RW-";
  if (kind === "kernel") return index < 4 ? "R-X" : "RW-";
  if (kind === "heap") return "RW-";
  if (kind === "process") return "R-X";
  return "R--";
}

function generateVirtBase(pid: number, aslrEnabled: boolean): number {
  if (!aslrEnabled) {
    return 0x00400000 + pid * 0x00100000;
  }
  const entropy = (Math.floor(Math.random() * 0x3fff) + 1) << 12;
  return (0x40000000 + pid * 0x01000000 + entropy) >>> 0;
}

export class CaillouKernel {
  private tickCount = 0;
  private running = true;
  private quantumSize = 4;
  private nextPid = 1;
  private nextLogId = 1;
  private activePid: number | null = null;
  private currentUser: "lockss" | "root" = "lockss";
  private currentRing: PrivilegeRing = 3;
  private contextSwitches = 0;
  private syscallCount = 0;
  private pageFaults = 0;
  private gpFaults = 0;
  private blockedExecs = 0;
  private cwd = "/home/lockss";

  private security: SecurityPolicy = {
    enforceRing3: true,
    gatekeeperEnabled: true,
    enforceWx: true,
    aslrEnabled: true,
    firewallEnabled: true,
  };

  private lastMutexTest: MutexTestResult | null = null;
  private pciDevices: PciDevice[] = createPciDevices();
  private vfs: VfsNode;
  private processes: ProcessInfo[] = [];
  private frames: MemoryFrame[] = [];
  private irqs: IrqVector[] = [];
  private logs: KernelLogEntry[] = [];
  private timerId: number | null = null;
  private listeners = new Set<(snap: KernelSnapshot) => void>();

  constructor() {
    this.vfs = loadVfs();
    this.initHardwareAndProcesses();
    this.startClock();
  }

  private initHardwareAndProcesses(): void {
    this.tickCount = 0;
    this.nextPid = 1;
    this.activePid = null;
    this.currentUser = "lockss";
    this.currentRing = 3;
    this.contextSwitches = 0;
    this.syscallCount = 0;
    this.pageFaults = 0;
    this.gpFaults = 0;
    this.blockedExecs = 0;
    this.lastMutexTest = null;
    this.pciDevices = createPciDevices();
    this.logs = [];
    this.processes = [];

    this.frames = Array.from({ length: TOTAL_FRAMES }, (_, i) => {
      const isKernel = i < KERNEL_FRAMES;
      const kind: MemoryFrame["kind"] = isKernel ? "kernel" : "free";
      return {
        index: i,
        address: BASE_PHYS_ADDR + i * 0x1000,
        pid: isKernel ? 0 : null,
        label: isKernel ? (i < 4 ? "kernel.text" : "kernel.data") : "libre",
        kind,
        flags: defaultWxFlag(kind, i, this.security.enforceWx),
        color: isKernel ? "#475569" : "#18202c",
      };
    });

    this.irqs = [
      { vector: "IRQ0", name: "PIT Timer", description: "Horloge préemptive (ordonnanceur)", count: 0, lastTick: null },
      { vector: "IRQ1", name: "Clavier PS/2", description: "Entrée utilisateur / shell", count: 0, lastTick: null },
      { vector: "IRQ14", name: "Disque VFS", description: "Lecture / écriture persistante (AHCI)", count: 0, lastTick: null },
      { vector: "INT 0x80", name: "Syscall", description: "Porte sécurisée Ring 3 → Ring 0", count: 0, lastTick: null },
      { vector: "INT 13", name: "#GP Fault", description: "Violation de privilège Ring 0 / Ring 3", count: 0, lastTick: null },
      { vector: "INT 14", name: "Page Fault", description: "Accès mémoire hors page, W^X ou OOM", count: 0, lastTick: null },
    ];

    this.log("INFO", "boot", "Multiboot2 détecté — noyau chargé à 0x00100000");
    this.log("INFO", "acpi", `Bus PCI énuméré : ${this.pciDevices.length} périphériques détectés`);
    this.log("INFO", "mem", `Pagination activée : ${TOTAL_FRAMES} frames de 4 Ko (W^X=${this.security.enforceWx ? "ON" : "OFF"}, ASLR=${this.security.aslrEnabled ? "ON" : "OFF"})`);
    this.log("INFO", "idt", "Tables GDT (Ring 0/3) et IDT installées (IRQ0/1/14, INT 0x80, INT 13 #GP, INT 14 #PF)");
    this.log("SEC", "policy", "Défense en profondeur active : Ring 3, Gatekeeper SHA-256, W^X, ASLR, pare-feu entrant");

    // Processus système de départ
    this.spawn("init", 1, 2, "/bin/init", true, 0);
    this.spawn("shell", 2, 3, "/bin/sh", true, 3);
    this.spawn("compositor", 3, 3, "/bin/compositor", true, 3);
    this.spawn("vfs-sync", 3, 2, "/bin/vfs-sync", true, 0);
    this.log("INFO", "vfs", "Système de fichiers virtuel monté sur / (permissions POSIX)");
    this.emit();
  }

  public subscribe(fn: (snap: KernelSnapshot) => void): () => void {
    this.listeners.add(fn);
    fn(this.snapshot());
    return () => this.listeners.delete(fn);
  }

  private emit(): void {
    const snap = this.snapshot();
    this.listeners.forEach((fn) => fn(snap));
  }

  private log(level: KernelLogEntry["level"], subsystem: string, message: string): void {
    this.logs.unshift({
      id: this.nextLogId++,
      tick: this.tickCount,
      level,
      subsystem,
      message,
    });
    if (this.logs.length > 140) this.logs.pop();
  }

  private bumpIrq(vector: string, detail?: string, levelOverride?: KernelLogEntry["level"]): void {
    const irq = this.irqs.find((v) => v.vector === vector);
    if (!irq) return;
    irq.count += 1;
    irq.lastTick = this.tickCount;
    if (vector === "INT 0x80") this.syscallCount += 1;
    if (vector === "INT 13") this.gpFaults += 1;
    if (vector === "INT 14") this.pageFaults += 1;
    if (detail) {
      const level =
        levelOverride ??
        (vector === "INT 14"
          ? "FAULT"
          : vector === "INT 13"
            ? "SEC"
            : vector === "INT 0x80"
              ? "SYSCALL"
              : "IRQ");
      this.log(level, vector, detail);
    }
  }

  private startClock(): void {
    if (this.timerId !== null) return;
    this.timerId = window.setInterval(() => {
      if (this.running) {
        this.step(true);
      }
    }, 650);
  }

  public dispose(): void {
    if (this.timerId !== null) {
      clearInterval(this.timerId);
      this.timerId = null;
    }
  }

  public setRunning(run: boolean): void {
    this.running = run;
    this.log("INFO", "sched", run ? "Horloge noyau reprise" : "Horloge noyau en pause (mode pas-à-pas)");
    this.emit();
  }

  public setQuantum(q: number): void {
    this.quantumSize = Math.max(1, Math.min(10, q));
    this.log("INFO", "sched", `Quantum fixé à ${this.quantumSize} ticks`);
    this.emit();
  }

  public setSecurityPolicy(patch: Partial<SecurityPolicy>): void {
    this.security = { ...this.security, ...patch };
    // Met à jour immédiatement les drapeaux W^X sur les frames existantes
    if (patch.enforceWx !== undefined) {
      for (const f of this.frames) {
        f.flags = defaultWxFlag(f.kind, f.index, this.security.enforceWx);
      }
    }
    const summary = Object.entries(patch)
      .map(([k, v]) => `${k}=${v ? "ON" : "OFF"}`)
      .join(", ");
    this.log("SEC", "policy", `Politique de sécurité mise à jour : ${summary}`);
    this.emit();
  }

  public switchUser(user: "lockss" | "root"): { ok: boolean; msg: string } {
    this.currentUser = user;
    this.currentRing = user === "root" ? 0 : 3;
    this.log(
      "SEC",
      "auth",
      user === "root"
        ? "Élévation vers root (uid=0, privilèges Ring 0)"
        : "Retour en session utilisateur lockss (uid=1000, isolation Ring 3)"
    );
    this.emit();
    return {
      ok: true,
      msg:
        user === "root"
          ? "Session basculée sur root (uid=0, Ring 0)."
          : "Session basculée sur lockss (uid=1000, Ring 3).",
    };
  }

  public reboot(wipeVfs = false): void {
    this.vfs = wipeVfs ? resetVfsStorage() : loadVfs();
    this.cwd = "/home/lockss";
    this.initHardwareAndProcesses();
  }

  private allocateFramesFor(
    pid: number,
    count: number,
    label: string,
    kind: "process" | "heap",
    color: string
  ): number {
    const free = this.frames.filter((f) => f.pid === null);
    if (free.length < count) {
      this.bumpIrq(
        "INT 14",
        `Échec allocation (${count} pages demandées, ${free.length} libres) pour PID ${pid}`
      );
      return 0;
    }
    for (let i = 0; i < count; i++) {
      free[i].pid = pid;
      free[i].label = label;
      free[i].kind = kind;
      free[i].color = color;
      // Première page = code (R-X), autres pages = données (RW-) sous W^X
      if (this.security.enforceWx && kind === "process") {
        free[i].flags = i === 0 ? "R-X" : "RW-";
      } else {
        free[i].flags = defaultWxFlag(kind, free[i].index, this.security.enforceWx);
      }
    }
    return count;
  }

  private freeFramesFor(pid: number): number {
    let freed = 0;
    for (const f of this.frames) {
      if (f.pid === pid) {
        f.pid = null;
        f.label = "libre";
        f.kind = "free";
        f.flags = this.security.enforceWx ? "R--" : "RW-";
        f.color = "#18202c";
        freed += 1;
      }
    }
    return freed;
  }

  public allocManualHeap(count: number): { ok: boolean; msg: string } {
    this.bumpIrq("INT 0x80", `sys_mmap(${count} pages = ${count * 4} Ko, RW-)`);
    const got = this.allocateFramesFor(-1, count, "heap", "heap", "#0ea5e9");
    if (got === 0) {
      this.emit();
      return { ok: false, msg: `Page Fault (OOM) : impossible d'allouer ${count} pages.` };
    }
    this.log("INFO", "mem", `Heap alloué : ${got} pages (${got * 4} Ko, non exécutables sous W^X)`);
    this.emit();
    return { ok: true, msg: `${got} pages allouées (${got * 4} Ko) dans le heap (RW-).` };
  }

  public freeManualHeap(): { ok: boolean; msg: string } {
    const freed = this.freeFramesFor(-1);
    this.bumpIrq("INT 0x80", `sys_munmap(heap) → ${freed} pages libérées`);
    this.emit();
    return {
      ok: freed > 0,
      msg: freed > 0 ? `${freed} pages du heap libérées.` : "Aucun bloc heap à libérer.",
    };
  }

  public testRing3Violation(action = "outb"): { ok: boolean; msg: string } {
    const labelMap: Record<string, string> = {
      outb: "outb(0x64, 0xFE) — accès direct port clavier/reset",
      cli: "cli — désactivation des interruptions CPU",
      cr3: "mov cr3, eax — modification de la table de pagination",
      wx: "jmp heap — tentative d'exécution de code dans le heap RW-",
    };
    const desc = labelMap[action] || action;

    if (action === "wx") {
      if (this.security.enforceWx) {
        this.blockedExecs += 1;
        this.bumpIrq("INT 14", `Violation W^X bloquée : ${desc}`, "SEC");
        this.emit();
        return {
          ok: false,
          msg: `BLOQUÉ par W^X (INT 14 #PF) : impossible d'exécuter une page marquée RW-.`,
        };
      }
      this.log("WARN", "mem", `W^X désactivé — exécution dans le heap autorisée (${desc})`);
      this.emit();
      return {
        ok: true,
        msg: "AVERTISSEMENT : W^X est désactivé — un code injecté dans le heap a pu s'exécuter.",
      };
    }

    if (this.currentRing === 0 || !this.security.enforceRing3) {
      this.log(
        "WARN",
        "cpu",
        `Instruction privilégiée exécutée sans blocage (Ring ${this.currentRing}, enforceRing3=${this.security.enforceRing3}) : ${desc}`
      );
      this.emit();
      return {
        ok: true,
        msg:
          this.currentRing === 0
            ? `Exécuté car session root (Ring 0) : ${desc}`
            : `AVERTISSEMENT : isolation Ring 3 désactivée — le programme a touché le matériel (${desc}).`,
      };
    }

    this.blockedExecs += 1;
    this.bumpIrq("INT 13", `#GP General Protection Fault : Ring 3 a tenté « ${desc} »`, "SEC");
    this.emit();
    return {
      ok: false,
      msg: `BLOQUÉ par le CPU (INT 13 #GP) : un processus Ring 3 ne peut pas exécuter « ${desc} ».`,
    };
  }

  public runMutexTest(useMutex: boolean): MutexTestResult {
    const iterationsPerThread = 5000;
    const expected = iterationsPerThread * 2;
    let sharedCounter = 0;

    if (useMutex) {
      // Section critique protégée par spinlock/mutex : lecture-incrément-écriture atomique
      for (let i = 0; i < expected; i++) {
        sharedCounter += 1;
      }
    } else {
      // Simulation déterministe de préemption au milieu d'un read-modify-write non verrouillé
      let t1 = 0;
      let t2 = 0;
      while (t1 < iterationsPerThread || t2 < iterationsPerThread) {
        const reg1 = sharedCounter;
        const reg2 = sharedCounter;
        if (t1 < iterationsPerThread) {
          sharedCounter = reg1 + 1;
          t1++;
        }
        // Perte de mise à jour périodique lors d'un context switch entre lecture et écriture
        if (t2 < iterationsPerThread) {
          const collide = t2 % 7 === 0;
          sharedCounter = collide ? reg2 + 1 : sharedCounter + 1;
          t2++;
        }
      }
    }

    const lostUpdates = expected - sharedCounter;
    const result: MutexTestResult = {
      usedMutex: useMutex,
      expected,
      actual: sharedCounter,
      lostUpdates,
      ranAtTick: this.tickCount,
    };
    this.lastMutexTest = result;
    this.log(
      useMutex ? "INFO" : "WARN",
      "sync",
      useMutex
        ? `Test Mutex ON : compteur exact ${sharedCounter}/${expected} (0 perte)`
        : `Test Mutex OFF : race condition détectée ${sharedCounter}/${expected} (${lostUpdates} mises à jour perdues)`
    );
    this.emit();
    return result;
  }

  public triggerIrq(vector: string): void {
    if (vector === "IRQ0") {
      this.step(true);
      this.log("IRQ", "IRQ0", "Tick timer déclenché manuellement");
    } else if (vector === "IRQ1") {
      this.bumpIrq("IRQ1", "Scancode clavier PS/2 reçu (0x1E)");
    } else if (vector === "IRQ14") {
      this.bumpIrq("IRQ14", "Synchronisation secteur VFS (AHCI) terminée");
    } else if (vector === "INT 0x80") {
      this.bumpIrq("INT 0x80", "Appel système getpid() / yield()");
    } else if (vector === "INT 13") {
      this.testRing3Violation("outb");
      return;
    } else if (vector === "INT 14") {
      this.bumpIrq("INT 14", "Page Fault simulée à 0xDEAD0000 (CR2 enregistré)");
    }
    this.emit();
  }

  public spawn(
    name: string,
    priority = 3,
    memoryFrames = 3,
    command = "",
    silent = false,
    ring: PrivilegeRing = 3
  ): ProcessInfo | null {
    const pid = this.nextPid++;
    const color = PROC_COLORS[(pid - 1) % PROC_COLORS.length];
    const framesGot = this.allocateFramesFor(pid, memoryFrames, name, "process", color);
    if (framesGot === 0) {
      this.emit();
      return null;
    }
    const virtBase = generateVirtBase(pid, this.security.aslrEnabled);
    const proc: ProcessInfo = {
      pid,
      name,
      state: "READY",
      ring,
      priority: Math.max(1, Math.min(5, priority)),
      ticks: 0,
      quantumLeft: this.quantumSize,
      memoryFrames: framesGot,
      virtBase,
      color,
      command: command || `/bin/${name}`,
      sleepUntilTick: 0,
      createdAtTick: this.tickCount,
    };
    this.processes.push(proc);
    if (!silent) {
      this.bumpIrq(
        "INT 0x80",
        `sys_spawn("${name}", pid=${pid}, ring=${ring}, aslr=0x${virtBase.toString(16).toUpperCase()}, ${framesGot} pages)`
      );
    }
    if (this.activePid === null) {
      proc.state = "RUNNING";
      this.activePid = pid;
    }
    this.emit();
    return proc;
  }

  public kill(pid: number): boolean {
    const idx = this.processes.findIndex((p) => p.pid === pid);
    if (idx === -1) return false;
    const proc = this.processes[idx];
    if (proc.ring === 0 && this.currentUser !== "root" && this.security.enforceRing3) {
      this.blockedExecs += 1;
      this.bumpIrq("INT 13", `Refus kill(PID ${pid} ${proc.name}) : processus Ring 0 protégé`, "SEC");
      this.emit();
      return false;
    }
    const freed = this.freeFramesFor(pid);
    this.processes.splice(idx, 1);
    if (this.activePid === pid) {
      this.activePid = null;
      this.pickNextProcess();
    }
    this.bumpIrq("INT 0x80", `sys_kill(pid=${pid}, ${proc.name}) → ${freed} pages libérées`);
    this.emit();
    return true;
  }

  public setPriority(pid: number, priority: number): boolean {
    const proc = this.processes.find((p) => p.pid === pid);
    if (!proc) return false;
    proc.priority = Math.max(1, Math.min(5, priority));
    this.log("INFO", "sched", `Priorité de PID ${pid} (${proc.name}) → ${proc.priority}`);
    this.emit();
    return true;
  }

  private pickNextProcess(): void {
    const runnable = this.processes.filter((p) => p.state === "READY" || p.state === "RUNNING");
    if (runnable.length === 0) {
      this.activePid = null;
      return;
    }
    const prevIdx = runnable.findIndex((p) => p.pid === this.activePid);
    const next = runnable[(prevIdx + 1) % runnable.length];
    if (next.pid !== this.activePid) {
      const prev = this.processes.find((p) => p.pid === this.activePid);
      if (prev && prev.state === "RUNNING") prev.state = "READY";
      next.state = "RUNNING";
      next.quantumLeft = this.quantumSize;
      this.activePid = next.pid;
      this.contextSwitches += 1;
    }
  }

  public step(fromTimer = false): void {
    this.tickCount += 1;
    this.bumpIrq("IRQ0");

    for (const p of this.processes) {
      if (p.state === "SLEEPING" && this.tickCount >= p.sleepUntilTick) {
        p.state = "READY";
      }
    }

    let current = this.processes.find((p) => p.pid === this.activePid && p.state === "RUNNING") || null;
    if (!current) {
      this.pickNextProcess();
      current = this.processes.find((p) => p.pid === this.activePid) || null;
    }

    if (current) {
      current.ticks += 1;
      current.quantumLeft -= 1;
      if (current.quantumLeft <= 0) {
        current.state = "READY";
        this.pickNextProcess();
      }
    }

    if (!fromTimer) {
      this.log("INFO", "sched", `Step tick #${this.tickCount} → PID actif ${this.activePid ?? "idle"}`);
    }
    this.emit();
  }

  private getProcFileContent(name: string): string | null {
    const snap = this.snapshot();
    if (name === "version") {
      return `CaillouOS Kernel 0.5.0 (virt-x86 / Multiboot2 + Sécurité Linux/macOS)\nHorloge: ${snap.tick} ticks · Ordonnanceur: Round-Robin (quantum=${snap.quantumSize})\n`;
    }
    if (name === "meminfo") {
      return (
        [
          `MemTotal:      ${snap.totalFrames * 4} kB (${snap.totalFrames} frames x 4 Ko)`,
          `MemUsed:       ${snap.usedFrames * 4} kB`,
          `MemFree:       ${snap.freeFrames * 4} kB`,
          `KernelResv:    ${KERNEL_FRAMES * 4} kB`,
          `Fragmentation: ${snap.fragmentationPct}%`,
          `WX_Enforced:   ${snap.security.enforceWx ? "YES" : "NO"}`,
          `ASLR_Enabled:  ${snap.security.aslrEnabled ? "YES" : "NO"}`,
          `PageFaults:    ${snap.pageFaults}`,
          `GPFaults:      ${snap.gpFaults}`,
        ].join("\n") + "\n"
      );
    }
    if (name === "cpuinfo") {
      return (
        [
          "vendor_id   : CaillouVirt",
          "model name  : Virtual x86_64 Core (Ring 0/3)",
          `uptime_tick : ${snap.tick}`,
          `ctx_switch  : ${snap.contextSwitches}`,
          `syscalls    : ${snap.syscallCount}`,
          `blocked_sec : ${snap.blockedExecs}`,
        ].join("\n") + "\n"
      );
    }
    if (name === "sched") {
      return (
        snap.processes
          .map(
            (p) =>
              `PID ${String(p.pid).padStart(2)}  R${p.ring}  ${p.name.padEnd(14)} ${p.state.padEnd(8)} prio=${p.priority} ticks=${p.ticks} q=${p.quantumLeft} base=0x${p.virtBase.toString(16).toUpperCase()}`
          )
          .join("\n") + "\n"
      );
    }
    if (name === "interrupts") {
      return (
        snap.irqs
          .map((i) => `${i.vector.padEnd(9)} ${String(i.count).padStart(6)}  ${i.name}`)
          .join("\n") + "\n"
      );
    }
    if (name === "security") {
      return (
        [
          `CurrentUser: ${snap.currentUser} (Ring ${snap.currentRing})`,
          `Ring3Isol:   ${snap.security.enforceRing3 ? "ON" : "OFF"}`,
          `Gatekeeper:  ${snap.security.gatekeeperEnabled ? "ON" : "OFF"}`,
          `WX_Memory:   ${snap.security.enforceWx ? "ON" : "OFF"}`,
          `ASLR:        ${snap.security.aslrEnabled ? "ON" : "OFF"}`,
          `Firewall:    ${snap.security.firewallEnabled ? "DROP_INBOUND" : "ALLOW_ALL"}`,
          `GP_Faults:   ${snap.gpFaults}`,
          `BlockedExec: ${snap.blockedExecs}`,
        ].join("\n") + "\n"
      );
    }
    return null;
  }

  public getVfsRoot(): VfsNode {
    return this.vfs;
  }

  public readFile(path: string): { ok: boolean; content: string; readonly?: boolean; node?: VfsNode } {
    const abs = normalizePath(this.cwd, path);
    if (abs.startsWith("/proc/")) {
      const name = abs.slice("/proc/".length);
      const data = this.getProcFileContent(name);
      if (data !== null) return { ok: true, content: data, readonly: true };
      return { ok: false, content: `Fichier introuvable : ${abs}` };
    }
    const node = resolveNode(this.vfs, abs);
    if (!node) return { ok: false, content: `Fichier introuvable : ${abs}` };
    if (node.type === "dir") return { ok: false, content: `${abs} est un dossier.` };
    if (!canAccess(node, this.currentUser, "r")) {
      this.log(
        "SEC",
        "perm",
        `Lecture refusée sur ${abs} (${formatMode(node.mode, false)} ${node.owner ?? "root"}) pour ${this.currentUser}`
      );
      this.emit();
      return {
        ok: false,
        content: `Permission refusée : ${abs} (mode ${node.mode ?? "644"}, propriétaire ${node.owner ?? "root"}). Utilise \`su root\`.`,
      };
    }
    return { ok: true, content: node.content ?? "", readonly: node.readonly, node };
  }

  public writeFile(path: string, content: string): { ok: boolean; msg: string } {
    const abs = normalizePath(this.cwd, path);
    if (abs.startsWith("/proc")) {
      return { ok: false, msg: "/proc est en lecture seule (généré par le noyau)." };
    }
    const { parent, name } = splitParent(abs);
    if (!name) return { ok: false, msg: "Nom de fichier invalide." };
    const parentNode = resolveNode(this.vfs, parent);
    if (!parentNode || parentNode.type !== "dir" || !parentNode.children) {
      return { ok: false, msg: `Dossier parent introuvable : ${parent}` };
    }
    if (!canAccess(parentNode, this.currentUser, "w") || parentNode.readonly) {
      this.log("SEC", "perm", `Écriture refusée dans ${parent} pour ${this.currentUser}`);
      this.emit();
      return { ok: false, msg: `Permission refusée dans ${parent} (protégé ou mode POSIX).` };
    }
    const existing = parentNode.children[name];
    if (existing) {
      if (existing.readonly) {
        return { ok: false, msg: `${abs} est en lecture seule.` };
      }
      if (!canAccess(existing, this.currentUser, "w")) {
        this.log("SEC", "perm", `Écriture refusée sur ${abs} pour ${this.currentUser}`);
        this.emit();
        return { ok: false, msg: `Permission refusée sur ${abs}.` };
      }
    }
    parentNode.children[name] = {
      ...(existing ?? {}),
      type: "file",
      name,
      content,
      mode: existing?.mode ?? "644",
      owner: existing?.owner ?? this.currentUser,
      // Modifier un binaire invalide sa signature (comportement réel type Gatekeeper)
      signed: existing?.isElf ? false : existing?.signed,
      sha256: existing?.isElf ? undefined : existing?.sha256,
      updatedAt: Date.now(),
    };
    saveVfs(this.vfs);
    this.bumpIrq("IRQ14", `Écriture VFS ${abs} (${content.length} o)`);
    this.emit();
    return { ok: true, msg: `${abs} enregistré.` };
  }

  public makeDir(path: string): { ok: boolean; msg: string } {
    const abs = normalizePath(this.cwd, path);
    if (abs.startsWith("/proc")) return { ok: false, msg: "/proc est en lecture seule." };
    const { parent, name } = splitParent(abs);
    if (!name) return { ok: false, msg: "Nom invalide." };
    const parentNode = resolveNode(this.vfs, parent);
    if (!parentNode || parentNode.type !== "dir" || !parentNode.children) {
      return { ok: false, msg: `Dossier parent introuvable : ${parent}` };
    }
    if (!canAccess(parentNode, this.currentUser, "w")) {
      return { ok: false, msg: `Permission refusée dans ${parent}.` };
    }
    if (parentNode.children[name]) return { ok: false, msg: `${abs} existe déjà.` };
    parentNode.children[name] = {
      type: "dir",
      name,
      mode: "755",
      owner: this.currentUser,
      children: {},
      updatedAt: Date.now(),
    };
    saveVfs(this.vfs);
    this.bumpIrq("IRQ14", `mkdir ${abs}`);
    this.emit();
    return { ok: true, msg: `Dossier créé : ${abs}` };
  }

  public removeNode(path: string): { ok: boolean; msg: string } {
    const abs = normalizePath(this.cwd, path);
    if (abs === "/" || abs.startsWith("/proc") || abs === "/boot") {
      return { ok: false, msg: `Suppression refusée : ${abs}` };
    }
    const { parent, name } = splitParent(abs);
    const parentNode = resolveNode(this.vfs, parent);
    if (!parentNode || !parentNode.children || !parentNode.children[name]) {
      return { ok: false, msg: `Introuvable : ${abs}` };
    }
    const target = parentNode.children[name];
    if (target.readonly || !canAccess(parentNode, this.currentUser, "w")) {
      return { ok: false, msg: `${abs} est protégé.` };
    }
    delete parentNode.children[name];
    saveVfs(this.vfs);
    this.bumpIrq("IRQ14", `rm ${abs}`);
    this.emit();
    return { ok: true, msg: `Supprimé : ${abs}` };
  }

  public chmod(path: string, octal: string): { ok: boolean; msg: string } {
    const abs = normalizePath(this.cwd, path);
    if (!/^[0-7]{3}$/.test(octal)) {
      return { ok: false, msg: "Mode octal invalide (ex: 755, 644, 600)." };
    }
    const node = resolveNode(this.vfs, abs);
    if (!node) return { ok: false, msg: `Introuvable : ${abs}` };
    if (this.currentUser !== "root" && node.owner !== this.currentUser) {
      this.log("SEC", "perm", `chmod refusé sur ${abs} (propriétaire : ${node.owner ?? "root"})`);
      this.emit();
      return { ok: false, msg: `chmod refusé : tu n'es pas propriétaire de ${abs}.` };
    }
    node.mode = octal;
    node.updatedAt = Date.now();
    saveVfs(this.vfs);
    this.log("SEC", "perm", `chmod ${octal} ${abs} (${formatMode(octal, node.type === "dir")})`);
    this.emit();
    return { ok: true, msg: `${abs} → ${octal} (${formatMode(octal, node.type === "dir")})` };
  }

  public async signFile(path: string): Promise<{ ok: boolean; msg: string; hash?: string }> {
    const abs = normalizePath(this.cwd, path);
    const node = resolveNode(this.vfs, abs);
    if (!node || node.type !== "file") {
      return { ok: false, msg: `Fichier introuvable : ${abs}` };
    }
    if (this.currentUser !== "root" && node.owner !== this.currentUser) {
      return { ok: false, msg: `Signature refusée : ${abs} appartient à ${node.owner ?? "root"}.` };
    }
    const hash = await computeSha256Hex(node.content ?? "");
    node.signed = true;
    node.sha256 = hash;
    node.updatedAt = Date.now();
    saveVfs(this.vfs);
    this.log("SEC", "gatekeeper", `Binaire signé (SHA-256) : ${abs} [${hash.slice(0, 12)}...]`);
    this.emit();
    return {
      ok: true,
      hash,
      msg: `Signé avec SHA-256 : ${abs}\nsha256: ${hash}`,
    };
  }

  public async verifyFile(path: string): Promise<{ ok: boolean; msg: string }> {
    const abs = normalizePath(this.cwd, path);
    const node = resolveNode(this.vfs, abs);
    if (!node || node.type !== "file") {
      return { ok: false, msg: `Fichier introuvable : ${abs}` };
    }
    const currentHash = await computeSha256Hex(node.content ?? "");
    if (!node.signed) {
      return {
        ok: false,
        msg: `NON SIGNÉ : ${abs}\nEmpreinte actuelle : ${currentHash}`,
      };
    }
    if (node.sha256 && node.sha256 !== currentHash) {
      return {
        ok: false,
        msg: `ALTÉRÉ : l'empreinte SHA-256 ne correspond plus à la signature !\nAttendue : ${node.sha256}\nActuelle : ${currentHash}`,
      };
    }
    return {
      ok: true,
      msg: `VALIDE : ${abs} (${node.isElf ? "ELF" : "fichier"} signé)\nsha256: ${node.sha256 ?? currentHash}`,
    };
  }

  public execElf(path: string): { ok: boolean; msg: string } {
    const abs = normalizePath(this.cwd, path);
    const node = resolveNode(this.vfs, abs);
    if (!node || node.type !== "file") {
      return { ok: false, msg: `Exécutable introuvable : ${abs}` };
    }
    if (!canAccess(node, this.currentUser, "x")) {
      this.blockedExecs += 1;
      this.log("SEC", "perm", `exec refusé (pas de bit +x) : ${abs}`);
      this.emit();
      return { ok: false, msg: `Permission refusée (+x manquant) : ${abs}` };
    }
    const content = node.content ?? "";
    if (!node.isElf && !content.startsWith("\\x7fELF")) {
      return { ok: false, msg: `Format non reconnu : ${abs} n'est pas un binaire ELF valide (en-tête \\x7fELF absent).` };
    }
    if (this.security.gatekeeperEnabled && !node.signed) {
      this.blockedExecs += 1;
      this.bumpIrq("INT 13", `Gatekeeper a bloqué l'exécution du binaire non signé : ${abs}`, "SEC");
      this.emit();
      return {
        ok: false,
        msg: `BLOQUÉ par Gatekeeper : « ${abs} » n'est pas signé.\nLance \`sign ${abs}\` pour calculer son empreinte SHA-256, puis réessaie \`exec ${abs}\`.`,
      };
    }
    const ring: PrivilegeRing = node.owner === "root" && abs === "/bin/init" ? 0 : 3;
    const proc = this.spawn(node.name, 2, 3, abs, false, ring);
    if (!proc) {
      return { ok: false, msg: `OOM : mémoire insuffisante pour lancer ${abs}.` };
    }
    return {
      ok: true,
      msg: `ELF lancé : PID ${proc.pid} (${proc.name}) · Ring ${proc.ring} · base virtuelle 0x${proc.virtBase.toString(16).toUpperCase()}${node.signed ? " · signature vérifiée" : " · NON SIGNÉ (Gatekeeper OFF)"}`,
    };
  }

  public listDir(path = this.cwd): string[] | null {
    const abs = normalizePath(this.cwd, path);
    if (abs === "/proc") {
      return ["cpuinfo", "interrupts", "meminfo", "sched", "security", "version"];
    }
    const node = resolveNode(this.vfs, abs);
    if (!node || node.type !== "dir" || !node.children) return null;
    return Object.values(node.children)
      .sort((a, b) => (a.type === b.type ? a.name.localeCompare(b.name) : a.type === "dir" ? -1 : 1))
      .map((c) => (c.type === "dir" ? `${c.name}/` : c.name));
  }

  public listDirLong(path = this.cwd): string[] | null {
    const abs = normalizePath(this.cwd, path);
    if (abs === "/proc") {
      return ["cpuinfo", "interrupts", "meminfo", "sched", "security", "version"].map(
        (n) => `-r--r--r--  root  kernel  ${n}`
      );
    }
    const node = resolveNode(this.vfs, abs);
    if (!node || node.type !== "dir" || !node.children) return null;
    return Object.values(node.children)
      .sort((a, b) => (a.type === b.type ? a.name.localeCompare(b.name) : a.type === "dir" ? -1 : 1))
      .map((c) => {
        const perm = formatMode(c.mode ?? (c.type === "dir" ? "755" : "644"), c.type === "dir");
        const owner = (c.owner ?? "root").padEnd(5);
        const badge = c.isElf ? (c.signed ? "[ELF✓]" : "[ELF!]") : "      ";
        const suffix = c.type === "dir" ? "/" : "";
        return `${perm}  ${owner}  ${badge}  ${c.name}${suffix}`;
      });
  }

  public async runCommandAsync(
    rawInput: string
  ): Promise<{ output: string; isError?: boolean; clear?: boolean }> {
    const trimmed = rawInput.trim();
    const tokens = trimmed.split(/\s+/);
    const cmd = (tokens[0] || "").toLowerCase();
    const args = tokens.slice(1);
    if (cmd === "sign") {
      this.bumpIrq("IRQ1");
      if (!args[0]) return { output: "Usage : sign <chemin>", isError: true };
      const res = await this.signFile(args[0]);
      return { output: res.msg, isError: !res.ok };
    }
    if (cmd === "verify") {
      this.bumpIrq("IRQ1");
      if (!args[0]) return { output: "Usage : verify <chemin>", isError: true };
      const res = await this.verifyFile(args[0]);
      return { output: res.msg, isError: !res.ok };
    }
    return this.runCommand(rawInput);
  }

  public runCommand(rawInput: string): { output: string; isError?: boolean; clear?: boolean } {
    this.bumpIrq("IRQ1");
    const trimmed = rawInput.trim();
    if (!trimmed) return { output: "" };

    const pipeParts = trimmed.split("|").map((s) => s.trim());
    const mainCmd = pipeParts[0];
    const res = this.execSingleCommand(mainCmd);
    if (res.clear || res.isError || pipeParts.length === 1) return res;

    let out = res.output;
    for (let i = 1; i < pipeParts.length; i++) {
      const pArgs = pipeParts[i].split(/\s+/);
      if (pArgs[0] === "grep" && pArgs[1]) {
        const needle = pArgs.slice(1).join(" ").toLowerCase();
        out = out
          .split("\n")
          .filter((l) => l.toLowerCase().includes(needle))
          .join("\n");
      } else {
        return {
          output: `Pipe non supporté : ${pArgs[0]} (essaie \`| grep texte\`)`,
          isError: true,
        };
      }
    }
    return { output: out };
  }

  private execSingleCommand(line: string): { output: string; isError?: boolean; clear?: boolean } {
    const tokens = line.split(/\s+/);
    const cmd = tokens[0].toLowerCase();
    const args = tokens.slice(1);

    switch (cmd) {
      case "help":
        return {
          output: [
            "Commandes noyau CaillouOS 0.5.0 :",
            "  Système   : help, uname, whoami, su [lockss|root], dmesg, irq [IRQ0|IRQ1|IRQ14|INT13|INT14], reboot, clear",
            "  Fichiers  : pwd, ls [-l] [dir], cd <dir>, tree, stat <f>, cat <f>, mkdir <d>, touch <f>, write <f> <txt>, chmod <oct> <f>, rm <path>",
            "  Sécurité  : exec <elf>, sign <f>, verify <f>, ring3 [outb|cli|cr3|wx], sec [statut]",
            "  Noyau     : ps, spawn <nom> [prio 1-5] [pages], kill <pid>, nice <pid> <prio>, mutex [on|off], sched [pause|run|step|q <n>]",
            "  Mémoire   : mem, alloc <pages>, free",
            "  Matériel  : pci, net, ifconfig, ping <host>",
            "  Astuce    : pipe simple supporté, ex: cat /proc/meminfo | grep WX",
          ].join("\n"),
        };
      case "uname":
        return { output: "CaillouOS 0.5.0 x86_virt Multiboot2 + Défense en profondeur (Ring 0/3, W^X, ASLR)" };
      case "whoami":
        return {
          output:
            this.currentUser === "root"
              ? "root (uid=0, privilèges Ring 0)"
              : "lockss (uid=1000, groupe=kernel-dev, isolation Ring 3)",
        };
      case "su": {
        const target = (args[0] || (this.currentUser === "root" ? "lockss" : "root")).toLowerCase();
        if (target !== "lockss" && target !== "root") {
          return { output: "Usage : su [lockss|root]", isError: true };
        }
        return { output: this.switchUser(target).msg };
      }
      case "pwd":
        return { output: this.cwd };
      case "clear":
        return { output: "", clear: true };
      case "reboot":
        this.reboot(args[0] === "--wipe");
        return {
          output: args[0] === "--wipe" ? "Redémarrage + VFS réinitialisé." : "Noyau redémarré (VFS conservé).",
        };
      case "ls": {
        const isLong = args[0] === "-l" || args[0] === "-la";
        const dir = isLong ? args[1] || this.cwd : args[0] || this.cwd;
        const list = isLong ? this.listDirLong(dir) : this.listDir(dir);
        if (!list) return { output: `Dossier introuvable : ${dir}`, isError: true };
        return { output: list.length ? list.join(isLong ? "\n" : "  ") : "(vide)" };
      }
      case "cd": {
        const target = args[0] || "/home/lockss";
        const abs = normalizePath(this.cwd, target);
        if (abs === "/proc") {
          this.cwd = abs;
          this.emit();
          return { output: "" };
        }
        const node = resolveNode(this.vfs, abs);
        if (!node || node.type !== "dir") {
          return { output: `cd : dossier introuvable : ${target}`, isError: true };
        }
        this.cwd = abs;
        this.emit();
        return { output: "" };
      }
      case "tree": {
        const node = resolveNode(this.vfs, args[0] || this.cwd);
        if (!node) return { output: `Introuvable : ${args[0]}`, isError: true };
        return { output: listTreeLines(node).join("\n") };
      }
      case "stat": {
        if (!args[0]) return { output: "Usage : stat <chemin>", isError: true };
        const abs = normalizePath(this.cwd, args[0]);
        const node = resolveNode(this.vfs, abs);
        if (!node) return { output: `Introuvable : ${abs}`, isError: true };
        return {
          output: [
            `Chemin    : ${abs}`,
            `Type      : ${node.type}${node.isElf ? " (ELF64)" : ""}`,
            `Mode      : ${node.mode ?? "644"} (${formatMode(node.mode, node.type === "dir")})`,
            `Owner     : ${node.owner ?? "root"}`,
            `Signature : ${node.isElf ? (node.signed ? "SIGNÉ (Gatekeeper OK)" : "NON SIGNÉ") : "n/a"}`,
            node.sha256 ? `SHA-256   : ${node.sha256}` : null,
            `Taille    : ${(node.content ?? "").length} octets`,
          ]
            .filter(Boolean)
            .join("\n"),
        };
      }
      case "chmod": {
        if (args.length < 2) return { output: "Usage : chmod <octal> <chemin>", isError: true };
        const res = this.chmod(args[1], args[0]);
        return { output: res.msg, isError: !res.ok };
      }
      case "cat": {
        if (!args[0]) return { output: "Usage : cat <fichier>", isError: true };
        const res = this.readFile(args[0]);
        return { output: res.content.replace(/\n$/, ""), isError: !res.ok };
      }
      case "mkdir": {
        if (!args[0]) return { output: "Usage : mkdir <dossier>", isError: true };
        const res = this.makeDir(args[0]);
        return { output: res.msg, isError: !res.ok };
      }
      case "touch": {
        if (!args[0]) return { output: "Usage : touch <fichier>", isError: true };
        const existing = resolveNode(this.vfs, normalizePath(this.cwd, args[0]));
        if (existing) return { output: "" };
        const res = this.writeFile(args[0], "");
        return { output: res.msg, isError: !res.ok };
      }
      case "write": {
        if (args.length < 2) return { output: "Usage : write <fichier> <texte>", isError: true };
        const res = this.writeFile(args[0], args.slice(1).join(" ") + "\n");
        return { output: res.msg, isError: !res.ok };
      }
      case "echo": {
        const gtIdx = args.indexOf(">");
        if (gtIdx > -1 && args[gtIdx + 1]) {
          const text = args.slice(0, gtIdx).join(" ") + "\n";
          const res = this.writeFile(args[gtIdx + 1], text);
          return { output: res.ok ? "" : res.msg, isError: !res.ok };
        }
        return { output: args.join(" ") };
      }
      case "rm": {
        if (!args[0]) return { output: "Usage : rm <chemin>", isError: true };
        const res = this.removeNode(args[0]);
        return { output: res.msg, isError: !res.ok };
      }
      case "exec": {
        if (!args[0]) return { output: "Usage : exec <binaire-elf>", isError: true };
        const res = this.execElf(args[0]);
        return { output: res.msg, isError: !res.ok };
      }
      case "ring3": {
        const action = (args[0] || "outb").toLowerCase();
        const res = this.testRing3Violation(action);
        return { output: res.msg, isError: !res.ok };
      }
      case "sec":
        return { output: this.getProcFileContent("security")?.trim() || "" };
      case "mutex": {
        const mode = (args[0] || "on").toLowerCase();
        const useMutex = mode !== "off";
        const r = this.runMutexTest(useMutex);
        return {
          output: useMutex
            ? `Mutex ON : compteur exact ${r.actual}/${r.expected} (0 perte).`
            : `Mutex OFF (race condition) : compteur ${r.actual}/${r.expected} → ${r.lostUpdates} mises à jour perdues !`,
          isError: !useMutex && r.lostUpdates > 0,
        };
      }
      case "pci":
        return {
          output: [
            "SLOT      ID         CLASSE       NOM                        PILOTE        ÉTAT",
            ...this.pciDevices.map(
              (d) =>
                `${d.slot}   ${d.vendorId}:${d.deviceId}  ${d.className.padEnd(11)}  ${d.name.padEnd(25)}  ${d.driver.padEnd(12)}  ${d.status}`
            ),
          ].join("\n"),
        };
      case "net":
      case "ifconfig":
        return {
          output: [
            "eth0: Intel PRO/1000 (e1000-tcpip)  UP BROADCAST",
            "  inet  10.0.2.15/24  gateway 10.0.2.2  dns 1.1.1.1",
            `  firewall : ${this.security.firewallEnabled ? "ACTIF (DROP inbound non sollicité)" : "DÉSACTIVÉ"}`,
            "lo:   127.0.0.1/8  UP LOOPBACK",
          ].join("\n"),
        };
      case "ping": {
        const host = args[0] || "10.0.2.2";
        return {
          output: [
            `PING ${host} (simulation pile TCP/IP locale — aucun trafic réel) :`,
            `64 octets de ${host} : icmp_seq=1 ttl=64 temps=0.4 ms`,
            `64 octets de ${host} : icmp_seq=2 ttl=64 temps=0.3 ms`,
            `Pare-feu entrant : ${this.security.firewallEnabled ? "paquets entrants non sollicités bloqués" : "ouvert"}`,
          ].join("\n"),
        };
      }
      case "ps": {
        const header = "PID  R  NOM             ÉTAT      PRIO  PAGES  ASLR BASE   TICKS";
        const rows = this.processes.map(
          (p) =>
            `${String(p.pid).padEnd(4)} ${p.ring}  ${p.name.padEnd(15)} ${p.state.padEnd(9)} ${String(p.priority).padEnd(5)} ${String(p.memoryFrames).padEnd(6)} 0x${p.virtBase.toString(16).toUpperCase().padStart(8, "0")}  ${p.ticks}`
        );
        return { output: [header, ...rows].join("\n") };
      }
      case "spawn": {
        const name = args[0] || `worker-${this.nextPid}`;
        const prio = args[1] ? Number(args[1]) : 3;
        const pages = args[2] ? Math.max(1, Math.min(16, Number(args[2]))) : 3;
        const proc = this.spawn(name, prio, pages, `/bin/${name}`, false, 3);
        if (!proc) return { output: "Échec spawn : mémoire insuffisante (Page Fault).", isError: true };
        return {
          output: `Processus démarré : PID ${proc.pid} (${proc.name}, Ring 3, ${proc.memoryFrames} pages, ASLR 0x${proc.virtBase.toString(16).toUpperCase()})`,
        };
      }
      case "kill": {
        const pid = Number(args[0]);
        if (!pid) return { output: "Usage : kill <pid>", isError: true };
        const ok = this.kill(pid);
        return {
          output: ok ? `PID ${pid} terminé et pages libérées.` : `Impossible de terminer PID ${pid}.`,
          isError: !ok,
        };
      }
      case "nice": {
        const pid = Number(args[0]);
        const prio = Number(args[1]);
        if (!pid || !prio) return { output: "Usage : nice <pid> <1-5>", isError: true };
        const ok = this.setPriority(pid, prio);
        return {
          output: ok ? `PID ${pid} priorité → ${Math.max(1, Math.min(5, prio))}` : `PID introuvable : ${pid}`,
          isError: !ok,
        };
      }
      case "sched": {
        const sub = (args[0] || "").toLowerCase();
        if (sub === "pause") { this.setRunning(false); return { output: "Ordonnanceur en pause." }; }
        if (sub === "run") { this.setRunning(true); return { output: "Ordonnanceur actif." }; }
        if (sub === "step") { this.step(false); return { output: `Avancé au tick #${this.tickCount} (PID actif : ${this.activePid ?? "idle"}).` }; }
        if (sub === "q" && args[1]) { this.setQuantum(Number(args[1])); return { output: `Quantum fixé à ${this.quantumSize} ticks.` }; }
        return { output: `Ordonnanceur : ${this.running ? "ACTIF" : "PAUSE"} · tick #${this.tickCount} · quantum=${this.quantumSize} · PID actif=${this.activePid ?? "idle"} · switches=${this.contextSwitches}` };
      }
      case "mem":
        return { output: this.getProcFileContent("meminfo")?.trim() || "" };
      case "alloc": {
        const n = Math.max(1, Math.min(32, Number(args[0]) || 4));
        const res = this.allocManualHeap(n);
        return { output: res.msg, isError: !res.ok };
      }
      case "free": {
        const res = this.freeManualHeap();
        return { output: res.msg, isError: !res.ok };
      }
      case "irq": {
        const arg = (args[0] || "").toUpperCase();
        if (arg) {
          const map: Record<string, string> = {
            IRQ0: "IRQ0",
            TIMER: "IRQ0",
            IRQ1: "IRQ1",
            KBD: "IRQ1",
            IRQ14: "IRQ14",
            DISK: "IRQ14",
            SYSCALL: "INT 0x80",
            INT13: "INT 13",
            GP: "INT 13",
            INT14: "INT 14",
            FAULT: "INT 14",
          };
          const vec = map[arg];
          if (!vec) {
            return {
              output: `Vecteur inconnu : ${arg} (IRQ0, IRQ1, IRQ14, SYSCALL, INT13, INT14)`,
              isError: true,
            };
          }
          this.triggerIrq(vec);
          return { output: `Interruption ${vec} déclenchée.` };
        }
        return { output: this.getProcFileContent("interrupts")?.trim() || "" };
      }
      case "dmesg": {
        const count = Math.min(30, Number(args[0]) || 16);
        return {
          output: this.logs
            .slice(0, count)
            .reverse()
            .map((l) => `[t=${String(l.tick).padStart(4)}] ${l.level.padEnd(7)} ${l.subsystem}: ${l.message}`)
            .join("\n"),
        };
      }
      default:
        return { output: `Commande inconnue : ${cmd} (tape \`help\`)`, isError: true };
    }
  }

  public snapshot(): KernelSnapshot {
    const usedFrames = this.frames.filter((f) => f.pid !== null).length;
    const freeFrames = TOTAL_FRAMES - usedFrames;

    let freeBlocks = 0;
    let inFree = false;
    for (const f of this.frames) {
      if (f.pid === null && !inFree) {
        freeBlocks += 1;
        inFree = true;
      } else if (f.pid !== null) {
        inFree = false;
      }
    }
    const fragmentationPct =
      freeFrames === 0 ? 0 : Math.round(((freeBlocks - 1) / Math.max(1, freeBlocks)) * 100);

    return {
      tick: this.tickCount,
      uptimeSec: Math.round(this.tickCount * 0.65),
      running: this.running,
      quantumSize: this.quantumSize,
      activePid: this.activePid,
      currentUser: this.currentUser,
      currentRing: this.currentRing,
      contextSwitches: this.contextSwitches,
      syscallCount: this.syscallCount,
      pageFaults: this.pageFaults,
      gpFaults: this.gpFaults,
      blockedExecs: this.blockedExecs,
      totalFrames: TOTAL_FRAMES,
      freeFrames,
      usedFrames,
      fragmentationPct,
      processes: this.processes.map((p) => ({ ...p })),
      frames: this.frames.map((f) => ({ ...f })),
      irqs: this.irqs.map((i) => ({ ...i })),
      logs: this.logs.slice(0, 80).map((l) => ({ ...l })),
      pciDevices: this.pciDevices.map((d) => ({ ...d })),
      security: { ...this.security },
      lastMutexTest: this.lastMutexTest ? { ...this.lastMutexTest } : null,
      cwd: this.cwd,
    };
  }
}
