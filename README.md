# CaillouOS 0.9.5 — Bureau Fluide, Clic Droit Contextuel, 8 Apps, ACPI & Suite d'Audit

## Commandes principales
- `make qemu` — compile l'ISO GRUB et lance QEMU accéléré (`-accel kvm -accel tcg` si KVM disponible, sinon `-accel tcg`, avec `zoom-to-fit=on`)
- `make audit` — lance l'audit dynamique évolutif (`tests/audit.sh`) et écrit `tests/audit-report.txt`
- `make selftest` — test de démarrage QEMU sans fenêtre via le port série COM1
- `make clean` — nettoie `build/`

## Sauvegarder sur GitHub
```bash
cd caillou-kernel
git init
git add .
git commit -m "CaillouOS 0.9.5 - Bureau fluide + clic droit + audit CI"
git branch -M main
git remote add origin https://github.com/TON_COMPTE/caillou-os.git
git push -u origin main
```
Le workflow `.github/workflows/ci.yml` compile et audite automatiquement chaque commit.
