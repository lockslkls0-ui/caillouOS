import { useState } from "react";
import type { KernelSnapshot, MemoryFrame } from "../os/types";

interface MemoryViewProps {
  snap: KernelSnapshot;
  onAlloc: (frames: number) => void;
  onFreeHeap: () => void;
  onFault: () => void;
}

export function MemoryView({ snap, onAlloc, onFreeHeap, onFault }: MemoryViewProps) {
  const [selected, setSelected] = useState<MemoryFrame | null>(snap.frames[0] || null);
  const [allocCount, setAllocCount] = useState(4);

  const usedPct = Math.round((snap.usedFrames / snap.totalFrames) * 100);

  return (
    <div className="space-y-6">
      {/* Flat KPI row */}
      <div className="grid grid-cols-2 lg:grid-cols-4 gap-4 border-b border-[#232c3a] pb-5 tabular-nums">
        <div>
          <p className="text-xs text-slate-400">RAM physique</p>
          <p className="text-2xl font-semibold text-slate-100 mt-1">{snap.totalFrames * 4} Ko</p>
          <p className="text-xs text-slate-500">{snap.totalFrames} frames de 4 Ko</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Utilisée</p>
          <p className="text-2xl font-semibold text-sky-400 mt-1">{snap.usedFrames * 4} Ko</p>
          <p className="text-xs text-slate-500">{usedPct} % occupés</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Libre</p>
          <p className="text-2xl font-semibold text-emerald-400 mt-1">{snap.freeFrames * 4} Ko</p>
          <p className="text-xs text-slate-500">Fragmentation : {snap.fragmentationPct} %</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Page Faults (INT 14)</p>
          <p className="text-2xl font-semibold text-amber-300 mt-1">{snap.pageFaults}</p>
          <p className="text-xs text-slate-500">
            W^X : {snap.security.enforceWx ? "ACTIF" : "COUPÉ"} · ASLR : {snap.security.aslrEnabled ? "ON" : "OFF"}
          </p>
        </div>
      </div>

      {/* Controls */}
      <div className="flex flex-wrap items-center gap-3">
        <div className="flex items-center gap-2 text-xs text-slate-300">
          <span>Allouer</span>
          <input
            type="number"
            min={1}
            max={24}
            value={allocCount}
            onChange={(e) => setAllocCount(Math.max(1, Math.min(24, Number(e.target.value) || 1)))}
            className="w-16 px-2.5 py-1.5 rounded-lg bg-[#121720] border border-[#232c3a] text-slate-100 font-mono tabular-nums focus:outline-none focus:border-sky-400"
          />
          <span>pages</span>
        </div>
        <button
          type="button"
          onClick={() => onAlloc(allocCount)}
          className="px-4 py-2 rounded-lg bg-sky-500 hover:bg-sky-400 text-slate-950 text-xs font-semibold cursor-pointer transition-colors"
        >
          Allouer dans le heap
        </button>
        <button
          type="button"
          onClick={onFreeHeap}
          className="px-4 py-2 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-slate-200 text-xs font-medium cursor-pointer transition-colors"
        >
          Libérer le heap
        </button>
        <button
          type="button"
          onClick={onFault}
          className="px-4 py-2 rounded-lg border border-amber-500/40 text-amber-300 hover:bg-amber-500/10 text-xs font-medium cursor-pointer transition-colors"
        >
          Provoquer INT 14 (Page Fault)
        </button>
      </div>

      {/* Frame Map + Inspector */}
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-6 items-start">
        <div className="lg:col-span-8 bg-[#121720] border border-[#232c3a] rounded-xl p-4">
          <div className="flex items-center justify-between mb-3 text-xs text-slate-400">
            <span>Carte des frames physiques (0x00100000 – 0x0013F000)</span>
            <span className="tabular-nums">4 Ko / case</span>
          </div>
          <div className="grid grid-cols-8 sm:grid-cols-16 gap-1.5">
            {snap.frames.map((frame) => {
              const isSelected = selected?.index === frame.index;
              return (
                <button
                  key={frame.index}
                  type="button"
                  onClick={() => setSelected(frame)}
                  title={`Frame ${frame.index} · 0x${frame.address.toString(16).toUpperCase()} · ${frame.label}`}
                  className={`aspect-square rounded-sm transition-transform cursor-pointer border ${
                    isSelected ? "border-white scale-110 z-10" : "border-white/5 hover:border-white/40"
                  }`}
                  style={{ backgroundColor: frame.color }}
                />
              );
            })}
          </div>
          <div className="mt-4 flex flex-wrap items-center gap-x-4 gap-y-1 text-[11px] text-slate-400">
            <span>Gris : noyau réservé (0–7)</span>
            <span>·</span>
            <span>Bleu ciel : heap manuel</span>
            <span>·</span>
            <span>Couleurs vives : pages de processus (PID)</span>
            <span>·</span>
            <span>Sombre : frame libre</span>
          </div>
        </div>

        <div className="lg:col-span-4 bg-[#121720] border border-[#232c3a] rounded-xl p-4 space-y-3 text-xs">
          <h3 className="text-sm font-semibold text-slate-100">Inspecteur de frame</h3>
          {selected ? (
            <dl className="space-y-2.5 tabular-nums">
              <div className="flex justify-between border-b border-[#232c3a] pb-2">
                <dt className="text-slate-400">Index</dt>
                <dd className="font-mono text-slate-100">#{selected.index}</dd>
              </div>
              <div className="flex justify-between border-b border-[#232c3a] pb-2">
                <dt className="text-slate-400">Adresse physique</dt>
                <dd className="font-mono text-sky-300">
                  0x{selected.address.toString(16).toUpperCase().padStart(8, "0")}
                </dd>
              </div>
              <div className="flex justify-between border-b border-[#232c3a] pb-2">
                <dt className="text-slate-400">Type</dt>
                <dd className="text-slate-100 capitalize">{selected.kind}</dd>
              </div>
              <div className="flex justify-between border-b border-[#232c3a] pb-2">
                <dt className="text-slate-400">Propriétaire</dt>
                <dd className="text-slate-100">
                  {selected.pid === null
                    ? "Libre"
                    : selected.pid === 0
                      ? "Noyau (PID 0)"
                      : selected.pid === -1
                        ? "Heap utilisateur"
                        : `${selected.label} (PID ${selected.pid})`}
                </dd>
              </div>
              <div className="flex justify-between border-b border-[#232c3a] pb-2">
                <dt className="text-slate-400">Droits page (W^X)</dt>
                <dd
                  className={`font-mono font-semibold ${
                    selected.flags === "R-X"
                      ? "text-emerald-400"
                      : selected.flags === "RW-"
                        ? "text-amber-300"
                        : "text-slate-300"
                  }`}
                >
                  {selected.flags}
                </dd>
              </div>
              <div className="flex justify-between">
                <dt className="text-slate-400">Taille</dt>
                <dd className="font-mono text-slate-100">4 096 octets</dd>
              </div>
            </dl>
          ) : (
            <p className="text-slate-400">Clique une case pour inspecter la page mémoire.</p>
          )}
        </div>
      </div>
    </div>
  );
}
