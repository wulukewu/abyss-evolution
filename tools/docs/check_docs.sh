#!/usr/bin/env bash
# Strict Doxygen pass that fails on any undocumented symbol or documentation error.
# Usage: tools/docs/check_docs.sh   (run from anywhere; needs doxygen 1.9.8 and graphviz)
#
# The published site keeps EXTRACT_ALL = YES so every symbol gets a page, but Doxygen then
# silently disables WARN_IF_UNDOCUMENTED and WARN_NO_PARAMDOC. This pass turns extraction
# back off, skips the graphs and source pages, and fails when the warning log is not empty.
set -euo pipefail

cd "$(dirname "$0")/../.."
out=build/docs-check
mkdir -p "$out"

{
    cat Doxyfile
    echo "OUTPUT_DIRECTORY = $out"
    echo "WARN_LOGFILE     = $out/warnings.log"
    echo "EXTRACT_ALL      = NO"
    echo "CLASS_GRAPH      = NO"
    echo "COLLABORATION_GRAPH = NO"
    echo "CALL_GRAPH       = NO"
    echo "CALLER_GRAPH     = NO"
    echo "GRAPHICAL_HIERARCHY = NO"
    echo "SOURCE_BROWSER   = NO"
    echo "QUIET            = YES"
} | doxygen -

count=$(grep -c 'warning:' "$out/warnings.log" || true)
if [ "$count" -ne 0 ]; then
    cat "$out/warnings.log"
    echo "Documentation check failed: $count warning(s). Document the symbols above (see AGENTS.md)." >&2
    exit 1
fi
echo "Documentation check passed: no undocumented symbols."
