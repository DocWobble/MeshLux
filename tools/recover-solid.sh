#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
export JAVA_HOME="$root/toolchain/jdk-25.0.5+8"
export PATH="$JAVA_HOME/bin:$PATH"
exec "$root/toolchain/ghidra_12.2_PUBLIC/support/analyzeHeadless" \
 "$root/analysis/targeted-projects" MeshmixerTargeted \
 -process meshmixer.exe -noanalysis -readOnly \
 -scriptPath "$root/tools/ghidra" \
 -postScript ExportSolidPipeline.java "$root/analysis/make-solid" -max-cpu 2
