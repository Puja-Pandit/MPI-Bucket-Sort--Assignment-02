/**
 * 159.735 Assignment 2 - Sequential Bucket Sort (no MPI)
 * Windows/Linux compatible. Use for Amdahl's Law baseline.
 *
 * Usage:  seq_bucketsort.exe [N]
 */

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>

#ifdef _WIN32
  #include <windows.h>
  double get_time() {
      LARGE_INTEGER freq, count;
      QueryPerformanceFrequency(&freq);
      QueryPerformanceCounter(&count);
      return (double)count.QuadPart / (double)freq.QuadPart;
  }
#else
  #include <ctime>
  double get_time() {
      struct timespec ts;
      clock_gettime(CLOCK_MONOTONIC, &ts);
      return ts.tv_sec + ts.tv_nsec * 1e-9;
  }
#endif

typedef uint64_t U64;
const U64 LCG_A = 1664525ULL;
const U64 LCG_C = 1013904223ULL;
const U64 LCG_M = 4294967296ULL;

static U64 lcg_state = 123456789ULL;

inline float rand_float() {
    lcg_state = (LCG_A * lcg_state + LCG_C) % LCG_M;
    return (float)((double)lcg_state / (double)LCG_M);
}

int main(int argc, char* argv[]) {
    int N = 1000000;
    if (argc >= 2) N = std::atoi(argv[1]);

    int p = 8;  /* mimic 8 buckets to match parallel run */

    std::vector<float> data(N);
    for (int i = 0; i < N; ++i) data[i] = rand_float();

    double t0 = get_time();

    std::vector<std::vector<float>> buckets(p);
    for (float v : data) {
        int b = (int)(v * p);
        if (b >= p) b = p - 1;
        buckets[b].push_back(v);
    }

    std::vector<float> sorted;
    sorted.reserve(N);
    for (auto& bkt : buckets) {
        std::sort(bkt.begin(), bkt.end());
        for (float v : bkt) sorted.push_back(v);
    }

    double elapsed = get_time() - t0;

    bool ok = true;
    for (int i = 1; i < N; ++i)
        if (sorted[i] < sorted[i-1]) { ok = false; break; }

    printf("\n================================================\n");
    printf(" Sequential Bucket Sort (no MPI)\n");
    printf("================================================\n");
    printf(" N elements    : %d\n", N);
    printf(" Result correct: %s\n", ok ? "YES" : "NO");
    printf(" Elapsed time  : %.6f s\n", elapsed);
    printf("================================================\n\n");
    printf("Use as T_sequential for Amdahl's Law:\n");
    printf("  Speedup S(p) = %.6f / T_parallel(p)\n\n", elapsed);
    return 0;
}
