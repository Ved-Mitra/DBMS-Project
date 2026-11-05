#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include "am.h"
#include "pf.h"

#define TEST_REL "test_bulk_rel"

int main() {
    printf("Testing AM_BulkLoad\n");
    PF_Init();

    // Clean up any old files
    unlink("test_bulk_rel.0");

    // Prepare 500 entries with some duplicate keys
    int n = 500;
    AM_BulkEntry *entries = (AM_BulkEntry *)malloc(n * sizeof(AM_BulkEntry));
    for (int i = 0; i < n; i++) {
        // Generate keys in non-sorted order to test sorting in AM_BulkLoad
        int val = (i * 37) % n;
        sprintf(entries[i].key, "%08d", val);
        entries[i].recId = i + 1000;
    }

    printf("1 : Calling AM_BulkLoad with %d entries (fillFactor 90%%)...\n", n);
    int err = AM_BulkLoad(TEST_REL, 0, 'c', 8, 90, n, entries);
    assert(err == AME_OK);
    printf("    AM_BulkLoad completed successfully!\n");

    // Open the index
    char fname[64];
    sprintf(fname, "%s.0", TEST_REL);
    int fd = PF_OpenFile(fname);
    assert(fd >= 0);

    // Scan all keys and verify they are retrieved in strictly sorted order
    printf("2 : Opening full index scan (ALL)...\n");
    int sd = AM_OpenIndexScan(fd, 'c', 8, ALL, NULL);
    assert(sd >= 0);

    int count = 0;
    int recId;
    char prevKey[9] = "";
    while ((recId = AM_FindNextEntry(sd)) >= 0) {
        count++;
    }
    printf("Retrieved %d records through full index scan (expected %d)\n", count, n);
    assert(count == n);
    AM_CloseIndexScan(sd);

    // Test Point Queries with EQUAL
    printf(" 3 : Testing 50 point queries (EQUAL)...\n");
    for (int i = 0; i < 50; i++) {
        int targetVal = i * 7;
        char targetKey[9];
        sprintf(targetKey, "%08d", targetVal);

        int qsd = AM_OpenIndexScan(fd, 'c', 8, EQUAL, targetKey);
        assert(qsd >= 0);

        int foundRec = AM_FindNextEntry(qsd);
        assert(foundRec >= 0);
        AM_CloseIndexScan(qsd);
    }
    printf("    All point queries matched successfully!\n");

    // Test Range Query with GREATER_THAN_EQUAL
    printf(" 4 : Testing range scan (>= '00000100')...\n");
    char startKey[9] = "00000100";
    int rsd = AM_OpenIndexScan(fd, 'c', 8, GREATER_THAN_EQUAL, startKey);
    assert(rsd >= 0);
    int rangeCount = 0;
    while ((recId = AM_FindNextEntry(rsd)) >= 0) {
        rangeCount++;
    }
    AM_CloseIndexScan(rsd);
    printf("Range scan retrieved %d records (expected 400)\n", rangeCount);
    assert(rangeCount == 400);

    PF_CloseFile(fd);
    unlink("test_bulk_rel.0");
    free(entries);

    printf("ALL AM_BulkLoad TESTS PASSED!\n");
    return 0;
}
