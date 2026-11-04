//slotted.c - Slotted-Page Variable-Length Record Manager Implementation

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "slotted.h"


// Internal Slotted Page Binary Layout

typedef struct Slot {
    short offset;   // Byte offset of record within the page (-1 if deleted) 
    short length;   // Length of record in bytes (0 if deleted) 
} Slot;

typedef struct SlottedPageHeader {
    short numSlots;         // Total number of slot entries in slot directory 
    short freeSpaceOffset;  // Byte offset where free space ends & data begins 
    short freeSpaceBytes;   // Total contiguous/recoverable free bytes on page 
    short activeRecords;    // Count of active (non-deleted) records 
} SlottedPageHeader;

#define PAGE_HEADER_SIZE ((int)sizeof(SlottedPageHeader))
#define SLOT_SIZE        ((int)sizeof(Slot))

// Forward declarations 
static void init_page(char *pagebuf);
static void compact_page(char *pagebuf);

// File Level Operations                                                     
int Slotted_CreateFile(char *fname) {
    return PF_CreateFile(fname);
}

int Slotted_OpenFile(char *fname) {
    return PF_OpenFile(fname);
}

int Slotted_CloseFile(int fd) {
    return PF_CloseFile(fd);
}

// Helper Functions                                                          
static void init_page(char *pagebuf) {
    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
    hdr->numSlots = 0;
    hdr->freeSpaceOffset = PF_PAGE_SIZE;
    hdr->freeSpaceBytes = PF_PAGE_SIZE - PAGE_HEADER_SIZE;
    hdr->activeRecords = 0;
}

static void compact_page(char *pagebuf) {
    char temp[PF_PAGE_SIZE];
    SlottedPageHeader *srcHdr = (SlottedPageHeader *)pagebuf;
    SlottedPageHeader *dstHdr = (SlottedPageHeader *)temp;
    Slot *srcSlots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
    Slot *dstSlots = (Slot *)(temp + PAGE_HEADER_SIZE);

    int numSlots = srcHdr->numSlots;
    short newOffset = PF_PAGE_SIZE;

    // Copy header 
    *dstHdr = *srcHdr;

    // Pack active records tightly from bottom of page upwards 
    for (int i = 0; i < numSlots; i++) {
        if (srcSlots[i].offset != -1 && srcSlots[i].length > 0) {
            newOffset -= srcSlots[i].length;
            memcpy(temp + newOffset, pagebuf + srcSlots[i].offset, srcSlots[i].length);
            dstSlots[i].offset = newOffset;
            dstSlots[i].length = srcSlots[i].length;
        } else {
            dstSlots[i].offset = -1;
            dstSlots[i].length = 0;
        }
    }

    dstHdr->freeSpaceOffset = newOffset;
    dstHdr->freeSpaceBytes = newOffset - (PAGE_HEADER_SIZE + numSlots * SLOT_SIZE);

    memcpy(pagebuf, temp, PF_PAGE_SIZE);
}

// Record Operations                                                         
int Slotted_InsertRecord(int fd, const char *record, int recLen, RID *rid) {
    if (recLen <= 0 || recLen > (PF_PAGE_SIZE - PAGE_HEADER_SIZE - SLOT_SIZE)) {
        return SLOTTED_RECLENGTH;
    }

    int pagenum = -1;
    char *pagebuf = NULL;
    int err;

    // Try to insert into the last page of the file first (O(1) heap append) 
    int numpages = PF_GetNumPages(fd);
    if (numpages > 0) {
        pagenum = numpages - 1;
        err = PF_GetThisPage(fd, pagenum, &pagebuf);
        if (err != PFE_OK) {
            pagebuf = NULL;
        }
    }

    // Check if current last page has room 
    if (pagebuf != NULL) {
        SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
        Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);

        // Check for a deleted slot to reuse 
        int targetSlot = -1;
        for (int i = 0; i < hdr->numSlots; i++) {
            if (slots[i].offset == -1) {
                targetSlot = i;
                break;
            }
        }

        int slotSpaceNeeded = (targetSlot == -1) ? SLOT_SIZE : 0;
        int totalNeeded = recLen + slotSpaceNeeded;

        if (hdr->freeSpaceBytes >= totalNeeded) {
            // Check if contiguous space is available, or if compaction needed 
            int contiguous = hdr->freeSpaceOffset - (PAGE_HEADER_SIZE + (hdr->numSlots + (targetSlot == -1 ? 1 : 0)) * SLOT_SIZE);
            if (contiguous < recLen) {
                compact_page(pagebuf);
                hdr = (SlottedPageHeader *)pagebuf;
                slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);
            }

            //Place record at freeSpaceOffset - recLen 
            hdr->freeSpaceOffset -= recLen;
            memcpy(pagebuf + hdr->freeSpaceOffset, record, recLen);

            if (targetSlot == -1) {
                targetSlot = hdr->numSlots;
                hdr->numSlots++;
            }

            slots[targetSlot].offset = hdr->freeSpaceOffset;
            slots[targetSlot].length = (short)recLen;
            hdr->freeSpaceBytes -= totalNeeded;
            hdr->activeRecords++;

            PF_MarkDirty(fd, pagenum);
            PF_UnfixPage(fd, pagenum, FALSE);

            rid->pageNum = pagenum;
            rid->slotNum = targetSlot;
            return SLOTTED_OK;
        }

        //Last page cannot fit record; unfix it 
        PF_UnfixPage(fd, pagenum, FALSE);
    }

    //Allocate a new page 
    err = PF_AllocPage(fd, &pagenum, &pagebuf);
    if (err != PFE_OK) {
        return SLOTTED_PF_ERROR;
    }

    init_page(pagebuf);
    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
    Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);

    hdr->freeSpaceOffset -= recLen;
    memcpy(pagebuf + hdr->freeSpaceOffset, record, recLen);

    hdr->numSlots = 1;
    slots[0].offset = hdr->freeSpaceOffset;
    slots[0].length = (short)recLen;
    hdr->freeSpaceBytes -= (recLen + SLOT_SIZE);
    hdr->activeRecords = 1;

    PF_MarkDirty(fd, pagenum);
    PF_UnfixPage(fd, pagenum, FALSE);

    rid->pageNum = pagenum;
    rid->slotNum = 0;
    return SLOTTED_OK;
}

int Slotted_DeleteRecord(int fd, RID rid) {
    char *pagebuf = NULL;
    int err = PF_GetThisPage(fd, rid.pageNum, &pagebuf);
    if (err != PFE_OK) {
        return SLOTTED_PF_ERROR;
    }

    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
    Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);

    if (rid.slotNum < 0 || rid.slotNum >= hdr->numSlots) {
        PF_UnfixPage(fd, rid.pageNum, FALSE);
        return SLOTTED_INVALIDRID;
    }

    if (slots[rid.slotNum].offset == -1) {
        PF_UnfixPage(fd, rid.pageNum, FALSE);
        return SLOTTED_RECNOTFOUND;
    }

    // Reclaim space 
    hdr->freeSpaceBytes += slots[rid.slotNum].length;
    slots[rid.slotNum].offset = -1;
    slots[rid.slotNum].length = 0;
    hdr->activeRecords--;

    //Trim trailing deleted slots to recover slot directory bytes 
    while (hdr->numSlots > 0 && slots[hdr->numSlots - 1].offset == -1) {
        hdr->numSlots--;
        hdr->freeSpaceBytes += SLOT_SIZE;
    }

    PF_MarkDirty(fd, rid.pageNum);
    PF_UnfixPage(fd, rid.pageNum, FALSE);
    return SLOTTED_OK;
}

int Slotted_GetRecord(int fd, RID rid, char *buf, int *recLen) {
    char *pagebuf = NULL;
    int err = PF_GetThisPage(fd, rid.pageNum, &pagebuf);
    if (err != PFE_OK) {
        return SLOTTED_PF_ERROR;
    }

    SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
    Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);

    if (rid.slotNum < 0 || rid.slotNum >= hdr->numSlots) {
        PF_UnfixPage(fd, rid.pageNum, FALSE);
        return SLOTTED_INVALIDRID;
    }

    if (slots[rid.slotNum].offset == -1) {
        PF_UnfixPage(fd, rid.pageNum, FALSE);
        return SLOTTED_RECNOTFOUND;
    }

    *recLen = slots[rid.slotNum].length;
    memcpy(buf, pagebuf + slots[rid.slotNum].offset, *recLen);
    buf[*recLen] = '\0';

    PF_UnfixPage(fd, rid.pageNum, FALSE);
    return SLOTTED_OK;
}

// Sequential Scan Operations
int Slotted_OpenScan(int fd, SlottedScanDesc *scan) {
    if (!scan) return SLOTTED_NOMEM;
    scan->fd = fd;
    scan->curPageNum = -1;
    scan->curSlotNum = 0;
    return SLOTTED_OK;
}

int Slotted_GetNextRecord(SlottedScanDesc *scan, RID *rid, char *buf, int *recLen) {
    if (!scan) return SLOTTED_NOMEM;

    int pagenum = scan->curPageNum;
    char *pagebuf = NULL;
    int err;

    // If scan has not started, get first valid page 
    if (pagenum == -1) {
        err = PF_GetFirstPage(scan->fd, &pagenum, &pagebuf);
        if (err != PFE_OK) {
            return SLOTTED_EOF;
        }
        scan->curPageNum = pagenum;
        scan->curSlotNum = 0;
    } else {
        err = PF_GetThisPage(scan->fd, pagenum, &pagebuf);
        if (err != PFE_OK) {
            // Current page invalid; try advancing 
            err = PF_GetNextPage(scan->fd, &pagenum, &pagebuf);
            if (err != PFE_OK) return SLOTTED_EOF;
            scan->curPageNum = pagenum;
            scan->curSlotNum = 0;
        }
    }

    // Loop through pages and slots until an active record is found 
    while (1) {
        SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
        Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);

        while (scan->curSlotNum < hdr->numSlots) {
            int s = scan->curSlotNum;
            if (slots[s].offset != -1 && slots[s].length > 0) {
                // Found record 
                *recLen = slots[s].length;
                memcpy(buf, pagebuf + slots[s].offset, *recLen);
                buf[*recLen] = '\0';

                rid->pageNum = pagenum;
                rid->slotNum = s;

                scan->curSlotNum = s + 1;
                PF_UnfixPage(scan->fd, pagenum, FALSE);
                return SLOTTED_OK;
            }
            scan->curSlotNum++;
        }

        // Exhausted current page slots; move to next page 
        PF_UnfixPage(scan->fd, pagenum, FALSE);
        err = PF_GetNextPage(scan->fd, &pagenum, &pagebuf);
        if (err != PFE_OK) {
            return SLOTTED_EOF;
        }
        scan->curPageNum = pagenum;
        scan->curSlotNum = 0;
    }
}

int Slotted_CloseScan(SlottedScanDesc *scan) {
    if (scan) {
        scan->fd = -1;
        scan->curPageNum = -1;
        scan->curSlotNum = 0;
    }
    return SLOTTED_OK;
}

// Space Utilization Metrics
int Slotted_GetSpaceStats(int fd, SlottedSpaceStats *stats) {
    if (!stats) return SLOTTED_NOMEM;

    memset(stats, 0, sizeof(SlottedSpaceStats));

    int pagenum = -1;
    char *pagebuf = NULL;
    int err = PF_GetFirstPage(fd, &pagenum, &pagebuf);

    while (err == PFE_OK) {
        stats->numPages++;
        SlottedPageHeader *hdr = (SlottedPageHeader *)pagebuf;
        Slot *slots = (Slot *)(pagebuf + PAGE_HEADER_SIZE);

        stats->directoryBytes += (PAGE_HEADER_SIZE + hdr->numSlots * SLOT_SIZE);
        stats->freeBytes += hdr->freeSpaceBytes;

        for (int i = 0; i < hdr->numSlots; i++) {
            if (slots[i].offset != -1 && slots[i].length > 0) {
                stats->numRecords++;
                stats->actualDataBytes += slots[i].length;
            }
        }

        int prevpage = pagenum;
        err = PF_GetNextPage(fd, &pagenum, &pagebuf);
        PF_UnfixPage(fd, prevpage, FALSE);
    }

    stats->totalPageBytes = (long)stats->numPages * PF_PAGE_SIZE;
    stats->utilizationPct = (stats->totalPageBytes > 0)? ((double)stats->actualDataBytes / (double)stats->totalPageBytes)* 100.0: 0.0;

    return SLOTTED_OK;
}
