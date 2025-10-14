#!/bin/bash

# This script automates the full workflow:
# 1. Generates a test case with specified parameters using testcase_gen.py.
# 2. Runs run1.sh to encode the problem into CNF.
# 3. Runs MiniSat to find a solution.
# 4. Runs run2.sh to decode the SAT output into a metromap.
# 5. Runs format_checker.py to validate the final output.

# Exit immediately if a command exits with a non-zero status.
set -e

# --- Default Parameters ---
N_VAL=10
M_VAL=10
K_VAL=1
J_VAL=1
MODE="constructive"
PREFIX="case"

# --- Functions ---
usage() {
    echo "Usage: $0 [-N <int>] [-M <int>] [-K <int>] [-J <int>] [--mode <string>] [--prefix <string>]"
    echo "  -N:       Number of grid columns (default: $N_VAL)"
    echo "  -M:       Number of grid rows (default: $M_VAL)"
    echo "  -K:       Number of metro lines (default: $K_VAL)"
    echo "  -J:       Maximum number of turns (default: $J_VAL)"
    echo "  --mode:   Testcase generation mode (default: $MODE)"
    echo "  --prefix: Prefix for the generated testcase files (default: $PREFIX)"
    exit 1
}

# --- Argument Parsing ---
while [[ $# -gt 0 ]]; do
    key="$1"
    case $key in
        -N) N_VAL="$2"; shift; shift ;;
        -M) M_VAL="$2"; shift; shift ;;
        -K) K_VAL="$2"; shift; shift ;;
        -J) J_VAL="$2"; shift; shift ;;
        --mode) MODE="$2"; shift; shift ;;
        --prefix) PREFIX="$2"; shift; shift ;;
        *)  echo "Unknown option: $1"; usage ;;
    esac
done

# --- File Basename ---
# The test case generator creates files like <prefix>_000.city
BASENAME="${PREFIX}_000"

# --- Pre-flight Checks ---
command -v python3 >/dev/null 2>&1 || { echo >&2 "Error: python3 is not installed or not in PATH."; exit 1; }
command -v minisat >/dev/null 2>&1 || { echo >&2 "Error: minisat is not installed or not in PATH."; exit 1; }
[ -f testcase_gen.py ] || { echo >&2 "Error: testcase_gen.py not found."; exit 1; }
[ -x run1.sh ] || { echo >&2 "Error: run1.sh is not executable or not found."; exit 1; }
[ -x run2.sh ] || { echo >&2 "Error: run2.sh is not executable or not found."; exit 1; }
[ -f format_checker.py ] || { echo >&2 "Error: format_checker.py not found."; exit 1; }


# --- Main Execution ---
echo "================================================="
echo "Starting Full Test Pipeline with parameters:"
echo "N=$N_VAL, M=$M_VAL, K=$K_VAL, J=$J_VAL"
echo "Mode: $MODE"
echo "File Prefix: $PREFIX (Basename: $BASENAME)"
echo "================================================="

echo
echo "--- [Step 1/5] Generating test case ---"
# python3 testcase_gen.py --N ${N_VAL} --M ${M_VAL} --K ${K_VAL} --J ${J_VAL} --mode ${MODE} --prefix ${PREFIX}
echo "Generated ${BASENAME}.city"

echo
echo "--- [Step 2/5] Encoding to CNF (run1.sh) ---"
./run1.sh ${BASENAME}

echo
echo "--- [Step 3/5] Running MiniSat ---"
# Run minisat and capture its exit code. The `|| true` prevents `set -e` from exiting on non-zero codes.
minisat ${BASENAME}.satinput ${BASENAME}.satoutput || EXIT_CODE=$?
# If EXIT_CODE is not set (because minisat returned 0), default it to 0.
EXIT_CODE=${EXIT_CODE:-0}

echo "MiniSat finished with exit code ${EXIT_CODE}."

# Minisat returns 10 for SAT, 20 for UNSAT. Other non-zero codes are actual errors.
if [[ ${EXIT_CODE} -ne 0 && ${EXIT_CODE} -ne 10 && ${EXIT_CODE} -ne 20 ]]; then
    echo "Error: MiniSat returned an unexpected error code."
    exit ${EXIT_CODE}
fi

echo
echo "--- [Step 4/5] Decoding SAT output (run2.sh) ---"
./run2.sh ${BASENAME}

echo
echo "--- [Step 5/5] Checking final format and validity ---"
python3 format_checker.py ${BASENAME}

echo
echo "================================================="
echo "Pipeline finished successfully."
echo "Final result from format_checker.py is shown above."
echo "================================================="

