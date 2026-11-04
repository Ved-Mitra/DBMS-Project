//testslotted.c - Unit and integration tests for Slotted-Page Record Manager

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include "slotted.h"

#define TEST_DB "testslotted_db"
#define STUDENT_FILE "../../data/student.txt"

static void cleanup_db() {
    unlink(TEST_DB);
}

static void test_basic_crud() {
    printf("\nTest 1:Basic Record CRUD & Slot Operations\n");
    cleanup_db();
    PF_Init();

    int err = Slotted_CreateFile(TEST_DB);
    assert(err == PFE_OK);

    int fd = Slotted_OpenFile(TEST_DB);
    assert(fd >= 0);

    //Insert 3 variable-length records 
    RID rids[3];
    const char *data0 = "Short record (20B)";
    const char *data1 = "Medium length student record with more attributes for testing (62B)";
    const char *data2 = "949981;95302001;XXXXXXXXX;M;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;;1;BTECH;;;";

    err = Slotted_InsertRecord(fd, data0, strlen(data0), &rids[0]);
    assert(err == SLOTTED_OK);
    assert(rids[0].pageNum >= 0 && rids[0].slotNum == 0);

    err = Slotted_InsertRecord(fd, data1, strlen(data1), &rids[1]);
    assert(err == SLOTTED_OK);
    assert(rids[1].slotNum == 1);

    err = Slotted_InsertRecord(fd, data2, strlen(data2), &rids[2]);
    assert(err == SLOTTED_OK);
    assert(rids[2].slotNum == 2);

    printf("Successfully inserted 3 variable-length records.\n");

    //Retrieve records and verify content 
    char buf[512];
    int len;

    err = Slotted_GetRecord(fd, rids[0], buf, &len);
    assert(err == SLOTTED_OK);
    assert(strcmp(buf, data0) == 0);

    err = Slotted_GetRecord(fd, rids[1], buf, &len);
    assert(err == SLOTTED_OK);
    assert(strcmp(buf, data1) == 0);

    err = Slotted_GetRecord(fd, rids[2], buf, &len);
    assert(err == SLOTTED_OK);
    assert(strcmp(buf, data2) == 0);

    printf("Successfully retrieved and verified all 3 records by RID.\n");

    //Delete middle record (slot 1) 
    err = Slotted_DeleteRecord(fd, rids[1]);
    assert(err == SLOTTED_OK);

    //Getting deleted record should fail 
    err = Slotted_GetRecord(fd, rids[1], buf, &len);
    assert(err == SLOTTED_RECNOTFOUND);
    printf("Deleted record at slot 1 verified (SLOTTED_RECNOTFOUND).\n");

    //Insert new record - should reuse slot 1 
    RID newRid;
    const char *dataNew = "Replacement record for slot 1";
    err = Slotted_InsertRecord(fd, dataNew, strlen(dataNew), &newRid);
    assert(err == SLOTTED_OK);
    assert(newRid.slotNum == 1); // Reused deleted slot 

    err = Slotted_GetRecord(fd, newRid, buf, &len);
    assert(err == SLOTTED_OK);
    assert(strcmp(buf, dataNew) == 0);
    printf("Successfully verified slot reuse upon insertion.\n");

    Slotted_CloseFile(fd);
    cleanup_db();
    printf("Test 1 passed!\n");
}

static void test_sequential_scan() {
    printf("\nTest 2:Sequential Scan & Student Data Loading\n");
    cleanup_db();
    PF_Init();

    int err = Slotted_CreateFile(TEST_DB);
    assert(err == PFE_OK);

    int fd = Slotted_OpenFile(TEST_DB);
    assert(fd >= 0);

    // Open student.txt 
    FILE *fp = fopen(STUDENT_FILE, "r");
    if (!fp) {
        // Try relative path 
        fp = fopen("data/student.txt", "r");
    }
    assert(fp != NULL);

    char line[512];
    int insertedCount = 0;

    //Skip header line 
    if (fgets(line, sizeof(line), fp)) {
        while (fgets(line, sizeof(line), fp)) {
            // Trim trailing newline 
            int len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
                line[--len] = '\0';
            }
            if (len == 0) continue;

            RID rid;
            err = Slotted_InsertRecord(fd, line, len, &rid);
            assert(err == SLOTTED_OK);
            insertedCount++;
        }
    }
    fclose(fp);
    printf("Inserted %d student records into slotted-page database.\n", insertedCount);

    // Test sequential scan 
    SlottedScanDesc scan;
    err = Slotted_OpenScan(fd, &scan);
    assert(err == SLOTTED_OK);

    RID scanRid;
    char recordBuf[512];
    int recordLen;
    int scannedCount = 0;

    while (Slotted_GetNextRecord(&scan, &scanRid, recordBuf, &recordLen) == SLOTTED_OK) {
        scannedCount++;
    }
    Slotted_CloseScan(&scan);

    printf("Sequential scan retrieved %d records (expected: %d).\n", scannedCount, insertedCount);
    assert(scannedCount == insertedCount);

    // Check space statistics 
    SlottedSpaceStats stats;
    Slotted_GetSpaceStats(fd, &stats);
    printf("Slotted Space Stats:\n");
    printf("  Pages allocated: %d (%ld KB)\n", stats.numPages, stats.totalPageBytes / 1024);
    printf("  Records stored:  %d\n", stats.numRecords);
    printf("  Actual data:     %ld bytes\n", stats.actualDataBytes);
    printf("  Directory bytes: %ld bytes\n", stats.directoryBytes);
    printf("  Utilization:     %.2f%%\n", stats.utilizationPct);

    assert(stats.numRecords == insertedCount);
    assert(stats.utilizationPct > 80.0); // Slotted page utilization is high 

    Slotted_CloseFile(fd);
    cleanup_db();
    printf("[✔] Test 2 passed!\n");
}

int main() {
    printf("SLOTTED PAGE UNIT TESTS\n");

    test_basic_crud();
    test_sequential_scan();

    printf("\nALL OBJECTIVE 2 UNIT TESTS PASSED SUCCESSFULLY!\n");
    return 0;
}
