//staticrecord.c - Static (Fixed-Length) Record Manager Implementation

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "staticrecord.h"

typedef struct StaticPageHeader {
    short numRecords;   //Number of active records on this page
    short maxSlots;     // Maximum fixed slots that fit on this page
} StaticPageHeader;

#define STATIC_PAGE_HEADER_SIZE ((int)sizeof(StaticPageHeader))

int Static_CreateFile(char *fname) {
    return PF_CreateFile(fname);
}

int Static_OpenFile(char *fname) {
    return PF_OpenFile(fname);
}

int Static_CloseFile(int fd) {
    return PF_CloseFile(fd);
}

static int calc_max_slots(int maxRecLen) {
    int slotSize = (int)sizeof(short) + maxRecLen;
    return (PF_PAGE_SIZE - STATIC_PAGE_HEADER_SIZE) / slotSize;
}

int Static_InsertRecord(int fd, int maxRecLen, const char *record, int recLen) {
    if (recLen > maxRecLen) {
        return STATIC_RECORD_TOO_BIG;
    }

    int maxSlots = calc_max_slots(maxRecLen);
    if (maxSlots <= 0) {
        return STATIC_NORECSPACE;
    }

    int slotSize = (int)sizeof(short) + maxRecLen;
    int pagenum = -1;
    char *pagebuf = NULL;
    int err;

    //Check last page of the file (O(1) append) 
    int numpages = PF_GetNumPages(fd);
    if (numpages > 0) {
        pagenum = numpages - 1;
        err = PF_GetThisPage(fd, pagenum, &pagebuf);
        if (err != PFE_OK) {
            pagebuf = NULL;
        }
    }

    if (pagebuf != NULL) {
        StaticPageHeader *hdr = (StaticPageHeader *)pagebuf;
        if (hdr->numRecords < hdr->maxSlots) {
            // Find empty slot 
            for (int i = 0; i < hdr->maxSlots; i++) {
                char *slotPtr = pagebuf + STATIC_PAGE_HEADER_SIZE +(i * slotSize);
                short *lenPtr = (short *)slotPtr;
                if (*lenPtr <= 0) {
                    *lenPtr = (short)recLen;
                    memcpy(slotPtr +sizeof(short), record, recLen);
                    hdr->numRecords++;

                    PF_MarkDirty(fd, pagenum);
                    PF_UnfixPage(fd, pagenum, FALSE);
                    return STATIC_OK;
                }
            }
        }
        PF_UnfixPage(fd, pagenum, FALSE);
    }

    //Allocate a new page 
    err = PF_AllocPage(fd, &pagenum, &pagebuf);
    if (err != PFE_OK) {
        return STATIC_PF_ERROR;
    }

    StaticPageHeader *hdr = (StaticPageHeader *)pagebuf;
    hdr->numRecords = 1;
    hdr->maxSlots = (short)maxSlots;

    // Initialize slots 
    for (int i = 0; i < maxSlots; i++) {
        char *slotPtr = pagebuf+ STATIC_PAGE_HEADER_SIZE + (i * slotSize);
        short *lenPtr = (short *)slotPtr;
        *lenPtr = 0;
    }

    // Insert into first slot 
    char *slot0 = pagebuf +STATIC_PAGE_HEADER_SIZE;
    short *len0 = (short *)slot0;
    *len0 = (short)recLen;
    memcpy(slot0+ sizeof(short), record, recLen);

    PF_MarkDirty(fd, pagenum);
    PF_UnfixPage(fd, pagenum, FALSE);
    return STATIC_OK;
}

int Static_GetSpaceStats(int fd, int maxRecLen, StaticSpaceStats *stats) {
    if (!stats) return STATIC_NOMEM;

    memset(stats, 0, sizeof(StaticSpaceStats));
    stats->maxRecLen = maxRecLen;

    int slotSize = (int)sizeof(short) + maxRecLen;
    int pagenum = -1;
    char *pagebuf = NULL;
    int err = PF_GetFirstPage(fd, &pagenum, &pagebuf);

    while (err == PFE_OK) {
        stats->numPages++;
        StaticPageHeader *hdr = (StaticPageHeader *)pagebuf;

        for (int i = 0; i < hdr->maxSlots; i++) {
            char *slotPtr = pagebuf + STATIC_PAGE_HEADER_SIZE + (i * slotSize);
            short len = *(short *)slotPtr;
            if (len > 0) {
                stats->numRecords++;
                stats->actualDataBytes += len;
                stats->internalFragBytes += (maxRecLen - len);
            } else {
                stats->unusedSlotBytes += slotSize;
            }
        }

        int prevpage = pagenum;
        err = PF_GetNextPage(fd, &pagenum, &pagebuf);
        PF_UnfixPage(fd, prevpage, FALSE);
    }

    stats->totalPageBytes = (long)stats->numPages * PF_PAGE_SIZE;
    stats->utilizationPct = (stats->totalPageBytes > 0) ? ((double)stats->actualDataBytes / (double)stats->totalPageBytes) * 100.0: 0.0;
    return STATIC_OK;
}
