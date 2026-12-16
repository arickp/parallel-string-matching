# Parallel String Matching

Serial and OpenMP implementations of Knuth-Morris-Pratt (KMP) text search in C. Both report one-based line and byte-column positions, including overlapping matches. The project connects string-search algorithms with work decomposition, concurrency, and correctness testing.

[Historical write-up (PDF)](docs/historical-report.pdf) - the original seven-page report, with student ID and course headers removed. It documents the historical implementation and measurements; the restored code differs as explained below.

## Build and run

Requires a C compiler, Make, Python 3.8+ for tests, and an OpenMP runtime.

- macOS with Apple Clang: install `libomp` using Homebrew. The Makefile locates it via `brew --prefix libomp`; set `LIBOMP_PREFIX` for a custom installation.
- Linux with GCC: install GCC and its OpenMP runtime using your distribution's packages. The Makefile uses `-fopenmp`.

```sh
./scripts/build.sh
./kmp_serial examples/sample.txt search
OMP_NUM_THREADS=4 ./kmp -i examples/sample.txt search
./scripts/test.sh
./scripts/run_examples.sh
```

`-i` enables case-insensitive byte matching. A file path and a nonempty pattern are required. Output highlights each match, then reports timings. `make clean` removes build artifacts.

## Algorithm and restoration

KMP builds a prefix table in O(m), avoiding repeated comparisons after a partial match. The serial implementation streams the file. The restored parallel implementation loads the input and builds a line index, assigns disjoint ranges of match-start positions to tasks, and scans an extra m-1 bytes beyond each range. Each task writes to its own result list; merging in task order gives deterministic results without shared-result races or duplicate matches.

Restoration testing exposed missed overlapping matches at thread boundaries in the archived implementation. The parallel scan and merge were replaced to fix that issue and remove the original lock handoff. Empty patterns are rejected before prefix-table allocation. Tests compare both programs with an independent overlapping-search oracle across 1, 2, 4, and 8 threads, including multiline patterns, tiny/empty files, case folding, buffer boundaries, and seeded generated inputs: 121 checks total.

The parallel version requires the file and line index to fit in memory and supports files smaller than UINT_MAX bytes. Positions and case folding are byte-oriented, not Unicode-aware. Extra threads can be slower on small inputs. Parallel timing includes input loading/indexing, whereas serial timing uses streamed input; the numbers are not evidence of a guaranteed speedup.

## Historical report

[Report source](docs/historical-report.tex) and [bibliography](docs/references.bib) preserve the original analysis. They describe the historical implementation and measurements, not the restored algorithm or current-machine performance. Optional report compilation requires LaTeX and the packages named in the source; it is separate from the software build.

The implementation credits CLRS's KMP algorithm and Evans and Ghanemi's parallel-string-matching work in its source and bibliography. Bibliographic references are retained. Bundled textbook source collections and external full-text sample corpora are not included.

## License

[MIT License](LICENSE), copyright Eric Popelka. Literature citations retain their attribution.
