#!/usr/bin/env bash
set -euo pipefail

PASS=0
WARN=0
FAIL=0
REPORT="tests/audit-report.txt"
mkdir -p tests

ok()   { echo "[OK]   $1"; echo "[OK]   $1" >> "$REPORT"; PASS=$((PASS + 1)); }
warn() { echo "[WARN] $1"; echo "[WARN] $1" >> "$REPORT"; WARN=$((WARN + 1)); }
fail() { echo "[FAIL] $1"; echo "[FAIL] $1" >> "$REPORT"; FAIL=$((FAIL + 1)); }

{
  echo "=== Rapport d'audit dynamique CaillouOS ==="
  echo "Date : $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
  echo ""
} > "$REPORT"

# 1. Verification couverture dynamique du Makefile (tous futurs .c/.s)
MISSING=0
while IFS= read -r f; do
  rel="${f#./}"
  if ! grep -qF "$rel" Makefile; then
    fail "Fichier absent du Makefile : $rel"
    MISSING=$((MISSING + 1))
  fi
done < <(find . -maxdepth 4 \( -name "*.c" -o -name "*.s" \) ! -path "./build/*" | sort)
[ "$MISSING" -eq 0 ] && ok "Couverture Makefile : 100% des .c/.s sont compiles"

# 2. Pile non executable sur tous les fichiers ASM
ASM_BAD=0
while IFS= read -r f; do
  if ! grep -q ".note.GNU-stack" "$f"; then
    fail "Section .note.GNU-stack manquante : $f"
    ASM_BAD=$((ASM_BAD + 1))
  fi
done < <(find . -maxdepth 4 -name "*.s" ! -path "./build/*" | sort)
[ "$ASM_BAD" -eq 0 ] && ok "Securite pile ASM : .note.GNU-stack present partout"

# 3. Audit statique Python (ASCII UI, braces, LibC interdite, icones, symboles)
if python3 - << 'PYEOF'
import os, re, sys

c_files, h_files = [], []
for root, dirs, files in os.walk("."):
    dirs[:] = [d for d in dirs if d not in ("build", ".git")]
    for name in sorted(files):
        p = os.path.join(root, name).lstrip("./")
        if name.endswith(".c"): c_files.append(p)
        elif name.endswith(".h"): h_files.append(p)

issues = []
warns = []
total_lines = 0

forbidden = [
    (r'#include\s*<stdio\.h>', "include stdio.h interdit en bare-metal"),
    (r'#include\s*<stdlib\.h>', "include stdlib.h interdit en bare-metal"),
    (r'\bprintf\s*\(', "printf() interdit (utiliser kputs)"),
    (r'\bmalloc\s*\(', "malloc() interdit (utiliser kmalloc)"),
    (r'/__udivdi3|\/\s*1024ULL', "division 64-bit risquant libgcc"),
]

for p in c_files + h_files:
    text = open(p, "r", encoding="utf-8").read()
    total_lines += text.count(chr(10)) + 1
    no_cmt = re.sub(r'/\*[\s\S]*?\*/', '', text)
    no_cmt_chr = re.sub(r"'(?:\\.|[^'\\])'", "X", no_cmt)
    for m in re.finditer(r'"((?:\\.|[^"\\])*)"', no_cmt_chr):
        if any(ord(ch) > 127 for ch in m.group(1)):
            issues.append(f"Non-ASCII dans UI {p}: {m.group(1)[:40]}")
        if chr(10) in m.group(1):
            issues.append(f"Saut de ligne brut dans chaine {p}")
    for pat, msg in forbidden:
        if re.search(pat, no_cmt):
            issues.append(f"{p}: {msg}")
    stripped = re.sub(r'"(?:\\.|[^"\\])*"', '""', no_cmt_chr)
    if stripped.count("{") != stripped.count("}"):
        issues.append(f"Accolades desequilibrees dans {p}")

# Verification icones 12x12 si presentes
if os.path.exists("drivers/fb.c"):
    fb = open("drivers/fb.c", "r", encoding="utf-8").read()
    m = re.search(r'app_icons\[(\d+)\]\[(\d+)\]\s*=\s*\{([\s\S]*?)\};', fb)
    if m:
        rows = re.findall(r'"([^"]*)"', m.group(3))
        bad = [r for r in rows if len(r) != int(m.group(2))]
        if bad:
            issues.append(f"Icones mal dimensionnees ({len(bad)} lignes)")

# Verification prototypes types.h -> definitions .c
all_c = chr(10).join(open(p, "r", encoding="utf-8").read() for p in c_files)
for hp in h_files:
    ht = open(hp, "r", encoding="utf-8").read()
    ht = re.sub(r'/\*[\s\S]*?\*/', '', ht)
    ht = re.sub(r'static\s+inline[\s\S]*?\r?\n\}', '', ht)
    ht = re.sub(r'typedef\s+[^;]+;', '', ht)
    for m in re.finditer(r'\b([a-zA-Z_]\w*)\s*\([^;]*\)\s*;', ht):
        fn = m.group(1)
        if not re.search(r'\b' + re.escape(fn) + r'\s*\([^;]*\)\s*\{', all_c):
            warns.append(f"Prototype sans definition : {fn} ({hp})")

# Budget pagination identity map (mm/paging.c)
mapped_mb = 0
if os.path.exists("mm/paging.c"):
    pg = open("mm/paging.c", "r", encoding="utf-8").read()
    tm = re.search(r'low_tables\[(\d+)\]', pg)
    if tm:
        mapped_mb = int(tm.group(1)) * 4

print(f"PY_METRICS files={len(c_files)+len(h_files)} lines={total_lines} mapped_mb={mapped_mb}")
for w in warns:
    print("PY_WARN " + w)
for e in issues:
    print("PY_FAIL " + e)
sys.exit(1 if issues else 0)
PYEOF
then
  ok "Audit statique Python (ASCII, LibC, braces, icones) OK"
else
  fail "Erreurs detectees par l'audit statique Python"
fi

# 4. Compilation stricte + controle taille memoire / paging
if command -v gcc >/dev/null 2>&1 && command -v nasm >/dev/null 2>&1; then
  if make clean >/dev/null 2>&1 && mkdir -p build && make all > build/compile.log 2>&1; then
    if grep -qi "warning:" build/compile.log; then
      warn "Compilation reussie avec avertissements (voir build/compile.log)"
      grep -i "warning:" build/compile.log | head -n 10 | tee -a "$REPORT"
    else
      ok "Compilation GCC/NASM stricte : 0 erreur, 0 warning"
    fi
    if command -v size >/dev/null 2>&1 && [ -f build/kernel.bin ]; then
      SIZE_OUT="$(size build/kernel.bin | tail -n 1)"
      echo "       Taille binaire : $SIZE_OUT" | tee -a "$REPORT"
    fi
    if command -v nm >/dev/null 2>&1 && [ -f build/kernel.bin ]; then
      KEND_HEX="$(nm build/kernel.bin | awk '/ _kernel_end$/{print $1}')"
      if [ -n "$KEND_HEX" ]; then
        KEND_DEC=$((16#$KEND_HEX))
        KEND_MB=$((KEND_DEC / 1048576))
        if [ "$KEND_DEC" -lt 29360128 ]; then
          ok "Budget memoire kernel : _kernel_end = 0x$KEND_HEX (~$KEND_MB Mo < 28 Mo marge sur 32 Mo)"
        else
          fail "Budget memoire depasse : _kernel_end = 0x$KEND_HEX (augmenter low_tables dans mm/paging.c)"
        fi
      fi
    fi
    if command -v readelf >/dev/null 2>&1 && [ -f build/kernel.bin ]; then
      if readelf -lW build/kernel.bin | grep -q "GNU_STACK.*RWE"; then
        fail "Segment GNU_STACK executable (RWE) detecte !"
      else
        ok "ELF GNU_STACK : non executable"
      fi
    fi
  else
    fail "Echec compilation (voir build/compile.log)"
    cat build/compile.log
  fi
else
  warn "gcc/nasm absents : etape de compilation ignoree"
fi

echo ""
echo "=== Resume : $PASS OK | $WARN WARN | $FAIL FAIL ==="
echo "Rapport sauvegarde dans $REPORT"
[ "$FAIL" -eq 0 ]
