//staticrecord.h - Static (Fixed-Length) Record Manager Interface

#ifndef STATICRECORD_H
#define STATICRECORD_H

#include "../pflayer/pf.h"

#define STATIC_OK             0
#define STATIC_NOMEM         -1
#define STATIC_NORECSPACE    -2
#define STATIC_RECORD_TOO_BIG -3
#define STATIC_EOF           -4
#define STATIC_PF_ERROR      -5

typedef struct StaticSpaceStats {
    int maxRecLen; //Configured fixed slot size (bytes)
    int numPages; //Total allocated PF pages
    int numRecords;  //Total records successfully stored
    long actualDataBytes; //Sum of actual data payload lengths
    long totalPageBytes;  //Total allocated page bytes on disk
    long internalFragBytes;//Bytes wasted inside allocated fixed slots
    long unusedSlotBytes;  //Bytes in unallocated slots or page gaps
    double utilizationPct;  //actualDataBytes / totalPageBytes * 100.0
} StaticSpaceStats;

//Function Prototypes
int  Static_CreateFile(char *fname);
int  Static_OpenFile(char *fname);
int  Static_CloseFile(int fd);

int  Static_InsertRecord(int fd, int maxRecLen, const char *record, int recLen);
int  Static_GetSpaceStats(int fd, int maxRecLen, StaticSpaceStats *stats);

#endif