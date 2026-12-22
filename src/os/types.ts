export type ProcState = "RUNNING" | "READY" | "SLEEPING" | "BLOCKED" | "ZOMBIE";
export type PrivilegeRing = 0 | 3;

export interface ProcessInfo {
  pid: number;
  name: string;
  state: ProcState;
  ring: PrivilegeRing;
  priority: number; // 1 (haute) .. 5 (basse)
  ticks: number;
  quantumLeft: number;
  memoryFrames: number;
  virtBase: number; // adresse virtuelle (ASLR)
  color: string;
  command: string;
  sleepUntilTick: number;
  createdAtTick: number;
}

export interface MemoryFrame {
  index: number;
  address: number; // 0x00100000 + index * 0x1000
  pid: number | null; // null = libre
  label: string;
  kind: "kernel" | "process" | "heap" | "free";
  flags: "R--" | "RW-" | "R-X"; // politique W^X
  color: string;
}

export interface IrqVector {
  vector: string;
  name: string;
  description: string;
  count: number;
  lastTick: number | null;
}

export interface KernelLogEntry {
  id: number;
  tick: number;
  level: "INFO" | "IRQ" | "WARN" | "FAULT" | "SYSCALL" | "SEC";
  subsystem: string;
  message: string;
}

export interface VfsNode {
  type: "dir" | "file";
  name: string;
  content?: string;
  readonly?: boolean;
  mode?: string; // POSIX octal ex: "755", "644", "600"
  owner?: "root" | "lockss";
  isElf?: boolean;
  signed?: boolean;
  sha256?: string;
  children?: Record<string, VfsNode>;
  updatedAt: number;
}

export interface PciDevice {
  slot: string;
  vendorId: string;
  deviceId: string;
  className: string;
  name: string;
  driver: string;
  status: "ACTIVE" | "READY" | "NO_DRIVER";
}

export interface MutexTestResult {
  usedMutex: boolean;
  expected: number;
  actual: number;
  lostUpdates: number;
  ranAtTick: number;
}

export interface SecurityPolicy {
  enforceRing3: boolean;
  gatekeeperEnabled: boolean;
  enforceWx: boolean;
  aslrEnabled: boolean;
  firewallEnabled: boolean;
}

export interface KernelSnapshot {
  tick: number;
  uptimeSec: number;
  running: boolean;
  quantumSize: number;
  activePid: number | null;
  currentUser: "lockss" | "root";
  currentRing: PrivilegeRing;
  contextSwitches: number;
  syscallCount: number;
  pageFaults: number;
  gpFaults: number;
  blockedExecs: number;
  totalFrames: number;
  freeFrames: number;
  usedFrames: number;
  fragmentationPct: number;
  processes: ProcessInfo[];
  frames: MemoryFrame[];
  irqs: IrqVector[];
  logs: KernelLogEntry[];
  pciDevices: PciDevice[];
  security: SecurityPolicy;
  lastMutexTest: MutexTestResult | null;
  cwd: string;
}

export interface TerminalLine {
  id: number;
  kind: "cmd" | "out" | "err" | "sys";
  text: string;
  prompt?: string;
}
