#!/bin/bash
# run.sh "<lab args>" ... : runs each configuration on the dev set, one line per configuration
cd "$(dirname "$0")/.."
for a in "$@"; do printf '%-26s' "$a"; build/lab $a ${F:-corpus/dev/*} | awk '{ if($1=="TOTAL") print $0; else if($1 ~ /sao|wikip|wikis|air|HDFS|msgs/) printf "%s ",$3 }'; done
