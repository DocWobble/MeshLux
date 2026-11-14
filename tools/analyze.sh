#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
export JAVA_HOME="$root/toolchain/jdk-25.0.5+8"
export PATH="$JAVA_HOME/bin:$PATH"
mkdir -p "$root/analysis/ghidra" "$root/analysis/projects"
exec "$root/toolchain/ghidra_12.2_PUBLIC/support/analyzeHeadless" \
  "$root/analysis/projects" Meshmixer \
  -import "$root/evidence/installed/meshmixer.exe" \
  -scriptPath "$root/tools/ghidra" \
  -postScript ExportReconstruction.java "$root/analysis/ghidra" \
  -analysisTimeoutPerFile 1800 -max-cpu 4 \
  -log "$root/analysis/ghidra-analysis.log" \
  -scriptlog "$root/analysis/ghidra-script.log"
