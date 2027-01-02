#!/bin/bash
# Lo que no necesita Windows: guiones, comportamientos, recetas, modelos 3D, buscador y lo que contesta el servidor. Se lanza desde la raíz, en Linux. Un minuto.
set -e; o=$(mktemp -d); trap 'rm -rf "$o"' EXIT; c="g++ -std=c++20 -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc"; hilos=()
for t in prueba comportamientos recetas; do $c -g "pruebas/guion/$t.cpp" src/guion*.cpp -o "$o/$t" & hilos+=($!); done
$c -g pruebas/malla/prueba.cpp src/malla.cpp -o "$o/malla" & hilos+=($!); $c -Wall -Wextra pruebas/entender/prueba.cpp -o "$o/entender" & hilos+=($!); $c pruebas/json/prueba.cpp -o "$o/json" & hilos+=($!)
for h in "${hilos[@]}"; do wait "$h"; done      # uno a uno: así un fallo al compilar no pasa de largo
"$o/entender"; "$o/json"; "$o/malla"; "$o/prueba"; "$o/comportamientos"; "$o/recetas" escribir pruebas/guion/muestras.txt
git diff --exit-code pruebas/guion/muestras.txt || { echo '::error::Las muestras no están al día: súbelas tal como han quedado'; exit 1; }
echo 'Lenguaje, modelos y buscador: todo bien.'
