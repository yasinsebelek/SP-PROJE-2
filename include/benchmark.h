/*
 * benchmark.h - Four-method POSIX and C stdio I/O copy benchmark declaration.
 */
#ifndef BENCHMARK_H
#define BENCHMARK_H

/* Runs all four copy methods (or a single -m method) and verifies output correctness. */
int cmd_mycat_bench(int argc, char *const *argv);

#endif
