#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make
mkdir -p build
./kmp_serial examples/sample.txt search > build/serial.out
OMP_NUM_THREADS=4 OMP_DYNAMIC=FALSE ./kmp -i examples/sample.txt search > build/parallel.out
printf 'Wrote build/serial.out and build/parallel.out\n'
