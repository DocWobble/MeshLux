#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
export JAVA_HOME="$root/toolchain/jdk-25.0.5+8"
export PATH="$JAVA_HOME/bin:$PATH"
mkdir -p "$root/analysis/targeted" "$root/analysis/targeted-projects"
exec "$root/toolchain/ghidra_12.2_PUBLIC/support/analyzeHeadless" \
 "$root/analysis/targeted-projects" MeshmixerTargeted \
 -import "$root/evidence/installed/meshmixer.exe" -noanalysis \
 -scriptPath "$root/tools/ghidra" \
 -postScript ExportReconstruction.java "$root/analysis/targeted" "$root/analysis/targeted-addresses.txt" \
 -max-cpu 2 -log "$root/analysis/targeted-analysis.log"
