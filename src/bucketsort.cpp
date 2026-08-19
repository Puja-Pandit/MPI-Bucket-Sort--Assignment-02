/**
 * 159.735 Assignment 2
 * Parallel Bucket Sort using MPI
 *
 * 4-Phase algorithm:
 *   Phase 1 - Generate N random floats on master, MPI_Scatter to all
 *   Phase 2 - Each process fills p small buckets (local, no comms)
 *   Phase 3 - MPI_Alltoall (exchange counts) + MPI_Alltoallv (data)
 *   Phase 4 - Each process sorts its large bucket with std::sort
 *
 * Compile:  mpic++ -O2 -std=c++11 -o bucketsort bucketsort.cpp
 * Run:      mpiexec -n 4 bucketsort 1000000
 */

#include <mpi.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>

typedef uint64_t U64;
const U64 LCG_A = 1664525ULL;
const U64 LCG_C = 1013904223ULL;
const U64 LCG_M = 4294967296ULL;  /* 2^32 */

static U64 lcg_state = 123456789ULL;

inline float rand_float() {
    lcg_state = (LCG_A * lcg_state + LCG_C) % LCG_M;
    return (float)((double)lcg_state / (double)LCG_M);
}

/* ---------------------------------------------------------------
   Phase 2: place each local value into its small bucket
   small_bucket is a flat array: p blocks, each of size cap
   --------------------------------------------------------------- */
void fill_small_buckets(const std::vector<float>& local_data,
                        int p, int cap,
                        std::vector<float>& small_bucket,
                        std::vector<int>&   numpb)
{
    std::fill(numpb.begin(), numpb.end(), 0);
    for (float val : local_data) {
        int b = (int)(val * p);
        if (b >= p) b = p - 1;
        if (numpb[b] < cap)
            small_bucket[b * cap + numpb[b]++] = val;
    }
}

/* ---------------------------------------------------------------
   Phase 3: Alltoall + Alltoallv
   Returns number of items received into big_bucket
   --------------------------------------------------------------- */
int empty_small_buckets(std::vector<float>& small_bucket,
                        std::vector<int>&   numpb,
                        std::vector<float>& big_bucket,
                        int cap, int p)
{
    /* Step 3a: tell every process how many items we will send it */
    std::vector<int> recvcnt(p, 0);
    MPI_Alltoall(numpb.data(),    1, MPI_INT,
                 recvcnt.data(), 1, MPI_INT,
                 MPI_COMM_WORLD);

    /* Build receive displacements */
    std::vector<int> recvoff(p, 0);
    int num_recv = recvcnt[0];
    for (int n = 1; n < p; ++n) {
        recvoff[n]  = recvoff[n-1] + recvcnt[n-1];
        num_recv   += recvcnt[n];
    }

    /* Send displacements: each small bucket starts at b*cap */
    std::vector<int> sendoff(p);
    for (int n = 0; n < p; ++n) sendoff[n] = n * cap;

    if (num_recv > (int)big_bucket.size())
        big_bucket.resize(num_recv);

    /* Step 3b: exchange the actual data */
    MPI_Alltoallv(small_bucket.data(), numpb.data(),   sendoff.data(), MPI_FLOAT,
                  big_bucket.data(),   recvcnt.data(), recvoff.data(), MPI_FLOAT,
                  MPI_COMM_WORLD);

    return num_recv;
}

/* ---------------------------------------------------------------
   Check that v is non-decreasing
   --------------------------------------------------------------- */
bool is_sorted_check(const std::vector<float>& v) {
    for (size_t i = 1; i < v.size(); ++i)
        if (v[i] < v[i-1]) return false;
    return true;
}

/* ===============================================================
   MAIN
   =============================================================== */
int main(int argc, char* argv[]) {

    MPI_Init(&argc, &argv);

    int myid, p;
    MPI_Comm_rank(MPI_COMM_WORLD, &myid);
    MPI_Comm_size(MPI_COMM_WORLD, &p);

    int N = 1000000;
    if (argc >= 2) N = std::atoi(argv[1]);
    N = (N / p) * p;           /* round down to multiple of p */
    int n_pp = N / p;          /* elements per process */

    /* ==============================================================
       PHASE 1 — Generate data on master, scatter to all
       ============================================================== */
    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();

    std::vector<float> all_data;
    if (myid == 0) {
        all_data.resize(N);
        for (int i = 0; i < N; ++i) all_data[i] = rand_float();
    }

    std::vector<float> local_data(n_pp);
    MPI_Scatter(all_data.data(),  n_pp, MPI_FLOAT,
                local_data.data(), n_pp, MPI_FLOAT,
                0, MPI_COMM_WORLD);

    MPI_Barrier(MPI_COMM_WORLD);
    double t_phase1 = MPI_Wtime() - t0;

    /* ==============================================================
       PHASE 2 — Fill small buckets (local only)
       ============================================================== */
    double t1 = MPI_Wtime();

    /* cap: expected n_pp/p items per small bucket, use 4x safety */
    int cap = std::max(4 * n_pp / p, 64);
    std::vector<float> small_bucket((size_t)p * cap, 0.0f);
    std::vector<int>   numpb(p, 0);

    fill_small_buckets(local_data, p, cap, small_bucket, numpb);

    MPI_Barrier(MPI_COMM_WORLD);
    double t_phase2 = MPI_Wtime() - t1;

    /* ==============================================================
       PHASE 3 — Alltoall(v): redistribute into large buckets
       ============================================================== */
    double t2 = MPI_Wtime();

    std::vector<float> big_bucket(2 * n_pp);
    int num_recv = empty_small_buckets(small_bucket, numpb, big_bucket, cap, p);
    big_bucket.resize(num_recv);

    MPI_Barrier(MPI_COMM_WORLD);
    double t_phase3 = MPI_Wtime() - t2;

    /* ==============================================================
       PHASE 4 — Sort large bucket in parallel
       ============================================================== */
    double t3 = MPI_Wtime();
    std::sort(big_bucket.begin(), big_bucket.end());
    MPI_Barrier(MPI_COMM_WORLD);
    double t_phase4 = MPI_Wtime() - t3;

    double t_total = t_phase1 + t_phase2 + t_phase3 + t_phase4;

    /* ==============================================================
       VERIFICATION — gather sorted buckets to master and check
       ============================================================== */
    int my_count = (int)big_bucket.size();
    std::vector<int> all_counts(p, 0);
    MPI_Gather(&my_count,      1, MPI_INT,
               all_counts.data(), 1, MPI_INT,
               0, MPI_COMM_WORLD);

    std::vector<float> sorted_all;
    std::vector<int>   displs(p, 0);
    if (myid == 0) {
        int total = 0;
        for (int i = 0; i < p; ++i) { displs[i] = total; total += all_counts[i]; }
        sorted_all.resize(total);
    }

    MPI_Gatherv(big_bucket.data(), my_count, MPI_FLOAT,
                sorted_all.data(), all_counts.data(), displs.data(), MPI_FLOAT,
                0, MPI_COMM_WORLD);

    /* ==============================================================
       REPORT
       ============================================================== */
    if (myid == 0) {
        bool ok = is_sorted_check(sorted_all);

        printf("\n================================================\n");
        printf(" 159.735 Assignment 2 - Parallel Bucket Sort\n");
        printf("================================================\n");
        printf(" Processes          : %d\n", p);
        printf(" Total elements (N) : %d\n", N);
        printf(" Elements per proc  : %d\n", n_pp);
        printf(" Result correct?    : %s\n", ok ? "YES" : "NO - ERROR!");
        printf("------------------------------------------------\n");
        printf(" Phase 1 (scatter)  : %.6f s\n", t_phase1);
        printf(" Phase 2 (small bkt): %.6f s\n", t_phase2);
        printf(" Phase 3 (alltoallv): %.6f s\n", t_phase3);
        printf(" Phase 4 (sort)     : %.6f s\n", t_phase4);
        printf(" TOTAL              : %.6f s\n", t_total);
        printf("================================================\n\n");

        double f = t_phase1 / t_total;
        printf("Serial fraction estimate : f = %.4f\n", f);
        printf("Theoretical max speedup  : %.2fx\n\n", 1.0 / f);

        int show = (int)sorted_all.size();
        printf("First 10 values: ");
        for (int i = 0; i < (show < 10 ? show : 10); ++i)
            printf("%.5f ", sorted_all[i]);
        printf("\nLast  10 values: ");
        for (int i = (show > 10 ? show - 10 : 0); i < show; ++i)
            printf("%.5f ", sorted_all[i]);
        printf("\n\n");
    }

    MPI_Finalize();
    return 0;
}
