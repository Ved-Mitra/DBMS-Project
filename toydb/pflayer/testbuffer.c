/*
 * testbuffer.c - Unit tests and benchmark for Objective 1 (Buffer Manager)
 * Tests:
 *   1. Configurable buffer pool size (PF_SetBufferSize, PFE_BUFFERSIZE)
 *   2. Dirty page tracking and explicit marking (PF_MarkDirty)
 *   3. LRU vs. MRU page replacement strategies
 *   4. Logical vs. Physical I/O and Hit/Miss statistics
 *   5. Read/Write query mixture benchmark generating graph/buffer_stats.csv
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include "pf.h"

#define TEST_DB "test_buffer_db"
#define CSV_PATH "../../graph/buffer_stats.csv"

/* Helper to clean up test file */
static void cleanup_db() {
    unlink(TEST_DB);
}

/* ========================================================================= */
/* Unit Tests                                                                */
/* ========================================================================= */

static void test_buffer_size() {
    int err;
    printf("\n--- [Unit Test 1] Configurable Buffer Pool Size ---\n");

    /* Setting invalid sizes (0 or negative) should fail with PFE_BUFFERSIZE */
    err = PF_SetBufferSize(0);
    assert(err == PFE_BUFFERSIZE);
    assert(PFerrno == PFE_BUFFERSIZE);
    printf("Expected error message for size 0: ");
    PF_PrintError("PF_SetBufferSize(0)");

    err = PF_SetBufferSize(-10);
    assert(err == PFE_BUFFERSIZE);

    /* Setting valid size should succeed */
    err = PF_SetBufferSize(10);
    assert(err == PFE_OK);
    printf("Successfully set buffer pool size to 10 buffers.\n");
    printf("[✔] Unit Test 1 passed!\n");
}

static void test_dirty_and_write() {
    int fd, pagenum, err;
    char *pagebuf;
    PFstats stats;

    printf("\n--- [Unit Test 2] Dirty Page Tracking & PF_MarkDirty ---\n");
    cleanup_db();
    PF_Init();
    PF_ResetStats();
    PF_SetBufferSize(5);

    err = PF_CreateFile(TEST_DB);
    assert(err == PFE_OK);

    fd = PF_OpenFile(TEST_DB);
    assert(fd >= 0);

    /* Allocate page 0 */
    err = PF_AllocPage(fd, &pagenum, &pagebuf);
    assert(err == PFE_OK);
    assert(pagenum == 0);
    strcpy(pagebuf, "Original Data");

    /* Test PF_MarkDirty error handling */
    err = PF_MarkDirty(-1, 0);
    assert(err == PFE_FD);

    err = PF_MarkDirty(fd, 999);
    assert(err == PFE_INVALIDPAGE);

    /* Valid PF_MarkDirty on pinned page */
    err = PF_MarkDirty(fd, 0);
    assert(err == PFE_OK);

    /* Unfix page */
    err = PF_UnfixPage(fd, 0, FALSE);
    assert(err == PFE_OK);

    /* Calling PF_MarkDirty after unfixing should return PFE_PAGEUNFIXED */
    err = PF_MarkDirty(fd, 0);
    assert(err == PFE_PAGEUNFIXED);

    /* Close file - should flush dirty page 0 to disk */
    err = PF_CloseFile(fd);
    assert(err == PFE_OK);

    PF_GetStats(&stats);
    printf("Physical writes on close: %ld\n", stats.physical_writes);
    assert(stats.physical_writes == 1);

    /* Reopen and verify data persisted on disk */
    fd = PF_OpenFile(TEST_DB);
    assert(fd >= 0);
    err = PF_GetThisPage(fd, 0, &pagebuf);
    assert(err == PFE_OK);
    assert(strcmp(pagebuf, "Original Data") == 0);
    err = PF_UnfixPage(fd, 0, FALSE);
    assert(err == PFE_OK);
    err = PF_CloseFile(fd);
    assert(err == PFE_OK);

    cleanup_db();
    printf("[✔] Unit Test 2 passed!\n");
}

static void test_lru_replacement() {
    int fd, pagenum, err;
    char *pagebuf;
    PFstats stats;

    printf("\n--- [Unit Test 3] LRU Page Replacement Strategy ---\n");
    cleanup_db();
    PF_Init();
    PF_ResetStats();
    PF_SetBufferSize(5);

    err = PF_CreateFile(TEST_DB);
    assert(err == PFE_OK);

    fd = PF_OpenFileWithStrategy(TEST_DB, PF_STRAT_LRU);
    assert(fd >= 0);

    /* Allocate 5 pages (fills buffer pool of size 5) */
    for (int i = 0; i < 5; i++) {
        err = PF_AllocPage(fd, &pagenum, &pagebuf);
        assert(err == PFE_OK);
        sprintf(pagebuf, "Page %d", i);
        PF_MarkDirty(fd, i);
        PF_UnfixPage(fd, i, FALSE);
    }

    /* Buffer pool now holds pages: [4 (MRU), 3, 2, 1, 0 (LRU)] */
    /* Allocating page 5 should evict page 0 (LRU page) */
    err = PF_AllocPage(fd, &pagenum, &pagebuf);
    assert(err == PFE_OK);
    assert(pagenum == 5);
    PF_MarkDirty(fd, 5);
    PF_UnfixPage(fd, 5, FALSE);

    PF_GetStats(&stats);
    printf("LRU Eviction: Physical writes = %ld (Page 0 written to disk)\n", stats.physical_writes);
    assert(stats.physical_writes >= 1);

    /* Accessing page 0 now must be a cache miss */
    long misses_before = stats.page_misses;
    err = PF_GetThisPage(fd, 0, &pagebuf);
    assert(err == PFE_OK);
    PF_UnfixPage(fd, 0, FALSE);
    PF_GetStats(&stats);
    assert(stats.page_misses == misses_before + 1);
    printf("Accessing evicted Page 0 resulted in a cache miss as expected.\n");

    err = PF_CloseFile(fd);
    assert(err == PFE_OK);
    cleanup_db();
    printf("[✔] Unit Test 3 passed!\n");
}

static void test_mru_replacement() {
    int fd, pagenum, err;
    char *pagebuf;
    PFstats stats;

    printf("\n--- [Unit Test 4] MRU Page Replacement Strategy ---\n");
    cleanup_db();
    PF_Init();
    PF_ResetStats();
    PF_SetBufferSize(5);

    err = PF_CreateFile(TEST_DB);
    assert(err == PFE_OK);

    /* First create 6 pages in the file */
    fd = PF_OpenFile(TEST_DB);
    for (int i = 0; i < 6; i++) {
        err = PF_AllocPage(fd, &pagenum, &pagebuf);
        assert(err == PFE_OK);
        sprintf(pagebuf, "Data %d", i);
        PF_MarkDirty(fd, i);
        PF_UnfixPage(fd, i, FALSE);
    }
    PF_CloseFile(fd);

    /* Open with MRU Strategy */
    PF_ResetStats();
    fd = PF_OpenFileWithStrategy(TEST_DB, PF_STRAT_MRU);
    assert(fd >= 0);

    /* Access pages 0, 1, 2, 3, 4 sequentially into buffer */
    for (int i = 0; i < 5; i++) {
        err = PF_GetThisPage(fd, i, &pagebuf);
        assert(err == PFE_OK);
        err = PF_UnfixPage(fd, i, FALSE);
        assert(err == PFE_OK);
    }

    /* Page 4 was accessed last, so in MRU, Page 4 is at the head (MRU).
       When we now access Page 5, MRU should evict Page 4!
       Pages 0, 1, 2, 3 should remain safely in buffer!
    */
    err = PF_GetThisPage(fd, 5, &pagebuf);
    assert(err == PFE_OK);
    err = PF_UnfixPage(fd, 5, FALSE);
    assert(err == PFE_OK);

    /* Accessing Page 0 should be a CACHE HIT */
    PF_GetStats(&stats);
    long hits_before = stats.page_hits;
    err = PF_GetThisPage(fd, 0, &pagebuf);
    assert(err == PFE_OK);
    err = PF_UnfixPage(fd, 0, FALSE);
    assert(err == PFE_OK);

    PF_GetStats(&stats);
    printf("Hits before reading Page 0: %ld, Hits after: %ld\n", hits_before, stats.page_hits);
    assert(stats.page_hits == hits_before + 1);
    printf("MRU successfully evicted Page 4 and preserved Page 0 in buffer!\n");

    err = PF_CloseFile(fd);
    assert(err == PFE_OK);
    cleanup_db();
    printf("[✔] Unit Test 4 passed!\n");
}

/* ========================================================================= */
/* Benchmark: Query Mixtures (Read/Write) for Plotting                       */
/* ========================================================================= */

#define BENCH_NUM_PAGES   50
#define BENCH_BUFFER_SIZE 10
#define BENCH_NUM_QUERIES 1000

static void setup_benchmark_db() {
    int fd, pagenum, err;
    char *pagebuf;

    cleanup_db();
    PF_Init();
    err = PF_CreateFile(TEST_DB);
    assert(err == PFE_OK);

    fd = PF_OpenFile(TEST_DB);
    assert(fd >= 0);

    for (int i = 0; i < BENCH_NUM_PAGES; i++) {
        err = PF_AllocPage(fd, &pagenum, &pagebuf);
        assert(err == PFE_OK);
        sprintf(pagebuf, "Record page %d initial content", i);
        PF_MarkDirty(fd, i);
        PF_UnfixPage(fd, i, FALSE);
    }
    PF_CloseFile(fd);
}

static void run_benchmark() {
    int write_percentages[] = {0, 20, 40, 50, 60, 80, 100};
    int num_mixtures = sizeof(write_percentages) / sizeof(write_percentages[0]);
    int strategies[] = {PF_STRAT_LRU, PF_STRAT_MRU};
    const char *strat_names[] = {"LRU", "MRU"};

    FILE *csv = fopen(CSV_PATH, "w");
    if (!csv) {
        /* Fallback if relative path fails */
        csv = fopen("buffer_stats.csv", "w");
    }
    if (csv) {
        fprintf(csv, "strategy,write_pct,read_pct,logical_reads,logical_writes,physical_reads,physical_writes,page_hits,page_misses,pages_accessed,hit_rate_pct\n");
    }

    printf("\n======================================================================\n");
    printf("        RUNNING READ/WRITE QUERY MIXTURE BENCHMARK                    \n");
    printf("  (Pages: %d, Buffer Size: %d, Queries per mixture: %d)               \n",
           BENCH_NUM_PAGES, BENCH_BUFFER_SIZE, BENCH_NUM_QUERIES);
    printf("======================================================================\n");

    for (int s = 0; s < 2; s++) {
        int strat = strategies[s];
        const char *sname = strat_names[s];

        printf("\n>>> Evaluating Strategy: %s <<<\n", sname);
        printf("%-6s | %-10s | %-8s | %-8s | %-8s | %-8s | %-8s | %-8s\n",
               "Strat", "Read/Write", "LogRead", "LogWrite", "PhyRead", "PhyWrite", "Hits", "Misses");
        printf("--------------------------------------------------------------------------------\n");

        for (int m = 0; m < num_mixtures; m++) {
            int write_pct = write_percentages[m];
            int read_pct = 100 - write_pct;

            setup_benchmark_db();
            PF_SetBufferSize(BENCH_BUFFER_SIZE);
            PF_ResetStats();

            int fd = PF_OpenFileWithStrategy(TEST_DB, strat);
            assert(fd >= 0);

            /* Seed deterministic RNG for fair comparison across strategies */
            srand(42 + m);

            for (int q = 0; q < BENCH_NUM_QUERIES; q++) {
                /* 80/20 locality: 80% of accesses target first 20% of pages */
                int pagenum;
                if ((rand() % 100) < 80) {
                    pagenum = rand() % (BENCH_NUM_PAGES / 5);
                } else {
                    pagenum = rand() % BENCH_NUM_PAGES;
                }

                char *pagebuf;
                int is_write = ((rand() % 100) < write_pct);

                int err = PF_GetThisPage(fd, pagenum, &pagebuf);
                assert(err == PFE_OK);

                if (is_write) {
                    sprintf(pagebuf, "Updated content for page %d at query %d", pagenum, q);
                    PF_MarkDirty(fd, pagenum);
                }
                PF_UnfixPage(fd, pagenum, FALSE);
            }

            /* Close file to flush all remaining dirty buffers */
            PF_CloseFile(fd);

            PFstats stats;
            PF_GetStats(&stats);

            double hit_rate = (stats.logical_reads > 0)
                ? ((double)stats.page_hits / (double)stats.logical_reads) * 100.0
                : 0.0;

            char mixture_str[32];
            sprintf(mixture_str, "%dR/%dW", read_pct, write_pct);

            printf("%-6s | %-10s | %-8ld | %-8ld | %-8ld | %-8ld | %-8ld | %-8ld\n",
                   sname, mixture_str,
                   stats.logical_reads, stats.logical_writes,
                   stats.physical_reads, stats.physical_writes,
                   stats.page_hits, stats.page_misses);

            if (csv) {
                fprintf(csv, "%s,%d,%d,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%.2f\n",
                        sname, write_pct, read_pct,
                        stats.logical_reads, stats.logical_writes,
                        stats.physical_reads, stats.physical_writes,
                        stats.page_hits, stats.page_misses,
                        stats.pages_accessed, hit_rate);
            }
        }
    }

    if (csv) {
        fclose(csv);
        printf("\n[✔] Benchmark data successfully exported to CSV.\n");
    }
    cleanup_db();
}

int main(int argc, char **argv) {
    printf("======================================================================\n");
    printf("            TOYDB OBJECTIVE 1: BUFFER MANAGER TEST SUITE             \n");
    printf("======================================================================\n");

    /* 1. Run Unit Tests */
    test_buffer_size();
    test_dirty_and_write();
    test_lru_replacement();
    test_mru_replacement();

    printf("\n[✔] ALL UNIT TESTS PASSED SUCCESSFULLY!\n");

    /* 2. Run Benchmark & Generate CSV for plotting */
    run_benchmark();

    return 0;
}
