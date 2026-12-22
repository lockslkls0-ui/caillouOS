import { useEffect, useRef, useState } from "react";
import {
  Cpu,
  FolderTree,
  HardDrive,
  MemoryStick,
  Pause,
  Play,
  RotateCcw,
  ShieldCheck,
  StepForward,
  Terminal,
  Zap,
} from "lucide-react";
import { ArchitectureSecurityView, type NavTarget } from "./components/ArchitectureSecurityView";
import { BareMetalView } from "./components/BareMetalView";
import { BootScreen } from "./components/BootScreen";
import { FilesView } from "./components/FilesView";
import { InterruptsView } from "./components/InterruptsView";
import { MemoryView } from "./components/MemoryView";
import { SchedulerView } from "./components/SchedulerView";
import { TerminalView } from "./components/TerminalView";
import { CaillouKernel } from "./os/kernel";
import type { KernelSnapshot, SecurityPolicy, TerminalLine } from "./os/types";

const NAV_ITEMS: { id: NavTarget; label: string; icon: typeof Terminal }[] = [
  { id: "architecture", label: "Architecture & Sécurité", icon: ShieldCheck },
  { id: "terminal", label: "Terminal", icon: Terminal },
  { id: "scheduler", label: "Ordonnanceur", icon: Cpu },
  { id: "memory", label: "Mémoire (4 Ko)", icon: MemoryStick },
  { id: "files", label: "Fichiers (VFS)", icon: FolderTree },
  { id: "interrupts", label: "Interruptions", icon: Zap },
  { id: "baremetal", label: "Kit Bare-Metal", icon: HardDrive },
];

export default function App() {
  const kernelRef = useRef<CaillouKernel | null>(null);
  const nextLineId = useRef(1);
  const [booting, setBooting] = useState(true);
  const [snap, setSnap] = useState<KernelSnapshot | null>(null);
  const [section, setSection] = useState<NavTarget>("architecture");
  const [termLines, setTermLines] = useState<TerminalLine[]>([
    {
      id: 0,
      kind: "sys",
      text: "CaillouOS 0.5.0 prêt — 6 briques + défense en profondeur (Ring 0/3, Gatekeeper SHA-256, W^X, ASLR, POSIX, Mutex).\nClique une commande ci-dessus ou tape `help`. Le vrai noyau C/ASM bootable dans QEMU est dans « Kit Bare-Metal ».",
    },
  ]);

  useEffect(() => {
    const kernel = new CaillouKernel();
    kernelRef.current = kernel;
    const unsub = kernel.subscribe((next) => setSnap(next));
    return () => {
      unsub();
      kernel.dispose();
      kernelRef.current = null;
    };
  }, []);

  const pushTerm = (entry: Omit<TerminalLine, "id">) => {
    setTermLines((prev) => [...prev.slice(-180), { ...entry, id: nextLineId.current++ }]);
  };

  const handleRunCmd = async (cmd: string) => {
    const k = kernelRef.current;
    if (!k || !snap) return;
    const prefix = snap.currentUser === "root" ? "#" : "$";
    const prompt = `${prefix}${snap.cwd}`;
    const res = await k.runCommandAsync(cmd);
    if (res.clear) {
      setTermLines([]);
      return;
    }
    pushTerm({ kind: "cmd", text: cmd, prompt });
    if (res.output) {
      pushTerm({ kind: res.isError ? "err" : "out", text: res.output });
    }
  };

  const handleTogglePolicy = (key: keyof SecurityPolicy) => {
    const k = kernelRef.current;
    if (!k || !snap) return;
    k.setSecurityPolicy({ [key]: !snap.security[key] });
  };

  const handleReboot = () => {
    kernelRef.current?.reboot(false);
    setBooting(true);
    pushTerm({ kind: "sys", text: "Noyau redémarré (fichiers VFS conservés)." });
  };

  if (!snap) return null;

  return (
    <div className="h-screen w-screen overflow-hidden bg-[#0c0f14] text-slate-100 flex flex-col">
      {booting && <BootScreen onDone={() => setBooting(false)} />}

      {/* Clean 3-zone header */}
      <header className="h-14 shrink-0 border-b border-[#232c3a] bg-[#0f131b] px-4 md:px-6 flex items-center justify-between gap-4">
        <div className="flex items-center gap-3 min-w-0">
          <span className="text-base font-bold tracking-tight text-slate-50 whitespace-nowrap shrink-0">
            CaillouOS Kernel
          </span>
          <span className="hidden sm:inline text-xs font-mono text-slate-400 tabular-nums whitespace-nowrap">
            tick #{snap.tick} · {snap.currentUser} (R{snap.currentRing}) · {snap.usedFrames}/{snap.totalFrames} pages
          </span>
        </div>

        <div className="flex items-center gap-2 shrink-0">
          <button
            type="button"
            onClick={() => kernelRef.current?.switchUser(snap.currentUser === "root" ? "lockss" : "root")}
            className={`hidden md:inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg border text-xs font-mono cursor-pointer whitespace-nowrap transition-colors ${
              snap.currentUser === "root"
                ? "border-amber-400/50 bg-amber-500/15 text-amber-200 hover:bg-amber-500/25"
                : "border-[#2c384a] text-emerald-300 hover:bg-[#1a2230]"
            }`}
          >
            {snap.currentUser} · R{snap.currentRing}
          </button>
          <button
            type="button"
            onClick={() => kernelRef.current?.setRunning(!snap.running)}
            className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-xs font-medium text-slate-200 cursor-pointer whitespace-nowrap"
          >
            {snap.running ? <Pause className="w-3.5 h-3.5 text-amber-300" /> : <Play className="w-3.5 h-3.5 text-emerald-400" />}
            {snap.running ? "Pause" : "Reprendre"}
          </button>
          <button
            type="button"
            onClick={() => kernelRef.current?.step(false)}
            className="hidden sm:inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-xs font-medium text-slate-200 cursor-pointer whitespace-nowrap"
          >
            <StepForward className="w-3.5 h-3.5 text-sky-400" />
            Step
          </button>
          <button
            type="button"
            onClick={handleReboot}
            className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg bg-[#1d2635] hover:bg-[#263245] text-xs font-medium text-slate-100 cursor-pointer whitespace-nowrap"
          >
            <RotateCcw className="w-3.5 h-3.5" />
            Reboot
          </button>
        </div>
      </header>

      {/* Body: Sidebar + Active Workspace */}
      <div className="flex-1 min-h-0 flex flex-col md:flex-row">
        <nav className="md:w-60 shrink-0 border-b md:border-b-0 md:border-r border-[#232c3a] bg-[#0f131b] p-2.5 md:p-4 flex md:flex-col gap-1 overflow-x-auto md:overflow-y-auto os-scroll">
          {NAV_ITEMS.map(({ id, label, icon: Icon }) => {
            const active = section === id;
            return (
              <button
                key={id}
                type="button"
                onClick={() => setSection(id)}
                className={`flex items-center gap-2.5 px-3 py-2 rounded-lg text-xs font-medium whitespace-nowrap shrink-0 transition-colors cursor-pointer ${
                  active
                    ? "bg-[#1a2433] text-sky-300"
                    : "text-slate-400 hover:text-slate-100 hover:bg-[#161c27]"
                }`}
              >
                <Icon className="w-4 h-4 shrink-0" />
                {label}
              </button>
            );
          })}

          <div className="hidden md:block mt-auto pt-4 border-t border-[#232c3a] text-[11px] text-slate-500 space-y-1 tabular-nums">
            <p>Syscalls : {snap.syscallCount}</p>
            <p>#GP bloqués : {snap.gpFaults}</p>
            <p>Page faults : {snap.pageFaults}</p>
            <p>Exec bloqués : {snap.blockedExecs}</p>
          </div>
        </nav>

        <main className="flex-1 min-h-0 overflow-y-auto os-scroll p-4 md:p-6">
          {section === "architecture" && (
            <ArchitectureSecurityView
              snap={snap}
              onTogglePolicy={handleTogglePolicy}
              onSwitchUser={(u) => kernelRef.current?.switchUser(u)}
              onTestRing3={(action) => kernelRef.current!.testRing3Violation(action)}
              onExecElf={(path) => kernelRef.current!.execElf(path)}
              onSignFile={(path) => kernelRef.current!.signFile(path)}
              onNavigate={setSection}
            />
          )}

          {section === "terminal" && (
            <div className="h-full min-h-[420px]">
              <TerminalView
                cwd={snap.cwd}
                currentUser={snap.currentUser}
                lines={termLines}
                onRun={handleRunCmd}
              />
            </div>
          )}

          {section === "scheduler" && (
            <SchedulerView
              snap={snap}
              onToggleRun={() => kernelRef.current?.setRunning(!snap.running)}
              onStep={() => kernelRef.current?.step(false)}
              onSetQuantum={(q) => kernelRef.current?.setQuantum(q)}
              onSpawn={(name, prio, pages) => {
                const res = kernelRef.current?.spawn(name, prio, pages);
                if (!res) {
                  pushTerm({ kind: "err", text: `OOM : impossible de lancer ${name}` });
                }
              }}
              onKill={(pid) => kernelRef.current?.kill(pid)}
              onSetPriority={(pid, prio) => kernelRef.current?.setPriority(pid, prio)}
              onRunMutexTest={(useMutex) => kernelRef.current?.runMutexTest(useMutex)}
            />
          )}

          {section === "memory" && (
            <MemoryView
              snap={snap}
              onAlloc={(count) => kernelRef.current?.allocManualHeap(count)}
              onFreeHeap={() => kernelRef.current?.freeManualHeap()}
              onFault={() => kernelRef.current?.triggerIrq("INT 14")}
            />
          )}

          {section === "files" && (
            <FilesView
              kernel={kernelRef.current!}
              tick={snap.tick}
              currentUser={snap.currentUser}
            />
          )}

          {section === "interrupts" && (
            <InterruptsView
              snap={snap}
              onTrigger={(vec) => kernelRef.current?.triggerIrq(vec)}
            />
          )}

          {section === "baremetal" && <BareMetalView />}
        </main>
      </div>
    </div>
  );
}
