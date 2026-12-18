#!/bin/bash
set -eu
cpu=${CPU:-0}

echo "pages,ns_per_access"

for pages in 1 2 4 8 16 32 64 128 256 512 1024 2048 4096
do
    taskset -c "$cpu" ./tlb "$pages" "$(( 4194304 / pages ))"
done
