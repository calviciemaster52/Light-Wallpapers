#!/bin/bash
# Deja el repositorio público igual que el taller: pasar.sh <carpeta del público>. Solo cambia archivos; revisarlos, guardarlos y subirlos es cosa de una persona.
# Se copia lo que está guardado en git, no lo que haya suelto en la carpeta. Lo que solo es del taller se queda aquí.
set -e; aqui=$(cd "$(dirname "$0")/.." && pwd); alli=$(cd "${1:?Falta la carpeta del repositorio público}" && pwd)
git -C "$alli" remote get-url origin | grep -qiE '/light-wallpapers(\.git)?$' || { echo 'Esa carpeta no es la del repositorio público.'; exit 1; }
[ -z "$(git -C "$alli" status --porcelain)" ] || { echo 'El repositorio público tiene cambios sin guardar.'; exit 1; }
fuera=(':!servidor' ':!novedades/v6.2.md' ':!novedades/v6.3.md' ':!novedades/v7.0.md' ':!novedades/v7.1.md')      # el servidor de cuentas y las notas de versiones que el público no tiene
git -C "$alli" rm -rqf --ignore-unmatch . ; mkdir -p "$alli"; git -C "$aqui" archive HEAD -- . "${fuera[@]}" | tar -x -C "$alli"; git -C "$alli" add -A
if grep -rIlE '^-----BEGIN ([A-Z]+ )?PRIVATE KEY-----|gh[opsu]_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9]{20}' "$alli" --exclude-dir=.git; then echo 'Hay algo que parece una clave: míralo antes de guardar nada.'; exit 1; fi
git -C "$alli" status --short; echo "Listo para revisar en $alli."
