import { useState } from "react";
import { Zap } from "lucide-react";
import type { KernelSnapshot } from "../os/types";

interface InterruptsViewProps {
  snap: KernelSnapshot;
  onTrigger: (vector: string) => void;
}

export function InterruptsView({ snap, onTrigger }: InterruptsViewProps) {
  const [filter, setFilter] = useState("ALL");

  const logs =
    filter === "ALL" ? snap.logs : snap.logs.filter((l) => l.level === filter);

  return (
    <div className="space-y-6">
      {/* IDT Table */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl overflow-x-auto">
        <table className="w-full text-left text-xs tabular-nums min-w-[560px]">
          <thead className="border-b border-[#232c3a] text-slate-400">
            <tr>
              <th className="py-3 px-4 font-medium">Vecteur</th>
              <th className="py-3 px-4 font-medium">Nom</th>
              <th className="py-3 px-4 font-medium">Rôle</th>
              <th className="py-3 px-4 font-medium text-right">Compteur</th>
              <th className="py-3 px-4 font-medium text-right">Dernier tick</th>
              <th className="py-3 px-4 font-medium text-right">Test</th>
            </tr>
          </thead>
          <tbody className="divide-y divide-[#1e2633]">
            {snap.irqs.map((irq) => (
              <tr key={irq.vector} className="hover:bg-[#181f2b] transition-colors">
                <td className="py-2.5 px-4 font-mono text-sky-300 font-semibold">{irq.vector}</td>
                <td className="py-2.5 px-4 text-slate-100 font-medium">{irq.name}</td>
                <td className="py-2.5 px-4 text-slate-400">{irq.description}</td>
                <td className="py-2.5 px-4 text-right font-mono text-slate-200">{irq.count}</td>
                <td className="py-2.5 px-4 text-right font-mono text-slate-400">
                  {irq.lastTick !== null ? `#${irq.lastTick}` : "—"}
                </td>
                <td className="py-2.5 px-4 text-right">
                  <button
                    type="button"
                    onClick={() => onTrigger(irq.vector)}
                    className="inline-flex items-center gap-1 px-2.5 py-1 rounded-md border border-[#2c384a] hover:bg-[#222c3c] text-slate-200 text-xs cursor-pointer transition-colors"
                  >
                    <Zap className="w-3 h-3 text-amber-300" />
                    Déclencher
                  </button>
                </td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>

      {/* Ring buffer dmesg */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl overflow-hidden">
        <div className="flex flex-wrap items-center justify-between gap-2 px-4 py-3 border-b border-[#232c3a]">
          <h3 className="text-sm font-semibold text-slate-100">Journal noyau (dmesg)</h3>
          <div className="flex items-center gap-1 p-0.5 bg-[#0d1118] rounded-lg border border-[#232c3a]">
            {["ALL", "INFO", "IRQ", "SYSCALL", "SEC", "FAULT"].map((lvl) => (
              <button
                key={lvl}
                type="button"
                onClick={() => setFilter(lvl)}
                className={`px-2.5 py-1 rounded-md text-[11px] font-mono cursor-pointer transition-colors ${
                  filter === lvl
                    ? "bg-[#232c3a] text-slate-100"
                    : "text-slate-400 hover:text-slate-200"
                }`}
              >
                {lvl}
              </button>
            ))}
          </div>
        </div>
        <div className="max-h-72 overflow-y-auto os-scroll p-4 font-mono text-xs space-y-1.5 bg-[#0d1118]">
          {logs.length === 0 ? (
            <p className="text-slate-500">Aucun événement pour ce filtre.</p>
          ) : (
            logs.map((entry) => (
              <div key={entry.id} className="flex gap-3">
                <span className="text-slate-500 shrink-0 tabular-nums">
                  [t={String(entry.tick).padStart(4, "0")}]
                </span>
                <span
                  className={`shrink-0 w-16 ${
                    entry.level === "FAULT"
                      ? "text-rose-400"
                      : entry.level === "SEC"
                        ? "text-rose-300 font-semibold"
                        : entry.level === "SYSCALL"
                          ? "text-sky-300"
                          : entry.level === "IRQ" || entry.level === "WARN"
                            ? "text-amber-300"
                            : "text-emerald-400"
                  }`}
                >
                  {entry.level}
                </span>
                <span className="text-slate-400 shrink-0">{entry.subsystem}:</span>
                <span className="text-slate-200 break-words">{entry.message}</span>
              </div>
            ))
          )}
        </div>
      </div>
    </div>
  );
}
