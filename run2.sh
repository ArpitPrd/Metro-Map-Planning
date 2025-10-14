#!/bin/bash

# This script runs the SAT decoder.
# It takes a single argument, the basename of the test case.
# Usage: ./run2.sh <basename>
# Example: ./run2.sh test
#   - Reads: test.city, test.satoutput
#   - Produces: test.metromap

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
SATOUTPUT_FILE="${BASENAME}.satoutput"
METROMAP_FILE="${BASENAME}.metromap"

# --- Pre-flight Checks ---
if [ ! -f "$CITY_FILE" ]; then
    echo "Error: Input file '${CITY_FILE}' not found."
    exit 1
fi

if [ ! -f "$SATOUTPUT_FILE" ]; then
    echo "Error: MiniSat output file '${SATOUTPUT_FILE}' not found."
    echo "Please run MiniSat on ${BASENAME}.satinput first."
    exit 1
fi

if [ ! -x "decoder" ]; then
    echo "Error: The 'decoder' executable was not found. Please run ./compile.sh first."
    exit 1
fi

# --- Main Execution ---
echo "--- [Decoding] Running decoder on ${SATOUTPUT_FILE} ---"
./decoder "${CITY_FILE}" "${SATOUTPUT_FILE}" "${METROMAP_FILE}"
echo "--- [Success] Created final output file: ${METROMAP_FILE} ---"
