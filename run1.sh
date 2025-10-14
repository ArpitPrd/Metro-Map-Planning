#!/bin/bash

# This script runs the SAT encoder.
# It takes a single argument, the basename of the test case.
# Usage: ./run1.sh <basename>
# Example: ./run1.sh test
#   - Reads: test.city
#   - Produces: test.satinput

# Exit immediately if a command exits with a non-zero status.
set -e

# --- Argument Check ---
if [ "$#" -ne 1 ]; then
    echo "Usage: $0 <basename>"
    echo "Example: $0 test"
    exit 1
fi

BASENAME=$1
CITY_FILE="${BASENAME}.city"
SATINPUT_FILE="${BASENAME}.satinput"

# --- Pre-flight Checks ---
if [ ! -f "$CITY_FILE" ]; then
    echo "Error: Input file '${CITY_FILE}' not found."
    exit 1
fi

if [ ! -x "solver" ]; then
    echo "Error: The 'solver' executable was not found. Please run ./compile.sh first."
    exit 1
fi

# --- Main Execution ---
echo "--- [Encoding] Running solver on ${CITY_FILE} ---"
./solver "${CITY_FILE}" "${SATINPUT_FILE}"
echo "--- [Success] Created MiniSat input file: ${SATINPUT_FILE} ---"
