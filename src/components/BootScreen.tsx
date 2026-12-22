import { useEffect, useState } from "react";

interface BootScreenProps {
  onDone: () => void;
}

const BOOT_LINES = [
  "[0.00] BIOS/UEFI -> Chargeur Multiboot2 détecté (magic 0x36D76289)",
  "[0.12] Chargement de caillou-kernel à 0x00100000",
  "[0.24] Initialisation GDT / IDT (IRQ0, IRQ1, IRQ14, INT 0x80, INT 14)",
  "[0.38] Pagination mémoire : 64 frames x 4 Ko (256 Ko RAM virtuelle)",
  "[0.52] Ordonnanceur préemptif Round-Robin actif (quantum = 4 ticks)",
  "[0.66] Montage VFS persistant : /, /boot, /etc, /home/lockss, /proc",
  "[0.80] Démarrage shell interactif & moniteurs noyau...",
];

export function BootScreen({ onDone }: BootScreenProps) {
  const [count, setCount] = useState(1);

  useEffect(() => {
    const iv = window.setInterval(() => {
      setCount((c) => {
        if (c >= BOOT_LINES.length) {
          clearInterval(iv);
          return c;
        }
        return c + 1;
      });
    }, 95);
    const done = window.setTimeout(onDone, 920);
    return () => {
      clearInterval(iv);
      clearTimeout(done);
    };
  }, [onDone]);

  return (
    <div
      onClick={onDone}
      className="fixed inset-0 z-50 bg-[#0c0f14] text-slate-200 flex items-center justify-center p-6 cursor-pointer"
    >
      <div className="w-full max-w-2xl space-y-4">
        <div className="flex items-center justify-between border-b border-[#232c3a] pb-3">
          <h1 className="text-lg font-semibold text-slate-100">CaillouOS Kernel Lab</h1>
          <span className="text-xs font-mono text-slate-400">booting · cliquer pour passer</span>
        </div>
        <div className="font-mono text-xs md:text-sm space-y-1.5 text-slate-300">
          {BOOT_LINES.slice(0, count).map((line, i) => (
            <div key={i} className={i === count - 1 ? "text-emerald-400" : "text-slate-300"}>
              {line}
            </div>
          ))}
        </div>
      </div>
    </div>
  );
}
