import { useState } from "react";
import {
  ArrowRight,
  Lock,
  Play,
  ShieldAlert,
  ShieldCheck,
  Terminal,
  Unlock,
} from "lucide-react";
import type { KernelSnapshot, SecurityPolicy } from "../os/types";

export type NavTarget =
  | "terminal"
  | "scheduler"
  | "memory"
  | "files"
  | "interrupts"
  | "baremetal"
  | "architecture";

interface ArchitectureSecurityViewProps {
  snap: KernelSnapshot;
  onTogglePolicy: (key: keyof SecurityPolicy) => void;
  onSwitchUser: (user: "lockss" | "root") => void;
  onTestRing3: (action: "outb" | "cli" | "cr3" | "wx") => { ok: boolean; msg: string };
  onExecElf: (path: string) => { ok: boolean; msg: string };
  onSignFile: (path: string) => Promise<{ ok: boolean; msg: string }>;
  onNavigate: (tab: NavTarget) => void;
}

const POLICY_ITEMS: {
  key: keyof SecurityPolicy;
  title: string;
  desc: string;
}[] = [
  {
    key: "enforceRing3",
    title: "Isolation Ring 0 / Ring 3",
    desc: "Bloque outb, cli et mov cr3 depuis l'espace utilisateur (INT 13 #GP).",
  },
  {
    key: "gatekeeperEnabled",
    title: "Gatekeeper (ELF signés SHA-256)",
    desc: "Refuse tout exécutable non signé ou modifié après signature.",
  },
  {
    key: "enforceWx",
    title: "Mémoire W^X (Write XOR Execute)",
    desc: "Une page mémoire est soit modifiable (RW-), soit exécutable (R-X), jamais les deux.",
  },
  {
    key: "aslrEnabled",
    title: "ASLR (adresses aléatoires)",
    desc: "Randomise la base virtuelle des nouveaux processus pour freiner les exploits.",
  },
  {
    key: "firewallEnabled",
    title: "Pare-feu entrant fermé",
    desc: "Bloque par défaut les connexions réseau entrantes non sollicitées.",
  },
];

const PILLARS: {
  num: string;
  title: string;
  status: "Actif (lab)" | "Squelette QEMU" | "Actif + QEMU";
  items: string[];
  target: NavTarget;
  cta: string;
}[] = [
  {
    num: "01",
    title: "Démarrage (Boot & ACPI)",
    status: "Actif + QEMU",
    items: [
      "Bootloader Multiboot2 (boot.s) + GRUB ISO",
      "Carte RAM et détection matérielle PCI/ACPI",
      "Point d'entrée 32 bits vers kmain()",
    ],
    target: "baremetal",
    cta: "Voir boot.s",
  },
  {
    num: "02",
    title: "Cœur du noyau (Kernel Core)",
    status: "Actif + QEMU",
    items: [
      "GDT Ring 0/3 + IDT (INT 13 #GP, INT 14 #PF, INT 0x80)",
      "PMM 4 Ko, W^X, ASLR et allocateur Heap",
      "Ordonnanceur Round-Robin + test Mutex / race condition",
    ],
    target: "scheduler",
    cta: "Tester l'ordonnanceur",
  },
  {
    num: "03",
    title: "Pilotes matériels (Drivers)",
    status: "Actif (lab)",
    items: [
      "Horloge PIT (IRQ0), clavier PS/2 (IRQ1), COM1",
      "VGA texte 80x25 / Framebuffer linéaire",
      "Énumération PCI (AHCI, Intel e1000, xHCI USB, HDA)",
    ],
    target: "interrupts",
    cta: "Voir IDT & dmesg",
  },
  {
    num: "04",
    title: "Stockage & Fichiers (VFS)",
    status: "Actif (lab)",
    items: [
      "VFS persistant + pseudo-système /proc en direct",
      "Permissions POSIX (chmod, owner root/lockss)",
      "Chargeur d'exécutables ELF + empreinte SHA-256",
    ],
    target: "files",
    cta: "Ouvrir le VFS",
  },
  {
    num: "05",
    title: "Sécurité & Réseau",
    status: "Actif (lab)",
    items: [
      "Moindre privilège (session lockss par défaut vs root)",
      "Gatekeeper ELF, W^X, ASLR et blocage #GP",
      "Pile TCP/IP simulée + pare-feu entrant fermé",
    ],
    target: "terminal",
    cta: "Tester pci / net",
  },
  {
    num: "06",
    title: "Espace utilisateur (Userland)",
    status: "Actif (lab)",
    items: [
      "Shell interactif (pipes grep, stat, chmod, exec)",
      "Processus système init, shell, compositor en Ring 3",
      "Prêt pour mode console jeux (ELF signés)",
    ],
    target: "terminal",
    cta: "Ouvrir le terminal",
  },
];

export function ArchitectureSecurityView({
  snap,
  onTogglePolicy,
  onSwitchUser,
  onTestRing3,
  onExecElf,
  onSignFile,
  onNavigate,
}: ArchitectureSecurityViewProps) {
  const [feedback, setFeedback] = useState<{ ok: boolean; msg: string } | null>(null);

  const runAction = (res: { ok: boolean; msg: string }) => {
    setFeedback(res);
  };

  const handleSignSuspect = async () => {
    const res = await onSignFile("/home/lockss/suspect");
    setFeedback(res);
  };

  return (
    <div className="space-y-6">
      {/* KPI row */}
      <div className="grid grid-cols-2 lg:grid-cols-4 gap-4 border-b border-[#232c3a] pb-5 tabular-nums">
        <div>
          <p className="text-xs text-slate-400">Contexte actif</p>
          <p
            className={`text-2xl font-semibold mt-1 ${
              snap.currentRing === 0 ? "text-amber-300" : "text-emerald-400"
            }`}
          >
            Ring {snap.currentRing}
          </p>
          <p className="text-xs text-slate-500">
            Session : {snap.currentUser} ({snap.currentUser === "root" ? "uid=0" : "uid=1000"})
          </p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Violations #GP (INT 13)</p>
          <p className="text-2xl font-semibold text-rose-400 mt-1">{snap.gpFaults}</p>
          <p className="text-xs text-slate-500">Instructions interdites interceptées</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Exécutions bloquées</p>
          <p className="text-2xl font-semibold text-sky-400 mt-1">{snap.blockedExecs}</p>
          <p className="text-xs text-slate-500">Gatekeeper, +x, W^X ou Ring 0</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Périphériques PCI</p>
          <p className="text-2xl font-semibold text-slate-100 mt-1">{snap.pciDevices.length}</p>
          <p className="text-xs text-slate-500">
            {snap.pciDevices.filter((d) => d.status === "ACTIVE").length} pilotes actifs
          </p>
        </div>
      </div>

      {/* Honest security note */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl px-4 py-3 text-xs text-slate-300 leading-relaxed">
        <span className="font-semibold text-slate-100">Défense en profondeur (modèle Linux / macOS) : </span>
        aucun OS réel ne peut promettre « zéro faille pour toujours ». La protection repose sur
        l’empilement de barrières indépendantes que tu peux activer, désactiver et tester ici en direct.
      </div>

      {/* Interactive Security Controls + Live Tests */}
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 items-start">
        <div className="lg:col-span-7 bg-[#121720] border border-[#232c3a] rounded-xl divide-y divide-[#1e2633]">
          <div className="px-4 py-3 flex items-center justify-between gap-3">
            <h3 className="text-sm font-semibold text-slate-100">Barrières actives du noyau</h3>
            <button
              type="button"
              onClick={() => onSwitchUser(snap.currentUser === "root" ? "lockss" : "root")}
              className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg border border-[#2c384a] hover:bg-[#1b2433] text-xs font-medium text-slate-200 cursor-pointer transition-colors"
            >
              {snap.currentUser === "root" ? (
                <>
                  <Unlock className="w-3.5 h-3.5 text-amber-300" />
                  Repasser lockss (Ring 3)
                </>
              ) : (
                <>
                  <Lock className="w-3.5 h-3.5 text-emerald-400" />
                  Passer root (Ring 0)
                </>
              )}
            </button>
          </div>
          {POLICY_ITEMS.map((item) => {
            const enabled = snap.security[item.key];
            return (
              <div
                key={item.key}
                className="px-4 py-3 flex items-center justify-between gap-4 hover:bg-[#161c27] transition-colors"
              >
                <div className="min-w-0">
                  <p className="text-xs font-semibold text-slate-100">{item.title}</p>
                  <p className="text-[11px] text-slate-400 mt-0.5">{item.desc}</p>
                </div>
                <button
                  type="button"
                  onClick={() => onTogglePolicy(item.key)}
                  className={`px-3 py-1.5 rounded-lg text-[11px] font-mono font-semibold shrink-0 cursor-pointer border transition-colors ${
                    enabled
                      ? "bg-emerald-500/15 border-emerald-400/40 text-emerald-300 hover:bg-emerald-500/25"
                      : "bg-rose-500/15 border-rose-400/40 text-rose-300 hover:bg-rose-500/25"
                  }`}
                >
                  {enabled ? "ACTIF" : "COUPÉ"}
                </button>
              </div>
            );
          })}
        </div>

        {/* Live attack/verification lab */}
        <div className="lg:col-span-5 bg-[#121720] border border-[#232c3a] rounded-xl p-4 space-y-3">
          <h3 className="text-sm font-semibold text-slate-100">Banc de tests en direct</h3>
          <p className="text-xs text-slate-400">
            Lance des scénarios concrets pour vérifier comment le noyau réagit avec ou sans chaque barrière.
          </p>
          <div className="grid grid-cols-1 gap-2">
            <button
              type="button"
              onClick={() => runAction(onTestRing3("outb"))}
              className="flex items-center justify-between px-3 py-2.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-xs text-slate-100 cursor-pointer transition-colors text-left"
            >
              <span className="inline-flex items-center gap-2">
                <ShieldAlert className="w-3.5 h-3.5 text-rose-400 shrink-0" />
                Tester outb(0x64) depuis Ring {snap.currentRing}
              </span>
              <span className="font-mono text-[10px] text-slate-400">#GP</span>
            </button>
            <button
              type="button"
              onClick={() => runAction(onTestRing3("wx"))}
              className="flex items-center justify-between px-3 py-2.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-xs text-slate-100 cursor-pointer transition-colors text-left"
            >
              <span className="inline-flex items-center gap-2">
                <ShieldAlert className="w-3.5 h-3.5 text-amber-300 shrink-0" />
                Tester exécution dans le heap (W^X)
              </span>
              <span className="font-mono text-[10px] text-slate-400">#PF</span>
            </button>
            <button
              type="button"
              onClick={() => runAction(onExecElf("/bin/demo-game"))}
              className="flex items-center justify-between px-3 py-2.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-xs text-slate-100 cursor-pointer transition-colors text-left"
            >
              <span className="inline-flex items-center gap-2">
                <Play className="w-3.5 h-3.5 text-emerald-400 shrink-0" />
                Lancer /bin/demo-game (ELF signé)
              </span>
              <span className="font-mono text-[10px] text-emerald-400">OK</span>
            </button>
            <button
              type="button"
              onClick={() => runAction(onExecElf("/home/lockss/suspect"))}
              className="flex items-center justify-between px-3 py-2.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-xs text-slate-100 cursor-pointer transition-colors text-left"
            >
              <span className="inline-flex items-center gap-2">
                <ShieldCheck className="w-3.5 h-3.5 text-sky-400 shrink-0" />
                Tester /home/lockss/suspect (non signé)
              </span>
              <span className="font-mono text-[10px] text-sky-300">Gate</span>
            </button>
            <button
              type="button"
              onClick={handleSignSuspect}
              className="flex items-center justify-between px-3 py-2.5 rounded-lg bg-[#1d2635] hover:bg-[#263245] text-xs text-slate-100 cursor-pointer transition-colors text-left"
            >
              <span className="inline-flex items-center gap-2">
                <Terminal className="w-3.5 h-3.5 text-emerald-300 shrink-0" />
                Signer /home/lockss/suspect (SHA-256 réel)
              </span>
              <span className="font-mono text-[10px] text-slate-300">sign</span>
            </button>
          </div>

          {feedback && (
            <div
              className={`rounded-lg border px-3 py-2.5 text-xs font-mono whitespace-pre-wrap break-all ${
                feedback.ok
                  ? "bg-emerald-500/10 border-emerald-500/30 text-emerald-200"
                  : "bg-rose-500/10 border-rose-500/30 text-rose-200"
              }`}
            >
              {feedback.msg}
            </div>
          )}
        </div>
      </div>

      {/* 6 Pillars Matrix */}
      <div className="space-y-3">
        <h3 className="text-sm font-semibold text-slate-100">Les 6 briques de ton architecture</h3>
        <div className="grid grid-cols-1 md:grid-cols-2 xl:grid-cols-3 gap-4">
          {PILLARS.map((pillar) => (
            <div
              key={pillar.num}
              className="bg-[#121720] border border-[#232c3a] rounded-xl p-4 flex flex-col justify-between gap-4"
            >
              <div className="space-y-2.5">
                <div className="flex items-center justify-between gap-2 text-xs">
                  <span className="font-mono text-sky-400 font-semibold">{pillar.num}</span>
                  <span className="text-[11px] font-mono text-slate-400">{pillar.status}</span>
                </div>
                <h4 className="text-sm font-semibold text-slate-100">{pillar.title}</h4>
                <ul className="space-y-1.5 text-xs text-slate-400">
                  {pillar.items.map((line) => (
                    <li key={line} className="leading-snug">
                      · {line}
                    </li>
                  ))}
                </ul>
              </div>
              <button
                type="button"
                onClick={() => onNavigate(pillar.target)}
                className="inline-flex items-center justify-between w-full px-3 py-2 rounded-lg bg-[#171e2b] hover:bg-[#1f293b] text-xs font-medium text-sky-300 cursor-pointer transition-colors"
              >
                {pillar.cta}
                <ArrowRight className="w-3.5 h-3.5" />
              </button>
            </div>
          ))}
        </div>
      </div>

      {/* PCI Devices Table */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl overflow-x-auto">
        <div className="px-4 py-3 border-b border-[#232c3a] flex items-center justify-between">
          <h3 className="text-sm font-semibold text-slate-100">Bus PCI / Pilotes détectés</h3>
          <span className="text-[11px] font-mono text-slate-400">
            Pare-feu : {snap.security.firewallEnabled ? "DROP inbound" : "ouvert"}
          </span>
        </div>
        <table className="w-full text-left text-xs tabular-nums min-w-[600px]">
          <thead className="border-b border-[#232c3a] text-slate-400">
            <tr>
              <th className="py-2.5 px-4 font-medium">Slot</th>
              <th className="py-2.5 px-4 font-medium">ID</th>
              <th className="py-2.5 px-4 font-medium">Classe</th>
              <th className="py-2.5 px-4 font-medium">Périphérique</th>
              <th className="py-2.5 px-4 font-medium">Pilote</th>
              <th className="py-2.5 px-4 font-medium text-right">État</th>
            </tr>
          </thead>
          <tbody className="divide-y divide-[#1e2633]">
            {snap.pciDevices.map((dev) => (
              <tr key={dev.slot} className="hover:bg-[#181f2b] transition-colors">
                <td className="py-2.5 px-4 font-mono text-sky-300">{dev.slot}</td>
                <td className="py-2.5 px-4 font-mono text-slate-400">
                  {dev.vendorId}:{dev.deviceId}
                </td>
                <td className="py-2.5 px-4 text-slate-300">{dev.className}</td>
                <td className="py-2.5 px-4 text-slate-100 font-medium">{dev.name}</td>
                <td className="py-2.5 px-4 font-mono text-slate-300">{dev.driver}</td>
                <td className="py-2.5 px-4 text-right font-mono">
                  <span
                    className={
                      dev.status === "ACTIVE"
                        ? "text-emerald-400"
                        : dev.status === "READY"
                          ? "text-amber-300"
                          : "text-slate-500"
                    }
                  >
                    {dev.status}
                  </span>
                </td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}
