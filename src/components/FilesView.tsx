import { useEffect, useState } from "react";
import { FileText, Folder, Lock, Play, Plus, Save, ShieldCheck, Trash2 } from "lucide-react";
import type { CaillouKernel } from "../os/kernel";
import { formatMode } from "../os/vfs";
import type { VfsNode } from "../os/types";

interface FilesViewProps {
  kernel: CaillouKernel;
  tick: number;
  currentUser: "lockss" | "root";
}

interface TreeItem {
  path: string;
  type: "dir" | "file";
  readonly?: boolean;
  mode?: string;
  owner?: string;
  isElf?: boolean;
  signed?: boolean;
}

function collectPaths(node: VfsNode, base = ""): TreeItem[] {
  const out: TreeItem[] = [];
  if (node.type === "dir" && node.children) {
    const entries = Object.values(node.children).sort((a, b) =>
      a.type === b.type ? a.name.localeCompare(b.name) : a.type === "dir" ? -1 : 1
    );
    for (const child of entries) {
      const p = `${base}/${child.name}`;
      out.push({
        path: p,
        type: child.type,
        readonly: child.readonly,
        mode: child.mode,
        owner: child.owner,
        isElf: child.isElf,
        signed: child.signed,
      });
      if (child.type === "dir") {
        out.push(...collectPaths(child, p));
      }
    }
  }
  return out;
}

const PROC_FILES = [
  "/proc/meminfo",
  "/proc/cpuinfo",
  "/proc/sched",
  "/proc/interrupts",
  "/proc/security",
  "/proc/version",
];

export function FilesView({ kernel, tick, currentUser }: FilesViewProps) {
  const [selectedPath, setSelectedPath] = useState("/home/lockss/readme.txt");
  const [content, setContent] = useState("");
  const [readonly, setReadonly] = useState(false);
  const [accessDenied, setAccessDenied] = useState(false);
  const [selectedNode, setSelectedNode] = useState<VfsNode | undefined>(undefined);
  const [newPath, setNewPath] = useState("/home/lockss/test.txt");
  const [status, setStatus] = useState<{ ok: boolean; text: string } | null>(null);

  const items: TreeItem[] = [
    ...collectPaths(kernel.getVfsRoot()).filter((i) => !i.path.startsWith("/proc")),
    { path: "/proc", type: "dir", readonly: true, mode: "555", owner: "root" },
    ...PROC_FILES.map((p) => ({
      path: p,
      type: "file" as const,
      readonly: true,
      mode: "444",
      owner: "root",
    })),
  ];

  useEffect(() => {
    const res = kernel.readFile(selectedPath);
    if (res.ok) {
      setContent(res.content);
      setReadonly(Boolean(res.readonly));
      setAccessDenied(false);
      setSelectedNode(res.node);
    } else {
      setContent(res.content);
      setReadonly(true);
      setAccessDenied(true);
      setSelectedNode(undefined);
    }
  }, [kernel, selectedPath, currentUser, selectedPath.startsWith("/proc/") ? tick : 0]);

  const flash = (ok: boolean, text: string) => {
    setStatus({ ok, text });
    setTimeout(() => setStatus(null), 3500);
  };

  const handleSave = () => {
    const res = kernel.writeFile(selectedPath, content);
    flash(res.ok, res.msg);
  };

  const handleCreate = (e: React.FormEvent) => {
    e.preventDefault();
    const clean = newPath.trim();
    if (!clean) return;
    const res = kernel.writeFile(clean, "");
    flash(res.ok, res.msg);
    if (res.ok) setSelectedPath(clean);
  };

  const handleDelete = () => {
    const res = kernel.removeNode(selectedPath);
    flash(res.ok, res.msg);
    if (res.ok) setSelectedPath("/home/lockss/readme.txt");
  };

  const handleSign = async () => {
    const res = await kernel.signFile(selectedPath);
    flash(res.ok, res.msg);
    const updated = kernel.readFile(selectedPath);
    if (updated.ok) setSelectedNode(updated.node);
  };

  const handleExec = () => {
    const res = kernel.execElf(selectedPath);
    flash(res.ok, res.msg);
  };

  return (
    <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 h-full min-h-[420px]">
      {/* Tree column */}
      <div className="lg:col-span-4 bg-[#121720] border border-[#232c3a] rounded-xl p-3 flex flex-col gap-3">
        <form onSubmit={handleCreate} className="flex items-center gap-2">
          <input
            type="text"
            value={newPath}
            onChange={(e) => setNewPath(e.target.value)}
            placeholder="/home/lockss/fichier.txt"
            className="flex-1 min-w-0 px-2.5 py-1.5 rounded-lg bg-[#0d1118] border border-[#232c3a] text-xs font-mono text-slate-100 focus:outline-none focus:border-sky-400"
          />
          <button
            type="submit"
            title="Créer un fichier"
            className="p-2 rounded-lg bg-sky-500 hover:bg-sky-400 text-slate-950 cursor-pointer shrink-0"
          >
            <Plus className="w-3.5 h-3.5" />
          </button>
        </form>

        <div className="flex-1 overflow-y-auto os-scroll space-y-0.5 text-xs font-mono">
          {items.map((item) => {
            const isSel = selectedPath === item.path;
            return (
              <button
                key={item.path}
                type="button"
                disabled={item.type === "dir"}
                onClick={() => setSelectedPath(item.path)}
                className={`w-full flex items-center justify-between gap-2 px-2.5 py-1.5 rounded-md text-left transition-colors ${
                  item.type === "dir"
                    ? "text-slate-400 cursor-default"
                    : isSel
                      ? "bg-sky-500/20 text-sky-200 font-semibold cursor-pointer"
                      : "text-slate-300 hover:bg-[#1a2230] cursor-pointer"
                }`}
              >
                <span className="inline-flex items-center gap-2 min-w-0">
                  {item.type === "dir" ? (
                    <Folder className="w-3.5 h-3.5 text-amber-300/80 shrink-0" />
                  ) : item.mode === "600" ? (
                    <Lock className="w-3.5 h-3.5 text-rose-300/90 shrink-0" />
                  ) : (
                    <FileText className="w-3.5 h-3.5 text-sky-300/80 shrink-0" />
                  )}
                  <span className="truncate">{item.path}</span>
                </span>
                {item.isElf && (
                  <span
                    className={`text-[10px] shrink-0 ${
                      item.signed ? "text-emerald-400" : "text-amber-300"
                    }`}
                  >
                    {item.signed ? "ELF✓" : "ELF!"}
                  </span>
                )}
              </button>
            );
          })}
        </div>
      </div>

      {/* Editor column */}
      <div className="lg:col-span-8 bg-[#121720] border border-[#232c3a] rounded-xl flex flex-col overflow-hidden">
        <div className="flex flex-wrap items-center justify-between gap-3 px-4 py-3 border-b border-[#232c3a] bg-[#151b26]">
          <div className="min-w-0">
            <p className="text-xs font-mono text-slate-100 truncate">{selectedPath}</p>
            <p className="text-[11px] font-mono text-slate-400">
              {selectedPath.startsWith("/proc/")
                ? "-r--r--r-- root · Fichier noyau virtuel en direct"
                : selectedNode
                  ? `${formatMode(selectedNode.mode, false)} ${selectedNode.owner ?? "root"}${
                      selectedNode.isElf
                        ? selectedNode.signed
                          ? " · ELF signé (Gatekeeper OK)"
                          : " · ELF non signé"
                        : ""
                    }`
                  : accessDenied
                    ? "Accès refusé pour la session actuelle"
                    : "Lecture seule"}
            </p>
          </div>
          <div className="flex items-center gap-2 shrink-0">
            {selectedNode?.isElf && (
              <>
                <button
                  type="button"
                  onClick={handleSign}
                  className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg border border-[#2c384a] hover:bg-[#1f293b] text-sky-300 text-xs font-medium cursor-pointer"
                >
                  <ShieldCheck className="w-3.5 h-3.5" />
                  Signer
                </button>
                <button
                  type="button"
                  onClick={handleExec}
                  className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg bg-sky-500 hover:bg-sky-400 text-slate-950 text-xs font-semibold cursor-pointer"
                >
                  <Play className="w-3.5 h-3.5" />
                  Exec
                </button>
              </>
            )}
            {!readonly && (
              <>
                <button
                  type="button"
                  onClick={handleDelete}
                  className="p-2 rounded-lg text-rose-300 hover:bg-rose-500/15 cursor-pointer"
                  title="Supprimer le fichier"
                >
                  <Trash2 className="w-3.5 h-3.5" />
                </button>
                <button
                  type="button"
                  onClick={handleSave}
                  className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg bg-emerald-500 hover:bg-emerald-400 text-slate-950 text-xs font-semibold cursor-pointer"
                >
                  <Save className="w-3.5 h-3.5" />
                  Enregistrer
                </button>
              </>
            )}
          </div>
        </div>

        <textarea
          value={content}
          readOnly={readonly}
          onChange={(e) => setContent(e.target.value)}
          spellCheck={false}
          className={`flex-1 w-full p-4 bg-[#0d1118] font-mono text-xs md:text-[13px] leading-relaxed focus:outline-none resize-none os-scroll ${
            accessDenied ? "text-rose-300" : "text-slate-200"
          }`}
        />

        {status && (
          <div
            className={`px-4 py-2 border-t border-[#232c3a] bg-[#151b26] text-xs font-mono whitespace-pre-wrap break-all ${
              status.ok ? "text-emerald-300" : "text-rose-300"
            }`}
          >
            {status.text}
          </div>
        )}
      </div>
    </div>
  );
}
