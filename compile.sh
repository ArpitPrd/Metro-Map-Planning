#!/bin/bash

# This script compiles the C++ solver (encoder) and decoder.
# It uses g++ and the C++11 standard, creating executables named 'solver' and 'decoder'.

# Exit immediately if a command exits with a non-zero status.
set -e

echo "Compiling solver.cpp into ./solver ..."
g++ -std=c++11 -o solver both_scene_solver.cpp

echo "Compiling decoder.cpp into ./decoder ..."
g++ -std=c++11 -o decoder decoder.cpp

echo "Compilation successful."
echo "Executables './solver' and './decoder' created."

