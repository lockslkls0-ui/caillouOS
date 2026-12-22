import { useEffect, useRef, useState } from "react";
import { AVAILABLE_COMMANDS } from "../os/kernel";
import type { TerminalLine } from "../os/types";

interface TerminalViewProps {
  cwd: string;
  currentUser: "lockss" | "root";
  lines: TerminalLine[];
  onRun: (cmd: string) => void;
}

const QUICK_CMDS = [
  "help",
  "ls -l /home/lockss",
  "exec /bin/demo-game",
  "exec /home/lockss/suspect",
  "sign /home/lockss/suspect",
  "ring3 outb",
  "cat /etc/security.conf",
  "mutex off",
  "mutex on",
  "pci",
  "net",
];

export function TerminalView({ cwd, currentUser, lines, onRun }: TerminalViewProps) {
  const [input, setInput] = useState("");
  const [history, setHistory] = useState<string[]>([]);
  const [histIdx, setHistIdx] = useState(-1);
  const bottomRef = useRef<HTMLDivElement | null>(null);
  const inputRef = useRef<HTMLInputElement | null>(null);

  useEffect(() => {
    bottomRef.current?.scrollIntoView({ behavior: "smooth" });
  }, [lines]);

  const submit = (cmd: string) => {
    if (cmd.trim()) {
      setHistory((h) => [cmd, ...h.slice(0, 40)]);
    }
    setHistIdx(-1);
    setInput("");
    onRun(cmd);
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLInputElement>) => {
    if (e.key === "Enter") {
      e.preventDefault();
      submit(input);
    } else if (e.key === "ArrowUp") {
      e.preventDefault();
      const next = Math.min(history.length - 1, histIdx + 1);
      if (next >= 0 && history[next]) {
        setHistIdx(next);
        setInput(history[next]);
      }
    } else if (e.key === "ArrowDown") {
      e.preventDefault();
      const next = histIdx - 1;
      if (next < 0) {
        setHistIdx(-1);
        setInput("");
      } else {
        setHistIdx(next);
        setInput(history[next]);
      }
    } else if (e.key === "Tab") {
      e.preventDefault();
      const trimmed = input.trim();
      const match = AVAILABLE_COMMANDS.find((c) => c.startsWith(trimmed));
      if (match) setInput(match + " ");
    }
  };

  return (
    <div
      className="flex flex-col h-full min-h-0 bg-[#10141c] border border-[#232c3a] rounded-xl overflow-hidden"
      onClick={() => inputRef.current?.focus()}
    >
      {/* Quick commands strip */}
      <div className="flex items-center gap-1.5 px-3 py-2 border-b border-[#232c3a] bg-[#141a24] overflow-x-auto os-scroll">
        <span className="text-[11px] text-slate-400 shrink-0 mr-1">Essayer :</span>
        {QUICK_CMDS.map((cmd) => (
          <button
            key={cmd}
            type="button"
            onClick={(e) => {
              e.stopPropagation();
              submit(cmd);
            }}
            className="px-2.5 py-1 rounded-md text-[11px] font-mono bg-[#1c2432] hover:bg-[#263144] text-slate-200 whitespace-nowrap shrink-0 cursor-pointer transition-colors"
          >
            {cmd}
          </button>
        ))}
      </div>

      {/* Output area */}
      <div className="flex-1 overflow-y-auto os-scroll p-4 font-mono text-xs md:text-[13px] leading-relaxed space-y-2">
        {lines.map((line) => (
          <div key={line.id} className="whitespace-pre-wrap break-words">
            {line.kind === "cmd" ? (
              <div>
                <span className={line.prompt?.startsWith("#") ? "text-amber-300" : "text-emerald-400"}>
                  {line.prompt?.startsWith("#") ? "root@caillou" : "lockss@caillou"}
                </span>
                <span className="text-slate-500">:</span>
                <span className="text-sky-400">{line.prompt?.replace(/^[#$]/, "")}</span>
                <span className="text-slate-500">{line.prompt?.startsWith("#") ? "# " : "$ "}</span>
                <span className="text-slate-100">{line.text}</span>
              </div>
            ) : line.kind === "err" ? (
              <div className="text-rose-400">{line.text}</div>
            ) : line.kind === "sys" ? (
              <div className="text-amber-300">{line.text}</div>
            ) : (
              <div className="text-slate-300">{line.text}</div>
            )}
          </div>
        ))}
        <div ref={bottomRef} />
      </div>

      {/* Prompt input */}
      <div className="flex items-center gap-2 px-4 py-3 border-t border-[#232c3a] bg-[#0e1219] font-mono text-xs md:text-[13px]">
        <span className={currentUser === "root" ? "text-amber-300 shrink-0" : "text-emerald-400 shrink-0"}>
          {currentUser}@caillou
        </span>
        <span className="text-slate-500 shrink-0">:</span>
        <span className="text-sky-400 shrink-0 max-w-[140px] truncate">{cwd}</span>
        <span className="text-slate-500 shrink-0">{currentUser === "root" ? "#" : "$"}</span>
        <input
          ref={inputRef}
          type="text"
          value={input}
          onChange={(e) => setInput(e.target.value)}
          onKeyDown={handleKeyDown}
          autoFocus
          spellCheck={false}
          placeholder="Tape help, exec, sign, chmod, ring3, mutex, pci, net..."
          className="flex-1 bg-transparent text-slate-100 placeholder:text-slate-600 focus:outline-none min-w-0"
        />
      </div>
    </div>
  );
}
