/*
slotted.h - Slotted-Page Variable-Length Record Manager Interface
*/

#ifndef SLOTTED_H
#define SLOTTED_H

#include "../pflayer/pf.h"

// Return & Error Codes
#define SLOTTED_OK             0
#define SLOTTED_NOMEM         -1
#define SLOTTED_NORECSPACE    -2
#define SLOTTED_INVALIDRID    -3
#define SLOTTED_RECNOTFOUND   -4
#define SLOTTED_EOF           -5
#define SLOTTED_RECLENGTH     -6
#define SLOTTED_PF_ERROR      -7

// Record Identifier (RID): Unique address of a record (Page, Slot)
typedef struct RID {
    int pageNum;   // Page number in the underlying PF file
    int slotNum;   // Slot index within that page's slot directory
} RID;

// RID <-> Integer conversions (for ToyDB AM layer index compatibility)
#define RID_TO_INT(rid)       (((rid).pageNum << 16) | ((rid).slotNum & 0xFFFF))
#define INT_TO_PAGENUM(val)   ((val) >> 16)
#define INT_TO_SLOTNUM(val)   ((val) & 0xFFFF)
#define INT_TO_RID(val)       ((RID){ INT_TO_PAGENUM(val), INT_TO_SLOTNUM(val) })

// Scan Descriptor: Iterator state for sequential scanning across records
typedef struct SlottedScanDesc {
    int fd;          // Open file descriptor
    int curPageNum;  // Current page being scanned
    int curSlotNum;  // Current slot being checked on curPageNum
} SlottedScanDesc;

//Performance & Space Statistics for Slotted Storage
typedef struct SlottedSpaceStats {
    int numPages;           // Total allocated PF pages
    int numRecords;         // Total active (non-deleted) records
    long actualDataBytes;   // Sum of actual record payload lengths
    long totalPageBytes;    // Total bytes allocated on disk (numPages * 4096)
    long directoryBytes;    // Bytes used by page headers & slot directories
    long freeBytes;         // Total unused / available bytes across pages
    double utilizationPct;  // actualDataBytes / totalPageBytes * 100.0
} SlottedSpaceStats;

// Function Prototype
int  Slotted_CreateFile(char *fname);
int  Slotted_OpenFile(char *fname);
int  Slotted_CloseFile(int fd);

// Record Operations
int  Slotted_InsertRecord(int fd, const char *record, int recLen, RID *rid);
int  Slotted_DeleteRecord(int fd, RID rid);
int  Slotted_GetRecord(int fd, RID rid, char *buf, int *recLen);

// Sequential Scan Operations
int  Slotted_OpenScan(int fd, SlottedScanDesc *scan);
int  Slotted_GetNextRecord(SlottedScanDesc *scan, RID *rid, char *buf, int *recLen);
int  Slotted_CloseScan(SlottedScanDesc *scan);

// Space Utilization Metrics
int  Slotted_GetSpaceStats(int fd, SlottedSpaceStats *stats);

#endif
