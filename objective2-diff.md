commit 5f78109e1f6798d23a9db6db54e7573809f20e34
Author: Ved Mitra Verma <vedmitraverma24@gmail.com>
Date:   Thu Nov 5 00:43:13 2026 +0530

    objective-2: slotted page implementation

diff --git a/toydb/slotted/Makefile b/toydb/slotted/Makefile
new file mode 100644
index 0000000..ed5feb0
--- /dev/null
+++ b/toydb/slotted/Makefile
@@ -0,0 +1,34 @@
+# Makefile for toydb/slotted (Slotted-Page & Static Record Layer)
+
+CC = cc
+CFLAGS = -I../pflayer
+PFLAYER = ../pflayer/pflayer.o
+
+OBJ = slotted.o staticrecord.o
+HDR = slotted.h staticrecord.h ../pflayer/pf.h
+
+all: slotted.o staticrecord.o testslotted evaluatespace
+
+$(PFLAYER):
+	$(MAKE) -C ../pflayer pflayer.o
+
+slotted.o: slotted.c slotted.h
+	$(CC) $(CFLAGS) -c slotted.c
+
+staticrecord.o: staticrecord.c staticrecord.h
+	$(CC) $(CFLAGS) -c staticrecord.c
+
+testslotted: testslotted.o slotted.o $(PFLAYER)
+	$(CC) -o testslotted testslotted.o slotted.o $(PFLAYER)
+
+testslotted.o: testslotted.c slotted.h
+	$(CC) $(CFLAGS) -c testslotted.c
+
+evaluatespace: evaluatespace.o slotted.o staticrecord.o $(PFLAYER)
+	$(CC) -o evaluatespace evaluatespace.o slotted.o staticrecord.o $(PFLAYER)
+
+evaluatespace.o: evaluatespace.c slotted.h staticrecord.h
+	$(CC) $(CFLAGS) -c evaluatespace.c
+
+clean:
+	rm -f *.o testslotted evaluatespace test_slotted evaluate_space testslotted_db* test_slotted_db* bench_slotted.db* bench_static.db*
diff --git a/toydb/slotted/evaluatespace.c b/toydb/slotted/evaluatespace.c
new file mode 100644
index 0000000..47ee1ee
--- /dev/null
+++ b/toydb/slotted/evaluatespace.c
@@ -0,0 +1,124 @@
+// evaluatespace.c - Space Utilization Evaluation 
+
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include <unistd.h>
+#include "slotted.h"
+#include "staticrecord.h"
+
+#define STUDENT_FILE_REL1 "../../data/student.txt"
+#define STUDENT_FILE_REL2 "data/student.txt"
+#define SLOTTED_DB        "bench_slotted.db"
+#define STATIC_DB         "bench_static.db"
+#define CSV_OUT           "../../graph/space_utilization.csv"
+#define CSV_OUT_FALLBACK  "graph/space_utilization.csv"
+
+static FILE *open_student_file() {
+    FILE *fp = fopen(STUDENT_FILE_REL1, "r");
+    if (!fp) fp = fopen(STUDENT_FILE_REL2, "r");
+    return fp;
+}
+
+int main() {
+    PF_Init();
+
+    FILE *fp = open_student_file();
+    if (!fp) {
+        fprintf(stderr, "Error: Could not open student.txt data file.\n");
+        return 1;
+    }
+
+    FILE *csv = fopen(CSV_OUT, "w");
+    if (!csv) csv = fopen(CSV_OUT_FALLBACK, "w");
+    if (csv) {
+        fprintf(csv, "Strategy,SlotSize,Records,Pages,TotalSizeKB,ActualDataKB,OverheadKB,UtilizationPct\n");
+    }
+
+    printf("RECORD STORAGE SPACE UTILIZATION EVALUATION\n");
+
+    //Evaluate Slotted-Page Storage
+    unlink(SLOTTED_DB);
+    Slotted_CreateFile(SLOTTED_DB);
+    int sfd = Slotted_OpenFile(SLOTTED_DB);
+
+    char line[512];
+    int slottedRecords = 0;
+
+    //Skip header line
+    if (fgets(line, sizeof(line), fp)) {
+        while (fgets(line, sizeof(line), fp)) {
+            int len = strlen(line);
+            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
+                line[--len] = '\0';
+            }
+            if (len == 0) continue;
+
+            RID rid;
+            Slotted_InsertRecord(sfd, line, len, &rid);
+            slottedRecords++;
+        }
+    }
+    fclose(fp);
+
+    SlottedSpaceStats sStats;
+    Slotted_GetSpaceStats(sfd, &sStats);
+    Slotted_CloseFile(sfd);
+    unlink(SLOTTED_DB);
+
+    //Print Header and Slotted-Page Results
+    printf("\n%-18s | %-10s | %-8s | %-6s | %-12s | %-12s | %-12s | %-14s\n","Storage Strategy", "Slot Size", "Records", "Pages", "Total Disk", "Actual Data", "Overhead", "Utilization");
+    long slottedOverhead = sStats.totalPageBytes - sStats.actualDataBytes;
+    printf("%-18s | %-10s | %-8d | %-6d | %8ld KB | %8ld KB | %8ld KB | %12.2f%%\n","Slotted-Page (Var)", "Variable", sStats.numRecords, sStats.numPages,sStats.totalPageBytes / 1024, sStats.actualDataBytes / 1024,slottedOverhead / 1024, sStats.utilizationPct);
+    if (csv) {
+        fprintf(csv, "Slotted-Page,Variable,%d,%d,%.2f,%.2f,%.2f,%.2f\n",sStats.numRecords, sStats.numPages,sStats.totalPageBytes / 1024.0, sStats.actualDataBytes / 1024.0,slottedOverhead / 1024.0, sStats.utilizationPct);
+    }
+
+    //Evaluate Static (Fixed-Length) Storage for various slot sizes
+    int staticSizes[] = {110, 130, 150, 200, 250, 500};
+    int numSizes = sizeof(staticSizes) / sizeof(staticSizes[0]);
+
+    for (int i = 0; i < numSizes; i++) {
+        int maxLen = staticSizes[i];
+
+        unlink(STATIC_DB);
+        Static_CreateFile(STATIC_DB);
+        int staticFd = Static_OpenFile(STATIC_DB);
+
+        fp = open_student_file();
+        if (fgets(line, sizeof(line), fp)) {
+            while (fgets(line, sizeof(line), fp)) {
+                int len = strlen(line);
+                while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
+                    line[--len] = '\0';
+                }
+                if (len == 0) continue;
+
+                Static_InsertRecord(staticFd, maxLen, line, len);
+            }
+        }
+        fclose(fp);
+
+        StaticSpaceStats staticStats;
+        Static_GetSpaceStats(staticFd, maxLen, &staticStats);
+        Static_CloseFile(staticFd);
+        unlink(STATIC_DB);
+
+        char slotLabel[32];
+        sprintf(slotLabel, "%d B", maxLen);
+        long staticOverhead = staticStats.totalPageBytes - staticStats.actualDataBytes;
+
+        printf("%-18s | %-10s | %-8d | %-6d | %8ld KB | %8ld KB | %8ld KB | %12.2f%%\n","Static (Fixed-Len)", slotLabel, staticStats.numRecords, staticStats.numPages,staticStats.totalPageBytes / 1024, staticStats.actualDataBytes / 1024,staticOverhead / 1024, staticStats.utilizationPct);
+
+        if (csv) {
+            fprintf(csv, "Static-%dB,%d,%d,%d,%.2f,%.2f,%.2f,%.2f\n",maxLen, maxLen, staticStats.numRecords, staticStats.numPages,   staticStats.totalPageBytes / 1024.0, staticStats.actualDataBytes / 1024.0,staticOverhead / 1024.0, staticStats.utilizationPct);
+        }
+    }
+
+    if (csv) {
+        fclose(csv);
+        printf("\nEvaluation metrics successfully exported to graph/space_utilization.csv\n");
+    }
+
+    return 0;
+}
diff --git a/toydb/slotted/slotted.c b/toydb/slotted/slotted.c
new file mode 100644
index 0000000..ce63823
--- /dev/null
+++ b/toydb/slotted/slotted.c
@@ -0,0 +1,360 @@
+//slotted.c - Slotted-Page Variable-Length Record Manager Implementation
+
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include "slotted.h"
+
+
+// Internal Slotted Page Binary Layout
+
+typedef struct Slot {
+    short offset;   // Byte offset of record within the page (-1 if deleted) 
+    short length;   // Length of record in bytes (0 if deleted) 
+} Slot;
+
+typedef struct SlottedPageHeader {
+    short numSlots;         // Total number of slot entries in slot directory 
+    short freeSpaceOffset;  // Byte offset where free space ends & data begins 
+    short freeSpaceBytes;   // Total contiguous/recoverable free bytes on page 
+    short activeRecords;    // Count of active (non-deleted) records 
+} SlottedPageHeader;
+
+#define PAGE_HEADER_SIZE ((int)sizeof(SlottedPageHeader))
+#define SLOT_SIZE        ((int)sizeof(Slot))
+
+// Forward declarations 
+static void init_page(char *pagebuf);
+static void compact_page(char *pagebuf);
+
+// File Level Operations                                                     
+int Slotted_CreateFile(char *fname) {
+    return PF_CreateFile(fname);
+}
+
+int Slotted_OpenFile(char *fname) {
+    return PF_OpenFile(fname);
+}
+
+int Slotted_CloseFile(int fd) {
+    return PF_CloseFile(fd);
+}
+
+// Helper Functions                                                          
+static void init_page(char *pagebuf) {
+    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+    hdr->numSlots = 0;
+    hdr->freeSpaceOffset = PF_PAGE_SIZE;
+    hdr->freeSpaceBytes = PF_PAGE_SIZE - PAGE_HEADER_SIZE;
+    hdr->activeRecords = 0;
+}
+
+static void compact_page(char *pagebuf) {
+    char temp[PF_PAGE_SIZE];
+    SlottedPageHeader *srcHdr = (SlottedPageHeader *)pagebuf;
+    SlottedPageHeader *dstHdr = (SlottedPageHeader *)temp;
+    Slot *srcSlots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+    Slot *dstSlots = (Slot *)(temp + PAGE_HEADER_SIZE);
+
+    int numSlots = srcHdr->numSlots;
+    short newOffset = PF_PAGE_SIZE;
+
+    // Copy header 
+    *dstHdr = *srcHdr;
+
+    // Pack active records tightly from bottom of page upwards 
+    for (int i = 0; i < numSlots; i++) {
+        if (srcSlots[i].offset != -1 && srcSlots[i].length > 0) {
+            newOffset -= srcSlots[i].length;
+            memcpy(temp + newOffset, pagebuf + srcSlots[i].offset, srcSlots[i].length);
+            dstSlots[i].offset = newOffset;
+            dstSlots[i].length = srcSlots[i].length;
+        } else {
+            dstSlots[i].offset = -1;
+            dstSlots[i].length = 0;
+        }
+    }
+
+    dstHdr->freeSpaceOffset = newOffset;
+    dstHdr->freeSpaceBytes = newOffset - (PAGE_HEADER_SIZE + numSlots * SLOT_SIZE);
+
+    memcpy(pagebuf, temp, PF_PAGE_SIZE);
+}
+
+// Record Operations                                                         
+int Slotted_InsertRecord(int fd, const char *record, int recLen, RID *rid) {
+    if (recLen <= 0 || recLen > (PF_PAGE_SIZE - PAGE_HEADER_SIZE - SLOT_SIZE)) {
+        return SLOTTED_RECLENGTH;
+    }
+
+    int pagenum = -1;
+    char *pagebuf = NULL;
+    int err;
+
+    // Try to insert into the last page of the file first (O(1) heap append) 
+    int numpages = PF_GetNumPages(fd);
+    if (numpages > 0) {
+        pagenum = numpages - 1;
+        err = PF_GetThisPage(fd, pagenum, &pagebuf);
+        if (err != PFE_OK) {
+            pagebuf = NULL;
+        }
+    }
+
+    // Check if current last page has room 
+    if (pagebuf != NULL) {
+        SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+        Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+
+        // Check for a deleted slot to reuse 
+        int targetSlot = -1;
+        for (int i = 0; i < hdr->numSlots; i++) {
+            if (slots[i].offset == -1) {
+                targetSlot = i;
+                break;
+            }
+        }
+
+        int slotSpaceNeeded = (targetSlot == -1) ? SLOT_SIZE : 0;
+        int totalNeeded = recLen + slotSpaceNeeded;
+
+        if (hdr->freeSpaceBytes >= totalNeeded) {
+            // Check if contiguous space is available, or if compaction needed 
+            int contiguous = hdr->freeSpaceOffset - (PAGE_HEADER_SIZE + (hdr->numSlots + (targetSlot == -1 ? 1 : 0)) * SLOT_SIZE);
+            if (contiguous < recLen) {
+                compact_page(pagebuf);
+                hdr = (SlottedPageHeader *)pagebuf;
+                slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+            }
+
+            //Place record at freeSpaceOffset - recLen 
+            hdr->freeSpaceOffset -= recLen;
+            memcpy(pagebuf + hdr->freeSpaceOffset, record, recLen);
+
+            if (targetSlot == -1) {
+                targetSlot = hdr->numSlots;
+                hdr->numSlots++;
+            }
+
+            slots[targetSlot].offset = hdr->freeSpaceOffset;
+            slots[targetSlot].length = (short)recLen;
+            hdr->freeSpaceBytes -= totalNeeded;
+            hdr->activeRecords++;
+
+            PF_MarkDirty(fd, pagenum);
+            PF_UnfixPage(fd, pagenum, FALSE);
+
+            rid->pageNum = pagenum;
+            rid->slotNum = targetSlot;
+            return SLOTTED_OK;
+        }
+
+        //Last page cannot fit record; unfix it 
+        PF_UnfixPage(fd, pagenum, FALSE);
+    }
+
+    //Allocate a new page 
+    err = PF_AllocPage(fd, &pagenum, &pagebuf);
+    if (err != PFE_OK) {
+        return SLOTTED_PF_ERROR;
+    }
+
+    init_page(pagebuf);
+    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+    Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+
+    hdr->freeSpaceOffset -= recLen;
+    memcpy(pagebuf + hdr->freeSpaceOffset, record, recLen);
+
+    hdr->numSlots = 1;
+    slots[0].offset = hdr->freeSpaceOffset;
+    slots[0].length = (short)recLen;
+    hdr->freeSpaceBytes -= (recLen + SLOT_SIZE);
+    hdr->activeRecords = 1;
+
+    PF_MarkDirty(fd, pagenum);
+    PF_UnfixPage(fd, pagenum, FALSE);
+
+    rid->pageNum = pagenum;
+    rid->slotNum = 0;
+    return SLOTTED_OK;
+}
+
+int Slotted_DeleteRecord(int fd, RID rid) {
+    char *pagebuf = NULL;
+    int err = PF_GetThisPage(fd, rid.pageNum, &pagebuf);
+    if (err != PFE_OK) {
+        return SLOTTED_PF_ERROR;
+    }
+
+    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+    Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+
+    if (rid.slotNum < 0 || rid.slotNum >= hdr->numSlots) {
+        PF_UnfixPage(fd, rid.pageNum, FALSE);
+        return SLOTTED_INVALIDRID;
+    }
+
+    if (slots[rid.slotNum].offset == -1) {
+        PF_UnfixPage(fd, rid.pageNum, FALSE);
+        return SLOTTED_RECNOTFOUND;
+    }
+
+    // Reclaim space 
+    hdr->freeSpaceBytes += slots[rid.slotNum].length;
+    slots[rid.slotNum].offset = -1;
+    slots[rid.slotNum].length = 0;
+    hdr->activeRecords--;
+
+    //Trim trailing deleted slots to recover slot directory bytes 
+    while (hdr->numSlots > 0 && slots[hdr->numSlots - 1].offset == -1) {
+        hdr->numSlots--;
+        hdr->freeSpaceBytes += SLOT_SIZE;
+    }
+
+    PF_MarkDirty(fd, rid.pageNum);
+    PF_UnfixPage(fd, rid.pageNum, FALSE);
+    return SLOTTED_OK;
+}
+
+int Slotted_GetRecord(int fd, RID rid, char *buf, int *recLen) {
+    char *pagebuf = NULL;
+    int err = PF_GetThisPage(fd, rid.pageNum, &pagebuf);
+    if (err != PFE_OK) {
+        return SLOTTED_PF_ERROR;
+    }
+
+    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+    Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+
+    if (rid.slotNum < 0 || rid.slotNum >= hdr->numSlots) {
+        PF_UnfixPage(fd, rid.pageNum, FALSE);
+        return SLOTTED_INVALIDRID;
+    }
+
+    if (slots[rid.slotNum].offset == -1) {
+        PF_UnfixPage(fd, rid.pageNum, FALSE);
+        return SLOTTED_RECNOTFOUND;
+    }
+
+    *recLen = slots[rid.slotNum].length;
+    memcpy(buf, pagebuf + slots[rid.slotNum].offset, *recLen);
+    buf[*recLen] = '\0';
+
+    PF_UnfixPage(fd, rid.pageNum, FALSE);
+    return SLOTTED_OK;
+}
+
+// Sequential Scan Operations
+int Slotted_OpenScan(int fd, SlottedScanDesc *scan) {
+    if (!scan) return SLOTTED_NOMEM;
+    scan->fd = fd;
+    scan->curPageNum = -1;
+    scan->curSlotNum = 0;
+    return SLOTTED_OK;
+}
+
+int Slotted_GetNextRecord(SlottedScanDesc *scan, RID *rid, char *buf, int *recLen) {
+    if (!scan) return SLOTTED_NOMEM;
+
+    int pagenum = scan->curPageNum;
+    char *pagebuf = NULL;
+    int err;
+
+    // If scan has not started, get first valid page 
+    if (pagenum == -1) {
+        err = PF_GetFirstPage(scan->fd, &pagenum, &pagebuf);
+        if (err != PFE_OK) {
+            return SLOTTED_EOF;
+        }
+        scan->curPageNum = pagenum;
+        scan->curSlotNum = 0;
+    } else {
+        err = PF_GetThisPage(scan->fd, pagenum, &pagebuf);
+        if (err != PFE_OK) {
+            // Current page invalid; try advancing 
+            err = PF_GetNextPage(scan->fd, &pagenum, &pagebuf);
+            if (err != PFE_OK) return SLOTTED_EOF;
+            scan->curPageNum = pagenum;
+            scan->curSlotNum = 0;
+        }
+    }
+
+    // Loop through pages and slots until an active record is found 
+    while (1) {
+        SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+        Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+
+        while (scan->curSlotNum < hdr->numSlots) {
+            int s = scan->curSlotNum;
+            if (slots[s].offset != -1 && slots[s].length > 0) {
+                // Found record 
+                *recLen = slots[s].length;
+                memcpy(buf, pagebuf + slots[s].offset, *recLen);
+                buf[*recLen] = '\0';
+
+                rid->pageNum = pagenum;
+                rid->slotNum = s;
+
+                scan->curSlotNum = s + 1;
+                PF_UnfixPage(scan->fd, pagenum, FALSE);
+                return SLOTTED_OK;
+            }
+            scan->curSlotNum++;
+        }
+
+        // Exhausted current page slots; move to next page 
+        PF_UnfixPage(scan->fd, pagenum, FALSE);
+        err = PF_GetNextPage(scan->fd, &pagenum, &pagebuf);
+        if (err != PFE_OK) {
+            return SLOTTED_EOF;
+        }
+        scan->curPageNum = pagenum;
+        scan->curSlotNum = 0;
+    }
+}
+
+int Slotted_CloseScan(SlottedScanDesc *scan) {
+    if (scan) {
+        scan->fd = -1;
+        scan->curPageNum = -1;
+        scan->curSlotNum = 0;
+    }
+    return SLOTTED_OK;
+}
+
+// Space Utilization Metrics
+int Slotted_GetSpaceStats(int fd, SlottedSpaceStats *stats) {
+    if (!stats) return SLOTTED_NOMEM;
+
+    memset(stats, 0, sizeof(SlottedSpaceStats));
+
+    int pagenum = -1;
+    char *pagebuf = NULL;
+    int err = PF_GetFirstPage(fd, &pagenum, &pagebuf);
+
+    while (err == PFE_OK) {
+        stats->numPages++;
+        SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
+        Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
+
+        stats->directoryBytes += (PAGE_HEADER_SIZE + hdr->numSlots * SLOT_SIZE);
+        stats->freeBytes += hdr->freeSpaceBytes;
+
+        for (int i = 0; i < hdr->numSlots; i++) {
+            if (slots[i].offset != -1 && slots[i].length > 0) {
+                stats->numRecords++;
+                stats->actualDataBytes += slots[i].length;
+            }
+        }
+
+        int prevpage = pagenum;
+        err = PF_GetNextPage(fd, &pagenum, &pagebuf);
+        PF_UnfixPage(fd, prevpage, FALSE);
+    }
+
+    stats->totalPageBytes = (long)stats->numPages * PF_PAGE_SIZE;
+    stats->utilizationPct = (stats->totalPageBytes > 0)? ((double)stats->actualDataBytes / (double)stats->totalPageBytes)* 100.0: 0.0;
+
+    return SLOTTED_OK;
+}
diff --git a/toydb/slotted/slotted.h b/toydb/slotted/slotted.h
new file mode 100644
index 0000000..fd4b40a
--- /dev/null
+++ b/toydb/slotted/slotted.h
@@ -0,0 +1,67 @@
+/*
+slotted.h - Slotted-Page Variable-Length Record Manager Interface
+*/
+
+#ifndef SLOTTED_H
+#define SLOTTED_H
+
+#include "../pflayer/pf.h"
+
+// Return & Error Codes
+#define SLOTTED_OK             0
+#define SLOTTED_NOMEM         -1
+#define SLOTTED_NORECSPACE    -2
+#define SLOTTED_INVALIDRID    -3
+#define SLOTTED_RECNOTFOUND   -4
+#define SLOTTED_EOF           -5
+#define SLOTTED_RECLENGTH     -6
+#define SLOTTED_PF_ERROR      -7
+
+// Record Identifier (RID): Unique address of a record (Page, Slot)
+typedef struct RID {
+    int pageNum;   // Page number in the underlying PF file
+    int slotNum;   // Slot index within that page's slot directory
+} RID;
+
+// RID <-> Integer conversions (for ToyDB AM layer index compatibility)
+#define RID_TO_INT(rid)       (((rid).pageNum << 16) | ((rid).slotNum & 0xFFFF))
+#define INT_TO_PAGENUM(val)   ((val) >> 16)
+#define INT_TO_SLOTNUM(val)   ((val) & 0xFFFF)
+
+// Scan Descriptor: Iterator state for sequential scanning across records
+typedef struct SlottedScanDesc {
+    int fd;          // Open file descriptor
+    int curPageNum;  // Current page being scanned
+    int curSlotNum;  // Current slot being checked on curPageNum
+} SlottedScanDesc;
+
+//Performance & Space Statistics for Slotted Storage
+typedef struct SlottedSpaceStats {
+    int numPages;           // Total allocated PF pages
+    int numRecords;         // Total active (non-deleted) records
+    long actualDataBytes;   // Sum of actual record payload lengths
+    long totalPageBytes;    // Total bytes allocated on disk (numPages * 4096)
+    long directoryBytes;    // Bytes used by page headers & slot directories
+    long freeBytes;         // Total unused / available bytes across pages
+    double utilizationPct;  // actualDataBytes / totalPageBytes * 100.0
+} SlottedSpaceStats;
+
+// Function Prototype
+int  Slotted_CreateFile(char *fname);
+int  Slotted_OpenFile(char *fname);
+int  Slotted_CloseFile(int fd);
+
+// Record Operations
+int  Slotted_InsertRecord(int fd, const char *record, int recLen, RID *rid);
+int  Slotted_DeleteRecord(int fd, RID rid);
+int  Slotted_GetRecord(int fd, RID rid, char *buf, int *recLen);
+
+// Sequential Scan Operations
+int  Slotted_OpenScan(int fd, SlottedScanDesc *scan);
+int  Slotted_GetNextRecord(SlottedScanDesc *scan, RID *rid, char *buf, int *recLen);
+int  Slotted_CloseScan(SlottedScanDesc *scan);
+
+// Space Utilization Metrics
+int  Slotted_GetSpaceStats(int fd, SlottedSpaceStats *stats);
+
+#endif
diff --git a/toydb/slotted/staticrecord.c b/toydb/slotted/staticrecord.c
new file mode 100644
index 0000000..937d4ee
--- /dev/null
+++ b/toydb/slotted/staticrecord.c
@@ -0,0 +1,141 @@
+//staticrecord.c - Static (Fixed-Length) Record Manager Implementation
+
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include "staticrecord.h"
+
+typedef struct StaticPageHeader {
+    short numRecords;   //Number of active records on this page
+    short maxSlots;     // Maximum fixed slots that fit on this page
+} StaticPageHeader;
+
+#define STATIC_PAGE_HEADER_SIZE ((int)sizeof(StaticPageHeader))
+
+int Static_CreateFile(char *fname) {
+    return PF_CreateFile(fname);
+}
+
+int Static_OpenFile(char *fname) {
+    return PF_OpenFile(fname);
+}
+
+int Static_CloseFile(int fd) {
+    return PF_CloseFile(fd);
+}
+
+static int calc_max_slots(int maxRecLen) {
+    int slotSize = (int)sizeof(short) + maxRecLen;
+    return (PF_PAGE_SIZE - STATIC_PAGE_HEADER_SIZE) / slotSize;
+}
+
+int Static_InsertRecord(int fd, int maxRecLen, const char *record, int recLen) {
+    if (recLen > maxRecLen) {
+        return STATIC_RECORD_TOO_BIG;
+    }
+
+    int maxSlots = calc_max_slots(maxRecLen);
+    if (maxSlots <= 0) {
+        return STATIC_NORECSPACE;
+    }
+
+    int slotSize = (int)sizeof(short) + maxRecLen;
+    int pagenum = -1;
+    char *pagebuf = NULL;
+    int err;
+
+    //Check last page of the file (O(1) append) 
+    int numpages = PF_GetNumPages(fd);
+    if (numpages > 0) {
+        pagenum = numpages - 1;
+        err = PF_GetThisPage(fd, pagenum, &pagebuf);
+        if (err != PFE_OK) {
+            pagebuf = NULL;
+        }
+    }
+
+    if (pagebuf != NULL) {
+        StaticPageHeader *hdr = (StaticPageHeader *)pagebuf;
+        if (hdr->numRecords < hdr->maxSlots) {
+            // Find empty slot 
+            for (int i = 0; i < hdr->maxSlots; i++) {
+                char *slotPtr = pagebuf + STATIC_PAGE_HEADER_SIZE +(i * slotSize);
+                short *lenPtr = (short *)slotPtr;
+                if (*lenPtr <= 0) {
+                    *lenPtr = (short)recLen;
+                    memcpy(slotPtr +sizeof(short), record, recLen);
+                    hdr->numRecords++;
+
+                    PF_MarkDirty(fd, pagenum);
+                    PF_UnfixPage(fd, pagenum, FALSE);
+                    return STATIC_OK;
+                }
+            }
+        }
+        PF_UnfixPage(fd, pagenum, FALSE);
+    }
+
+    //Allocate a new page 
+    err = PF_AllocPage(fd, &pagenum, &pagebuf);
+    if (err != PFE_OK) {
+        return STATIC_PF_ERROR;
+    }
+
+    StaticPageHeader *hdr = (StaticPageHeader *)pagebuf;
+    hdr->numRecords = 1;
+    hdr->maxSlots = (short)maxSlots;
+
+    // Initialize slots 
+    for (int i = 0; i < maxSlots; i++) {
+        char *slotPtr = pagebuf+ STATIC_PAGE_HEADER_SIZE + (i * slotSize);
+        short *lenPtr = (short *)slotPtr;
+        *lenPtr = 0;
+    }
+
+    // Insert into first slot 
+    char *slot0 = pagebuf +STATIC_PAGE_HEADER_SIZE;
+    short *len0 = (short *)slot0;
+    *len0 = (short)recLen;
+    memcpy(slot0+ sizeof(short), record, recLen);
+
+    PF_MarkDirty(fd, pagenum);
+    PF_UnfixPage(fd, pagenum, FALSE);
+    return STATIC_OK;
+}
+
+int Static_GetSpaceStats(int fd, int maxRecLen, StaticSpaceStats *stats) {
+    if (!stats) return STATIC_NOMEM;
+
+    memset(stats, 0, sizeof(StaticSpaceStats));
+    stats->maxRecLen = maxRecLen;
+
+    int slotSize = (int)sizeof(short) + maxRecLen;
+    int pagenum = -1;
+    char *pagebuf = NULL;
+    int err = PF_GetFirstPage(fd, &pagenum, &pagebuf);
+
+    while (err == PFE_OK) {
+        stats->numPages++;
+        StaticPageHeader *hdr = (StaticPageHeader *)pagebuf;
+
+        for (int i = 0; i < hdr->maxSlots; i++) {
+            char *slotPtr = pagebuf + STATIC_PAGE_HEADER_SIZE + (i * slotSize);
+            short len = *(short *)slotPtr;
+            if (len > 0) {
+                stats->numRecords++;
+                stats->actualDataBytes += len;
+                stats->internalFragBytes += (maxRecLen - len);
+            } else {
+                stats->unusedSlotBytes += slotSize;
+            }
+        }
+
+        int prevpage = pagenum;
+        err = PF_GetNextPage(fd, &pagenum, &pagebuf);
+        PF_UnfixPage(fd, prevpage, FALSE);
+    }
+
+    stats->totalPageBytes = (long)stats->numPages * PF_PAGE_SIZE;
+    stats->utilizationPct = (stats->totalPageBytes > 0) ? ((double)stats->actualDataBytes / (double)stats->totalPageBytes) * 100.0: 0.0;
+    return STATIC_OK;
+}
diff --git a/toydb/slotted/staticrecord.h b/toydb/slotted/staticrecord.h
new file mode 100644
index 0000000..0c15f21
--- /dev/null
+++ b/toydb/slotted/staticrecord.h
@@ -0,0 +1,34 @@
+//staticrecord.h - Static (Fixed-Length) Record Manager Interface
+
+#ifndef STATICRECORD_H
+#define STATICRECORD_H
+
+#include "../pflayer/pf.h"
+
+#define STATIC_OK             0
+#define STATIC_NOMEM         -1
+#define STATIC_NORECSPACE    -2
+#define STATIC_RECORD_TOO_BIG -3
+#define STATIC_EOF           -4
+#define STATIC_PF_ERROR      -5
+
+typedef struct StaticSpaceStats {
+    int maxRecLen; //Configured fixed slot size (bytes)
+    int numPages; //Total allocated PF pages
+    int numRecords;  //Total records successfully stored
+    long actualDataBytes; //Sum of actual data payload lengths
+    long totalPageBytes;  //Total allocated page bytes on disk
+    long internalFragBytes;//Bytes wasted inside allocated fixed slots
+    long unusedSlotBytes;  //Bytes in unallocated slots or page gaps
+    double utilizationPct;  //actualDataBytes / totalPageBytes * 100.0
+} StaticSpaceStats;
+
+//Function Prototypes
+int  Static_CreateFile(char *fname);
+int  Static_OpenFile(char *fname);
+int  Static_CloseFile(int fd);
+
+int  Static_InsertRecord(int fd, int maxRecLen, const char *record, int recLen);
+int  Static_GetSpaceStats(int fd, int maxRecLen, StaticSpaceStats *stats);
+
+#endif
\ No newline at end of file
diff --git a/toydb/slotted/testslotted.c b/toydb/slotted/testslotted.c
new file mode 100644
index 0000000..3ee1205
--- /dev/null
+++ b/toydb/slotted/testslotted.c
@@ -0,0 +1,177 @@
+//testslotted.c - Unit and integration tests for Slotted-Page Record Manager
+
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include <assert.h>
+#include <unistd.h>
+#include "slotted.h"
+
+#define TEST_DB "testslotted_db"
+#define STUDENT_FILE "../../data/student.txt"
+
+static void cleanup_db() {
+    unlink(TEST_DB);
+}
+
+static void test_basic_crud() {
+    printf("\nTest 1:Basic Record CRUD & Slot Operations\n");
+    cleanup_db();
+    PF_Init();
+
+    int err = Slotted_CreateFile(TEST_DB);
+    assert(err == PFE_OK);
+
+    int fd = Slotted_OpenFile(TEST_DB);
+    assert(fd >= 0);
+
+    //Insert 3 variable-length records 
+    RID rids[3];
+    const char *data0 = "Short record (20B)";
+    const char *data1 = "Medium length student record with more attributes for testing (62B)";
+    const char *data2 = "949981;95302001;XXXXXXXXX;M;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;XXXXXXXXX;;1;BTECH;;;";
+
+    err = Slotted_InsertRecord(fd, data0, strlen(data0), &rids[0]);
+    assert(err == SLOTTED_OK);
+    assert(rids[0].pageNum >= 0 && rids[0].slotNum == 0);
+
+    err = Slotted_InsertRecord(fd, data1, strlen(data1), &rids[1]);
+    assert(err == SLOTTED_OK);
+    assert(rids[1].slotNum == 1);
+
+    err = Slotted_InsertRecord(fd, data2, strlen(data2), &rids[2]);
+    assert(err == SLOTTED_OK);
+    assert(rids[2].slotNum == 2);
+
+    printf("Successfully inserted 3 variable-length records.\n");
+
+    //Retrieve records and verify content 
+    char buf[512];
+    int len;
+
+    err = Slotted_GetRecord(fd, rids[0], buf, &len);
+    assert(err == SLOTTED_OK);
+    assert(strcmp(buf, data0) == 0);
+
+    err = Slotted_GetRecord(fd, rids[1], buf, &len);
+    assert(err == SLOTTED_OK);
+    assert(strcmp(buf, data1) == 0);
+
+    err = Slotted_GetRecord(fd, rids[2], buf, &len);
+    assert(err == SLOTTED_OK);
+    assert(strcmp(buf, data2) == 0);
+
+    printf("Successfully retrieved and verified all 3 records by RID.\n");
+
+    //Delete middle record (slot 1) 
+    err = Slotted_DeleteRecord(fd, rids[1]);
+    assert(err == SLOTTED_OK);
+
+    //Getting deleted record should fail 
+    err = Slotted_GetRecord(fd, rids[1], buf, &len);
+    assert(err == SLOTTED_RECNOTFOUND);
+    printf("Deleted record at slot 1 verified (SLOTTED_RECNOTFOUND).\n");
+
+    //Insert new record - should reuse slot 1 
+    RID newRid;
+    const char *dataNew = "Replacement record for slot 1";
+    err = Slotted_InsertRecord(fd, dataNew, strlen(dataNew), &newRid);
+    assert(err == SLOTTED_OK);
+    assert(newRid.slotNum == 1); // Reused deleted slot 
+
+    err = Slotted_GetRecord(fd, newRid, buf, &len);
+    assert(err == SLOTTED_OK);
+    assert(strcmp(buf, dataNew) == 0);
+    printf("Successfully verified slot reuse upon insertion.\n");
+
+    Slotted_CloseFile(fd);
+    cleanup_db();
+    printf("Test 1 passed!\n");
+}
+
+static void test_sequential_scan() {
+    printf("\nTest 2:Sequential Scan & Student Data Loading\n");
+    cleanup_db();
+    PF_Init();
+
+    int err = Slotted_CreateFile(TEST_DB);
+    assert(err == PFE_OK);
+
+    int fd = Slotted_OpenFile(TEST_DB);
+    assert(fd >= 0);
+
+    // Open student.txt 
+    FILE *fp = fopen(STUDENT_FILE, "r");
+    if (!fp) {
+        // Try relative path 
+        fp = fopen("data/student.txt", "r");
+    }
+    assert(fp != NULL);
+
+    char line[512];
+    int insertedCount = 0;
+
+    //Skip header line 
+    if (fgets(line, sizeof(line), fp)) {
+        while (fgets(line, sizeof(line), fp)) {
+            // Trim trailing newline 
+            int len = strlen(line);
+            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
+                line[--len] = '\0';
+            }
+            if (len == 0) continue;
+
+            RID rid;
+            err = Slotted_InsertRecord(fd, line, len, &rid);
+            assert(err == SLOTTED_OK);
+            insertedCount++;
+        }
+    }
+    fclose(fp);
+    printf("Inserted %d student records into slotted-page database.\n", insertedCount);
+
+    // Test sequential scan 
+    SlottedScanDesc scan;
+    err = Slotted_OpenScan(fd, &scan);
+    assert(err == SLOTTED_OK);
+
+    RID scanRid;
+    char recordBuf[512];
+    int recordLen;
+    int scannedCount = 0;
+
+    while (Slotted_GetNextRecord(&scan, &scanRid, recordBuf, &recordLen) == SLOTTED_OK) {
+        scannedCount++;
+    }
+    Slotted_CloseScan(&scan);
+
+    printf("Sequential scan retrieved %d records (expected: %d).\n", scannedCount, insertedCount);
+    assert(scannedCount == insertedCount);
+
+    // Check space statistics 
+    SlottedSpaceStats stats;
+    Slotted_GetSpaceStats(fd, &stats);
+    printf("Slotted Space Stats:\n");
+    printf("  Pages allocated: %d (%ld KB)\n", stats.numPages, stats.totalPageBytes / 1024);
+    printf("  Records stored:  %d\n", stats.numRecords);
+    printf("  Actual data:     %ld bytes\n", stats.actualDataBytes);
+    printf("  Directory bytes: %ld bytes\n", stats.directoryBytes);
+    printf("  Utilization:     %.2f%%\n", stats.utilizationPct);
+
+    assert(stats.numRecords == insertedCount);
+    assert(stats.utilizationPct > 80.0); // Slotted page utilization is high 
+
+    Slotted_CloseFile(fd);
+    cleanup_db();
+    printf("[✔] Test 2 passed!\n");
+}
+
+int main() {
+    printf("SLOTTED PAGE UNIT TESTS\n");
+
+    test_basic_crud();
+    test_sequential_scan();
+
+    printf("\nALL OBJECTIVE 2 UNIT TESTS PASSED SUCCESSFULLY!\n");
+    return 0;
+}
commit cb3f843b3cd46ca6b0783355e38f567fcf6cc95e
Author: Ved Mitra Verma <vedmitraverma24@gmail.com>
Date:   Thu Nov 5 00:45:25 2026 +0530

    objective-2: modification in PF layer

diff --git a/toydb/pflayer/pf.c b/toydb/pflayer/pf.c
index 3cec810..3d2f8fb 100644
--- a/toydb/pflayer/pf.c
+++ b/toydb/pflayer/pf.c
@@ -87,6 +87,24 @@ RETURN VALUE:
 	return PFftab[fd].strategy;
 }
 
+int PF_GetNumPages(fd)
+int fd;
+/*
+SPECIFICATIONS:
+	Returns the total number of pages in the file
+AUTHOR:
+	Ved
+RETURN VALUE:
+	Number of pages if valid, -1 if error
+*/
+{
+	if (PFinvalidFd(fd)){
+		PFerrno = PFE_FD;
+		return(-1);
+	}
+	return PFftab[fd].hdr.numpages;
+}
+
 static PFftabFindFree()
 /****************************************************************************
 SPECIFICATIONS:
diff --git a/toydb/pflayer/pf.h b/toydb/pflayer/pf.h
index 304d956..9562d0c 100644
--- a/toydb/pflayer/pf.h
+++ b/toydb/pflayer/pf.h
@@ -1,4 +1,7 @@
 /* pf.h: externs and error codes for Paged File Interface*/
+#ifndef PF_H
+#define PF_H
+
 #ifndef TRUE
 #define TRUE 1		
 #endif
@@ -58,7 +61,10 @@ typedef struct PFstats{
 // Page replacement algorithm policy methods
 int  PF_OpenFileWithStrategy(char *fname, int strategy);
 int  PF_MarkDirty(int fd, int pagenum);
-int PF_SetBufferSize(int size);
+int  PF_SetBufferSize(int size);
+int  PF_GetNumPages(int fd);
 void PF_GetStats(PFstats *stats);
 void PF_PrintStats(void);
-void PF_ResetStats(void);
\ No newline at end of file
+void PF_ResetStats(void);
+
+#endif
\ No newline at end of file
