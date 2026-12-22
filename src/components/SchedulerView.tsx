import { useState } from "react";
import { Pause, Play, Plus, StepForward, Trash2 } from "lucide-react";
import type { KernelSnapshot } from "../os/types";

interface SchedulerViewProps {
  snap: KernelSnapshot;
  onToggleRun: () => void;
  onStep: () => void;
  onSetQuantum: (q: number) => void;
  onSpawn: (name: string, prio: number, pages: number) => void;
  onKill: (pid: number) => void;
  onSetPriority: (pid: number, prio: number) => void;
  onRunMutexTest: (useMutex: boolean) => void;
}

export function SchedulerView({
  snap,
  onToggleRun,
  onStep,
  onSetQuantum,
  onSpawn,
  onKill,
  onSetPriority,
  onRunMutexTest,
}: SchedulerViewProps) {
  const [name, setName] = useState("worker");
  const [prio, setPrio] = useState(3);
  const [pages, setPages] = useState(3);

  const handleSpawn = (e: React.FormEvent) => {
    e.preventDefault();
    onSpawn(name.trim() || "worker", prio, pages);
    setName("worker");
  };

  return (
    <div className="space-y-6">
      {/* Flat KPI strip */}
      <div className="grid grid-cols-2 lg:grid-cols-4 gap-4 border-b border-[#232c3a] pb-5 tabular-nums">
        <div>
          <p className="text-xs text-slate-400">Ticks CPU</p>
          <p className="text-2xl font-semibold text-slate-100 mt-1">{snap.tick}</p>
          <p className="text-xs text-slate-500">Uptime ~{snap.uptimeSec} s</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">PID actif</p>
          <p className="text-2xl font-semibold text-emerald-400 mt-1">
            {snap.activePid !== null ? `PID ${snap.activePid}` : "idle"}
          </p>
          <p className="text-xs text-slate-500">{snap.running ? "Horloge active" : "Mode pas-à-pas"}</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Changements de contexte</p>
          <p className="text-2xl font-semibold text-sky-400 mt-1">{snap.contextSwitches}</p>
          <p className="text-xs text-slate-500">Quantum : {snap.quantumSize} ticks</p>
        </div>
        <div>
          <p className="text-xs text-slate-400">Processus actifs</p>
          <p className="text-2xl font-semibold text-slate-100 mt-1">{snap.processes.length}</p>
          <p className="text-xs text-slate-500">Round-Robin préemptif</p>
        </div>
      </div>

      {/* Controls */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div className="flex flex-wrap items-center gap-2">
          <button
            type="button"
            onClick={onToggleRun}
            className={`inline-flex items-center gap-2 px-4 py-2 rounded-lg text-xs font-semibold cursor-pointer transition-colors ${
              snap.running
                ? "bg-amber-500/20 border border-amber-400/50 text-amber-200 hover:bg-amber-500/30"
                : "bg-emerald-500 text-slate-950 hover:bg-emerald-400"
            }`}
          >
            {snap.running ? <Pause className="w-3.5 h-3.5" /> : <Play className="w-3.5 h-3.5" />}
            {snap.running ? "Mettre en pause" : "Reprendre"}
          </button>
          <button
            type="button"
            onClick={onStep}
            className="inline-flex items-center gap-2 px-4 py-2 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-slate-100 text-xs font-medium cursor-pointer transition-colors"
          >
            <StepForward className="w-3.5 h-3.5 text-sky-400" />
            Avancer d’un tick
          </button>
          <div className="flex items-center gap-2 text-xs text-slate-400 ml-2">
            <span>Quantum</span>
            <select
              value={snap.quantumSize}
              onChange={(e) => onSetQuantum(Number(e.target.value))}
              className="rounded-lg bg-[#121720] border border-[#232c3a] px-2.5 py-1.5 text-xs text-slate-100 font-mono"
            >
              {[1, 2, 3, 4, 6, 8].map((q) => (
                <option key={q} value={q}>
                  {q} ticks
                </option>
              ))}
            </select>
          </div>
        </div>

        <form onSubmit={handleSpawn} className="flex flex-wrap items-center gap-2">
          <input
            type="text"
            value={name}
            onChange={(e) => setName(e.target.value)}
            placeholder="Nom du processus"
            className="w-32 px-3 py-1.5 rounded-lg bg-[#121720] border border-[#232c3a] text-xs text-slate-100 focus:outline-none focus:border-sky-400"
          />
          <select
            value={prio}
            onChange={(e) => setPrio(Number(e.target.value))}
            aria-label="Priorité"
            className="px-2 py-1.5 rounded-lg bg-[#121720] border border-[#232c3a] text-xs text-slate-100"
          >
            {[1, 2, 3, 4, 5].map((p) => (
              <option key={p} value={p}>
                P{p}
              </option>
            ))}
          </select>
          <input
            type="number"
            min={1}
            max={12}
            value={pages}
            onChange={(e) => setPages(Math.max(1, Math.min(12, Number(e.target.value) || 1)))}
            aria-label="Pages mémoire"
            className="w-14 px-2 py-1.5 rounded-lg bg-[#121720] border border-[#232c3a] text-xs text-slate-100 font-mono tabular-nums"
          />
          <button
            type="submit"
            className="inline-flex items-center gap-1.5 px-3.5 py-2 rounded-lg bg-sky-500 hover:bg-sky-400 text-slate-950 text-xs font-semibold cursor-pointer transition-colors"
          >
            <Plus className="w-3.5 h-3.5" />
            Lancer
          </button>
        </form>
      </div>

      {/* Process table */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl overflow-x-auto">
        <table className="w-full text-left text-xs tabular-nums min-w-[640px]">
          <thead className="border-b border-[#232c3a] text-slate-400">
            <tr>
              <th className="py-3 px-4 font-medium">PID</th>
              <th className="py-3 px-4 font-medium">Ring</th>
              <th className="py-3 px-4 font-medium">Nom</th>
              <th className="py-3 px-4 font-medium">État</th>
              <th className="py-3 px-4 font-medium">ASLR Base</th>
              <th className="py-3 px-4 font-medium">Priorité</th>
              <th className="py-3 px-4 font-medium text-right">Quantum</th>
              <th className="py-3 px-4 font-medium text-right">Pages (4 Ko)</th>
              <th className="py-3 px-4 font-medium text-right">Ticks CPU</th>
              <th className="py-3 px-4 font-medium text-right">Action</th>
            </tr>
          </thead>
          <tbody className="divide-y divide-[#1e2633]">
            {snap.processes.length === 0 ? (
              <tr>
                <td colSpan={10} className="py-8 text-center text-slate-400">
                  Aucun processus actif — utilise le formulaire ci-dessus pour en lancer un.
                </td>
              </tr>
            ) : (
              snap.processes.map((proc) => (
                <tr key={proc.pid} className="hover:bg-[#181f2b] transition-colors">
                  <td className="py-2.5 px-4 font-mono text-slate-200">{proc.pid}</td>
                  <td className="py-2.5 px-4 font-mono">
                    <span className={proc.ring === 0 ? "text-amber-300 font-semibold" : "text-sky-300"}>
                      R{proc.ring}
                    </span>
                  </td>
                  <td className="py-2.5 px-4 font-medium text-slate-100">
                    <span className="inline-flex items-center gap-2">
                      <span
                        className="w-2.5 h-2.5 rounded-sm shrink-0"
                        style={{ backgroundColor: proc.color }}
                      />
                      {proc.name}
                    </span>
                  </td>
                  <td className="py-2.5 px-4 font-mono">
                    <span
                      className={
                        proc.state === "RUNNING"
                          ? "text-emerald-400 font-semibold"
                          : proc.state === "SLEEPING"
                            ? "text-amber-300"
                            : proc.state === "BLOCKED"
                              ? "text-rose-400"
                              : "text-slate-300"
                      }
                    >
                      {proc.state}
                    </span>
                  </td>
                  <td className="py-2.5 px-4 font-mono text-slate-400">
                    0x{proc.virtBase.toString(16).toUpperCase().padStart(8, "0")}
                  </td>
                  <td className="py-2.5 px-4">
                    <select
                      value={proc.priority}
                      onChange={(e) => onSetPriority(proc.pid, Number(e.target.value))}
                      className="bg-[#0e131b] border border-[#232c3a] rounded px-1.5 py-0.5 text-xs text-slate-200 font-mono"
                    >
                      {[1, 2, 3, 4, 5].map((p) => (
                        <option key={p} value={p}>
                          {p}
                        </option>
                      ))}
                    </select>
                  </td>
                  <td className="py-2.5 px-4 text-right font-mono text-slate-300">
                    {proc.quantumLeft}/{snap.quantumSize}
                  </td>
                  <td className="py-2.5 px-4 text-right font-mono text-sky-300">
                    {proc.memoryFrames} ({proc.memoryFrames * 4} Ko)
                  </td>
                  <td className="py-2.5 px-4 text-right font-mono text-slate-200">{proc.ticks}</td>
                  <td className="py-2.5 px-4 text-right">
                    <button
                      type="button"
                      onClick={() => onKill(proc.pid)}
                      aria-label={`Terminer ${proc.name}`}
                      className="inline-flex items-center gap-1 px-2.5 py-1 rounded-md text-rose-300 hover:bg-rose-500/15 cursor-pointer transition-colors"
                    >
                      <Trash2 className="w-3.5 h-3.5" />
                      Kill
                    </button>
                  </td>
                </tr>
              ))
            )}
          </tbody>
        </table>
      </div>

      {/* Synchronisation / Mutex Test */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl p-4 flex flex-col sm:flex-row sm:items-center justify-between gap-4">
        <div className="space-y-1">
          <h3 className="text-sm font-semibold text-slate-100">
            Synchronisation — Test Mutex / Race Condition
          </h3>
          <p className="text-xs text-slate-400">
            Deux tâches incrémentent un compteur partagé (5 000 fois chacune, attendu : 10 000).
          </p>
          {snap.lastMutexTest && (
            <p
              className={`text-xs font-mono tabular-nums pt-1 ${
                snap.lastMutexTest.lostUpdates === 0 ? "text-emerald-400" : "text-rose-400"
              }`}
            >
              Dernier run ({snap.lastMutexTest.usedMutex ? "Mutex ON" : "Mutex OFF"}) :{" "}
              {snap.lastMutexTest.actual} / {snap.lastMutexTest.expected} (
              {snap.lastMutexTest.lostUpdates} mises à jour perdues)
            </p>
          )}
        </div>
        <div className="flex items-center gap-2 shrink-0">
          <button
            type="button"
            onClick={() => onRunMutexTest(false)}
            className="px-3.5 py-2 rounded-lg border border-rose-500/40 text-rose-300 hover:bg-rose-500/10 text-xs font-medium cursor-pointer transition-colors"
          >
            Sans Mutex (race)
          </button>
          <button
            type="button"
            onClick={() => onRunMutexTest(true)}
            className="px-3.5 py-2 rounded-lg bg-emerald-500 hover:bg-emerald-400 text-slate-950 text-xs font-semibold cursor-pointer transition-colors"
          >
            Avec Mutex (verrou)
          </button>
        </div>
      </div>
    </div>
  );
}
