import { useMemo, useState } from "react";
import { AlertTriangle, Check, CheckCircle2, Copy, Download, Folder, ShieldCheck, Terminal, XCircle } from "lucide-react";
import { runDynamicAudit } from "../os/auditEngine";
import {
  BARE_METAL_FILES,
  buildInstallerScript,
  countBareMetalLines,
  downloadTextFile,
} from "../os/bareMetalKit";

const GROUPS = ["include", "arch/x86", "mm", "drivers", "fs", "kernel", "tests", "build"];

export function BareMetalView() {
  const [selectedName, setSelectedName] = useState("tests/audit.sh");
  const [copied, setCopied] = useState(false);
  const [copiedScript, setCopiedScript] = useState(false);
  const [showAudit, setShowAudit] = useState(true);

  const file =
    BARE_METAL_FILES.find((f) => f.name === selectedName) || BARE_METAL_FILES[0];
  const totalLines = countBareMetalLines();
  const audit = useMemo(() => runDynamicAudit(BARE_METAL_FILES), []);

  const handleCopy = () => {
    try {
      void navigator.clipboard.writeText(file.content);
      setCopied(true);
      setTimeout(() => setCopied(false), 1600);
    } catch {
      // ignore clipboard restrictions
    }
  };

  const handleCopyScript = () => {
    try {
      void navigator.clipboard.writeText(buildInstallerScript());
      setCopiedScript(true);
      setTimeout(() => setCopiedScript(false), 1800);
    } catch {
      // ignore clipboard restrictions
    }
  };

  const handleDownloadSingle = () => {
    const baseName = file.name.split("/").pop() || file.name;
    downloadTextFile(baseName, file.content);
  };

  return (
    <div className="space-y-5">
      <div className="flex flex-wrap items-start justify-between gap-4 border-b border-[#232c3a] pb-4">
        <div className="max-w-2xl">
          <h2 className="text-lg font-semibold text-slate-100">
            CaillouOS 0.9.5 — Bureau Fluide, Clic Droit &amp; Audit CI ({BARE_METAL_FILES.length} fichiers · {totalLines} lignes)
          </h2>
          <p className="text-xs md:text-sm text-slate-400 mt-1 leading-relaxed">
            Vrai noyau x86 bootable dans <span className="font-mono text-slate-200">QEMU</span> (<span className="font-mono text-slate-200">-accel kvm / tcg</span>) :
            curseur VRAM rapide (<span className="font-mono text-slate-200">rep movsl</span>),
            <span className="text-slate-200"> clic droit contextuel partout</span> (bureau, icônes, ancrage gauche/droite, fichiers, terminal, notes, barre),
            8 apps natives, <span className="font-mono text-slate-200">tests/audit.sh</span> et <span className="font-mono text-slate-200">GitHub Actions</span>.
          </p>
        </div>

        <div className="flex flex-wrap items-center gap-2 shrink-0">
          <button
            type="button"
            onClick={() => setShowAudit((v) => !v)}
            className="inline-flex items-center gap-2 px-3.5 py-2.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-slate-100 text-xs font-medium cursor-pointer whitespace-nowrap transition-colors"
          >
            <ShieldCheck className="w-4 h-4 text-emerald-400" />
            {showAudit ? "Masquer l'audit" : "Voir l'audit"}
          </button>
          <button
            type="button"
            onClick={handleCopyScript}
            className="inline-flex items-center gap-2 px-3.5 py-2.5 rounded-lg border border-[#2c384a] hover:bg-[#1a2230] text-slate-100 text-xs font-medium cursor-pointer whitespace-nowrap transition-colors"
          >
            {copiedScript ? (
              <Check className="w-4 h-4 text-emerald-400" />
            ) : (
              <Copy className="w-4 h-4 text-sky-400" />
            )}
            {copiedScript ? "Script copié !" : "Copier le script"}
          </button>
          <button
            type="button"
            onClick={() =>
              downloadTextFile(
                "build-caillou-kernel.sh",
                buildInstallerScript(),
                "text/x-shellscript;charset=utf-8"
              )
            }
            className="inline-flex items-center gap-2 px-4 py-2.5 rounded-lg bg-emerald-500 hover:bg-emerald-400 text-slate-950 text-xs font-semibold cursor-pointer whitespace-nowrap transition-colors"
          >
            <Download className="w-4 h-4" />
            Télécharger build-caillou-kernel.sh
          </button>
        </div>
      </div>

      {showAudit && (
        <div className="bg-[#121720] border border-[#232c3a] rounded-xl p-4 space-y-3">
          <div className="flex flex-wrap items-center justify-between gap-2">
            <div className="flex items-center gap-2">
              <ShieldCheck className="w-4 h-4 text-emerald-400 shrink-0" />
              <span className="text-sm font-semibold text-slate-100">Audit dynamique en direct</span>
              <span className="text-xs font-mono text-slate-400">
                ({audit.okCount} OK · {audit.warnCount} alerte · {audit.failCount} erreur)
              </span>
            </div>
            <div className="text-xs font-mono text-slate-400 tabular-nums">
              {audit.cCount} .c · {audit.asmCount} .s · {audit.headerCount} .h · {audit.globalFunctions} fns · ~{audit.estBssMB}/{audit.mappedMB} Mo
            </div>
          </div>
          <div className="grid grid-cols-1 md:grid-cols-2 gap-2">
            {audit.checks.map((c) => (
              <div
                key={c.id}
                className="flex items-start gap-2.5 px-3 py-2 rounded-lg bg-[#0d1118] border border-[#1d2635]"
              >
                {c.status === "ok" ? (
                  <CheckCircle2 className="w-4 h-4 text-emerald-400 shrink-0 mt-0.5" />
                ) : c.status === "warn" ? (
                  <AlertTriangle className="w-4 h-4 text-amber-400 shrink-0 mt-0.5" />
                ) : (
                  <XCircle className="w-4 h-4 text-rose-400 shrink-0 mt-0.5" />
                )}
                <div className="min-w-0">
                  <div className="text-xs font-medium text-slate-200">{c.label}</div>
                  <div className="text-[11px] text-slate-400 font-mono truncate">{c.detail}</div>
                </div>
              </div>
            ))}
          </div>
        </div>
      )}

      {/* Quick launch command */}
      <div className="bg-[#121720] border border-[#232c3a] rounded-xl px-4 py-3 flex items-center gap-3 text-xs font-mono text-slate-300 overflow-x-auto">
        <Terminal className="w-4 h-4 text-sky-400 shrink-0" />
        <code className="whitespace-nowrap">
          cd ~/Téléchargements &amp;&amp; rm -rf caillou-kernel &amp;&amp; bash &quot;$(ls -t build-caillou-kernel*.sh | head -n1)&quot; &amp;&amp; cd caillou-kernel &amp;&amp; make audit &amp;&amp; make qemu
        </code>
      </div>

      {/* Grouped Modular Tree + Code Viewer */}
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 items-start">
        <div className="lg:col-span-4 bg-[#121720] border border-[#232c3a] rounded-xl p-3 space-y-3 max-h-[560px] overflow-y-auto os-scroll">
          {GROUPS.map((group) => {
            const entries = BARE_METAL_FILES.filter((f) => f.group === group);
            if (entries.length === 0) return null;
            return (
              <div key={group} className="space-y-1">
                <div className="flex items-center gap-1.5 px-2 text-[11px] font-mono text-slate-400">
                  <Folder className="w-3.5 h-3.5 text-amber-300/80 shrink-0" />
                  <span>{group === "build" ? "racine / build" : `${group}/`}</span>
                </div>
                {entries.map((f) => {
                  const active = f.name === file.name;
                  const shortName = f.name.includes("/") ? f.name.split("/").pop() : f.name;
                  return (
                    <button
                      key={f.name}
                      type="button"
                      onClick={() => setSelectedName(f.name)}
                      className={`w-full text-left px-3 py-2 rounded-lg transition-colors cursor-pointer ${
                        active
                          ? "bg-[#1c2638] text-sky-200"
                          : "hover:bg-[#171f2d] text-slate-300"
                      }`}
                    >
                      <div className="flex items-center justify-between gap-2">
                        <span className="text-xs font-mono font-semibold truncate">{shortName}</span>
                        <span className="text-[10px] font-mono text-slate-500 tabular-nums shrink-0">
                          {f.content.split("\n").length} l.
                        </span>
                      </div>
                      <p className="text-[11px] text-slate-400 mt-0.5 leading-snug">{f.summary}</p>
                    </button>
                  );
                })}
              </div>
            );
          })}
        </div>

        <div className="lg:col-span-8 bg-[#121720] border border-[#232c3a] rounded-xl flex flex-col overflow-hidden">
          <div className="flex items-center justify-between gap-2 px-4 py-2.5 border-b border-[#232c3a] bg-[#151b26]">
            <div className="min-w-0">
              <span className="text-xs font-mono text-slate-100">{file.name}</span>
              <span className="ml-2 text-[11px] font-mono text-slate-500 tabular-nums">
                {file.content.split("\n").length} lignes
              </span>
            </div>
            <div className="flex items-center gap-2 shrink-0">
              <button
                type="button"
                onClick={handleCopy}
                className="inline-flex items-center gap-1.5 px-2.5 py-1.5 rounded-md border border-[#2c384a] hover:bg-[#222c3c] text-xs text-slate-200 cursor-pointer"
              >
                {copied ? <Check className="w-3.5 h-3.5 text-emerald-400" /> : <Copy className="w-3.5 h-3.5" />}
                {copied ? "Copié" : "Copier"}
              </button>
              <button
                type="button"
                onClick={handleDownloadSingle}
                className="inline-flex items-center gap-1.5 px-2.5 py-1.5 rounded-md border border-[#2c384a] hover:bg-[#222c3c] text-xs text-slate-200 cursor-pointer"
              >
                <Download className="w-3.5 h-3.5 text-sky-300" />
                Télécharger
              </button>
            </div>
          </div>
          <pre className="p-4 overflow-auto os-scroll max-h-[520px] bg-[#0d1118] text-xs font-mono text-slate-200 leading-relaxed">
            <code>{file.content}</code>
          </pre>
        </div>
      </div>
    </div>
  );
}
