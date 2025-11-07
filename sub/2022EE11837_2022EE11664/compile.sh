#!/bin/bash

set -e

echo "Compiling solver.cpp into ./solver ..."
g++ -std=c++11 -o solver new_solver.cpp

echo "Compiling decoder.cpp into ./decoder ..."
g++ -std=c++11 -o decoder decoder.cpp

echo "Compilation successful."
echo "Executables './solver' and './decoder' created."

