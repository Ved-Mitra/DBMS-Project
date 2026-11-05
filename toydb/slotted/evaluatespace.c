// evaluatespace.c - Space Utilization Evaluation 

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "slotted.h"
#include "staticrecord.h"

#define STUDENT_FILE_REL1 "../../data/student.txt"
#define STUDENT_FILE_REL2 "data/student.txt"
#define SLOTTED_DB        "bench_slotted.db"
#define STATIC_DB         "bench_static.db"
#define CSV_OUT           "../../graph/space_utilization.csv"
#define CSV_OUT_FALLBACK  "graph/space_utilization.csv"

static FILE *open_student_file() {
    FILE *fp = fopen(STUDENT_FILE_REL1, "r");
    if (!fp) fp = fopen(STUDENT_FILE_REL2, "r");
    return fp;
}

int main() {
    PF_Init();

    FILE *fp = open_student_file();
    if (!fp) {
        fprintf(stderr, "Error: Could not open student.txt data file.\n");
        return 1;
    }

    /* CSV export commented out to prevent creating/modifying CSV files on execution
    FILE *csv = fopen(CSV_OUT, "w");
    if (!csv) csv = fopen(CSV_OUT_FALLBACK, "w");
    if (csv) {
        fprintf(csv, "Strategy,SlotSize,Records,Pages,TotalSizeKB,ActualDataKB,OverheadKB,UtilizationPct\n");
    }
    */
    FILE *csv = NULL;

    printf("RECORD STORAGE SPACE UTILIZATION EVALUATION\n");

    //Evaluate Slotted-Page Storage
    unlink(SLOTTED_DB);
    Slotted_CreateFile(SLOTTED_DB);
    int sfd = Slotted_OpenFile(SLOTTED_DB);

    char line[512];
    int slottedRecords = 0;

    //Skip header line
    if (fgets(line, sizeof(line), fp)) {
        while (fgets(line, sizeof(line), fp)) {
            int len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
                line[--len] = '\0';
            }
            if (len == 0) continue;

            RID rid;
            Slotted_InsertRecord(sfd, line, len, &rid);
            slottedRecords++;
        }
    }
    fclose(fp);

    SlottedSpaceStats sStats;
    Slotted_GetSpaceStats(sfd, &sStats);
    Slotted_CloseFile(sfd);
    unlink(SLOTTED_DB);

    //Print Header and Slotted-Page Results
    printf("\n%-18s | %-10s | %-8s | %-6s | %-12s | %-12s | %-12s | %-14s\n","Storage Strategy", "Slot Size", "Records", "Pages", "Total Disk", "Actual Data", "Overhead", "Utilization");
    long slottedOverhead = sStats.totalPageBytes - sStats.actualDataBytes;
    printf("%-18s | %-10s | %-8d | %-6d | %8ld KB | %8ld KB | %8ld KB | %12.2f%%\n","Slotted-Page (Var)", "Variable", sStats.numRecords, sStats.numPages,sStats.totalPageBytes / 1024, sStats.actualDataBytes / 1024,slottedOverhead / 1024, sStats.utilizationPct);
    if (csv) {
        fprintf(csv, "Slotted-Page,Variable,%d,%d,%.2f,%.2f,%.2f,%.2f\n",sStats.numRecords, sStats.numPages,sStats.totalPageBytes / 1024.0, sStats.actualDataBytes / 1024.0,slottedOverhead / 1024.0, sStats.utilizationPct);
    }

    //Evaluate Static (Fixed-Length) Storage for various slot sizes
    int staticSizes[] = {110, 130, 150, 200, 250, 500};
    int numSizes = sizeof(staticSizes) / sizeof(staticSizes[0]);

    for (int i = 0; i < numSizes; i++) {
        int maxLen = staticSizes[i];

        unlink(STATIC_DB);
        Static_CreateFile(STATIC_DB);
        int staticFd = Static_OpenFile(STATIC_DB);

        fp = open_student_file();
        if (fgets(line, sizeof(line), fp)) {
            while (fgets(line, sizeof(line), fp)) {
                int len = strlen(line);
                while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
                    line[--len] = '\0';
                }
                if (len == 0) continue;

                Static_InsertRecord(staticFd, maxLen, line, len);
            }
        }
        fclose(fp);

        StaticSpaceStats staticStats;
        Static_GetSpaceStats(staticFd, maxLen, &staticStats);
        Static_CloseFile(staticFd);
        unlink(STATIC_DB);

        char slotLabel[32];
        sprintf(slotLabel, "%d B", maxLen);
        long staticOverhead = staticStats.totalPageBytes - staticStats.actualDataBytes;

        printf("%-18s | %-10s | %-8d | %-6d | %8ld KB | %8ld KB | %8ld KB | %12.2f%%\n","Static (Fixed-Len)", slotLabel, staticStats.numRecords, staticStats.numPages,staticStats.totalPageBytes / 1024, staticStats.actualDataBytes / 1024,staticOverhead / 1024, staticStats.utilizationPct);

        if (csv) {
            fprintf(csv, "Static-%dB,%d,%d,%d,%.2f,%.2f,%.2f,%.2f\n",maxLen, maxLen, staticStats.numRecords, staticStats.numPages,   staticStats.totalPageBytes / 1024.0, staticStats.actualDataBytes / 1024.0,staticOverhead / 1024.0, staticStats.utilizationPct);
        }
    }

    if (csv) {
        fclose(csv);
        printf("\nEvaluation metrics successfully exported to graph/space_utilization.csv\n");
    }

    return 0;
}
