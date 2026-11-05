/*
 * ambulk.c - Bottom-Up Bulk Loading for B+ Tree Indices in ToyDB
 *
 * Implements bottom-up B+ tree construction for pre-sorted keys:
 * 1. Validates parameters and pre-sorts input entries by key and recId.
 * 2. Creates the index file and allocates Page 0 as reserved root placeholder.
 * 3. Sequentially constructs leaf pages up to fillFactor (default 90%),
 *    chaining leaves via nextLeafPage.
 * 4. Extracts separator keys (first key of each subsequent leaf) and child pointers.
 * 5. Builds internal node levels bottom-up level-by-level until 1 root remains.
 * 6. Writes the final root node directly into Page 0 (ToyDB root requirement).
 * 7. Closes file cleanly and flushes buffer pool.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "am.h"
#include "pf.h"

// Structure to track separator keys and child pointers promoted to parent levels
typedef struct {
    char key[AM_MAXATTRLENGTH];
    int childPageNum;
} AM_ChildItem;

// Global context for qsort comparator
static int g_bulk_attrType = 'c';
static int g_bulk_attrLength = 8;

static int bulk_entry_compare(const void *a, const void *b) {
    const AM_BulkEntry *ea = (const AM_BulkEntry *)a;
    const AM_BulkEntry *eb = (const AM_BulkEntry *)b;
    int cmp = AM_Compare((char *)eb->key, g_bulk_attrType, g_bulk_attrLength, (char *)ea->key);
    if (cmp != 0) return cmp;
    if (ea->recId < eb->recId) return -1;
    if (ea->recId > eb->recId) return 1;
    return 0;
}

int AM_BulkLoad(char *fileName, int indexNo, char attrType, int attrLength,
                int fillFactor, int numEntries, AM_BulkEntry *entries) {
    char indexfName[AM_MAX_FNAME_LENGTH];
    int fileDesc;
    int errVal;
    int maxKeys;
    int rootPageNum;
    char *rootBuf;

    //Parameter Validation
    if ((attrType != 'c') && (attrType != 'f') && (attrType != 'i')) {
        AM_Errno = AME_INVALIDATTRTYPE;
        return AME_INVALIDATTRTYPE;
    }
    if ((attrLength < 1) || (attrLength > 255)) {
        AM_Errno = AME_INVALIDATTRLENGTH;
        return AME_INVALIDATTRLENGTH;
    }
    if (attrLength != 4 && attrType != 'c') {
        AM_Errno = AME_INVALIDATTRLENGTH;
        return AME_INVALIDATTRLENGTH;
    }
    if (numEntries <= 0 || entries == NULL) {
        return AME_OK;
    }
    if (fillFactor < 50 || fillFactor > 100) {
        fillFactor = 90; // Default fill factor: 90%
    }

    // Pre-Sort Entries (if not already sorted)
    g_bulk_attrType = attrType;
    g_bulk_attrLength = attrLength;
    qsort(entries, numEntries, sizeof(AM_BulkEntry), bulk_entry_compare);

    //Create and Open Index File
    sprintf(indexfName, "%s.%d", fileName, indexNo);
    errVal = PF_CreateFile(indexfName);
    if (errVal != PFE_OK) {
        AM_Errno = AME_PF;
        return AME_PF;
    }

    fileDesc = PF_OpenFile(indexfName);
    if (fileDesc < 0) {
        AM_Errno = AME_PF;
        return AME_PF;
    }

    //Reserve Page 0 as Root Placeholder
    errVal = PF_AllocPage(fileDesc, &rootPageNum, &rootBuf);
    if (errVal != PFE_OK) {
        PF_CloseFile(fileDesc);
        AM_Errno = AME_PF;
        return AME_PF;
    }
    memset(rootBuf, 0, PF_PAGE_SIZE);
    errVal = PF_UnfixPage(fileDesc, rootPageNum, FALSE);
    if (errVal != PFE_OK) {
        PF_CloseFile(fileDesc);
        AM_Errno = AME_PF;
        return AME_PF;
    }

    // Compute maximum keys for internal nodes (must be even in ToyDB)
    maxKeys = (PF_PAGE_SIZE - AM_sint - AM_si) / (AM_si + attrLength);
    if ((maxKeys % 2) != 0) maxKeys--;

    int recSize = attrLength + AM_ss;          // size of key directory entry in leaf
    int recNodeSize = AM_si + AM_ss;          // size of recId linked-list node
    int maxLeafUsable = ((PF_PAGE_SIZE - AM_sl) * fillFactor) / 100;

    // Level 0: Build Leaf Pages Sequentially
    int firstLeafPage = -1;
    int curLeafPage = -1;
    char *curLeafBuf = NULL;
    AM_LEAFHEADER *curLhdr = NULL;
    int prevLeafPage = -1;
    char *prevLeafBuf = NULL;

    // Parent items buffer
    int parentCapacity = numEntries + 10;
    AM_ChildItem *parentItems = (AM_ChildItem *)malloc(parentCapacity * sizeof(AM_ChildItem));
    if (parentItems == NULL) {
        PF_CloseFile(fileDesc);
        AM_Errno = AME_INTERROR;
        return AME_INTERROR;
    }
    int numParentItems = 0;

    for (int i = 0; i < numEntries; i++) {
        int isDuplicate = 0;
        if (curLhdr != NULL && curLhdr->numKeys > 0) {
            char *lastKey = curLeafBuf + AM_sl + (curLhdr->numKeys - 1) * recSize;
            if (AM_Compare(lastKey, attrType, attrLength, entries[i].key) == 0) {
                isDuplicate = 1;
            }
        }

        int spaceNeeded = isDuplicate ? recNodeSize : (recSize + recNodeSize);
        int currentUsed = (curLhdr != NULL) ?
            ((curLhdr->keyPtr - AM_sl) + (PF_PAGE_SIZE - curLhdr->recIdPtr)) : 0;

        // Check if a new leaf page must be started
        if (curLhdr == NULL ||
            (!isDuplicate && ((currentUsed + spaceNeeded > maxLeafUsable) ||
                              ((curLhdr->recIdPtr - curLhdr->keyPtr) < spaceNeeded))) ||
            (isDuplicate && ((curLhdr->recIdPtr - curLhdr->keyPtr) < spaceNeeded))) {

            if (curLeafPage != -1) {
                prevLeafPage = curLeafPage;
                prevLeafBuf = curLeafBuf;
            }

            // Allocate next leaf page
            errVal = PF_AllocPage(fileDesc, &curLeafPage, &curLeafBuf);
            if (errVal != PFE_OK) {
                free(parentItems);
                PF_CloseFile(fileDesc);
                AM_Errno = AME_PF;
                return AME_PF;
            }

            memset(curLeafBuf, 0, PF_PAGE_SIZE);
            curLhdr = (AM_LEAFHEADER *)curLeafBuf;
            curLhdr->pageType = 'l';
            curLhdr->nextLeafPage = AM_NULL_PAGE;
            curLhdr->recIdPtr = PF_PAGE_SIZE;
            curLhdr->keyPtr = AM_sl;
            curLhdr->freeListPtr = AM_NULL;
            curLhdr->numinfreeList = 0;
            curLhdr->attrLength = attrLength;
            curLhdr->numKeys = 0;
            curLhdr->maxKeys = maxKeys;

            if (firstLeafPage == -1) {
                firstLeafPage = curLeafPage;
            }

            if (prevLeafPage != -1) {
                AM_LEAFHEADER *prevLhdr = (AM_LEAFHEADER *)prevLeafBuf;
                prevLhdr->nextLeafPage = curLeafPage;
                PF_UnfixPage(fileDesc, prevLeafPage, TRUE);
                prevLeafPage = -1;
                prevLeafBuf = NULL;

                // Separator key for parent is the first key of this new leaf page
                memcpy(parentItems[numParentItems].key, entries[i].key, attrLength);
                parentItems[numParentItems].childPageNum = curLeafPage;
                numParentItems++;
            }

            isDuplicate = 0; // Fresh leaf page
        }

        // Insert entry into curLeafBuf
        if (isDuplicate) {
            curLhdr->recIdPtr -= recNodeSize;
            short recNodeOffset = curLhdr->recIdPtr;
            short headOffset;
            char *keyDir = curLeafBuf + AM_sl + (curLhdr->numKeys - 1) * recSize;
            memcpy((char *)&headOffset, keyDir + attrLength, AM_ss);
            memcpy(curLeafBuf + recNodeOffset, (char *)&entries[i].recId, AM_si);
            memcpy(curLeafBuf + recNodeOffset + AM_si, (char *)&headOffset, AM_ss);
            memcpy(keyDir + attrLength, (char *)&recNodeOffset, AM_ss);
        } else {
            short keyDirOffset = curLhdr->keyPtr;
            memcpy(curLeafBuf + keyDirOffset, entries[i].key, attrLength);
            curLhdr->keyPtr += recSize;

            curLhdr->recIdPtr -= recNodeSize;
            short recNodeOffset = curLhdr->recIdPtr;
            short nullNext = AM_NULL;
            memcpy(curLeafBuf + keyDirOffset + attrLength, (char *)&recNodeOffset, AM_ss);
            memcpy(curLeafBuf + recNodeOffset, (char *)&entries[i].recId, AM_si);
            memcpy(curLeafBuf + recNodeOffset + AM_si, (char *)&nullNext, AM_ss);
            curLhdr->numKeys++;
        }
    }

    // Unfix the last leaf page
    if (curLeafPage != -1) {
        PF_UnfixPage(fileDesc, curLeafPage, TRUE);
    }

    //Handle Single Leaf Case (Total entries fit in 1 leaf -> Root is leaf)
    if (numParentItems == 0) {
        errVal = PF_GetThisPage(fileDesc, 0, &rootBuf);
        if (errVal != PFE_OK) {
            free(parentItems);
            PF_CloseFile(fileDesc);
            AM_Errno = AME_PF;
            return AME_PF;
        }

        errVal = PF_GetThisPage(fileDesc, firstLeafPage, &curLeafBuf);
        if (errVal != PFE_OK) {
            PF_UnfixPage(fileDesc, 0, FALSE);
            free(parentItems);
            PF_CloseFile(fileDesc);
            AM_Errno = AME_PF;
            return AME_PF;
        }

        memcpy(rootBuf, curLeafBuf, PF_PAGE_SIZE);
        PF_UnfixPage(fileDesc, firstLeafPage, FALSE);
        PF_DisposePage(fileDesc, firstLeafPage);
        PF_UnfixPage(fileDesc, 0, TRUE);

        free(parentItems);
        AM_RootPageNum = 0;
        AM_LeftPageNum = 0;
        PF_CloseFile(fileDesc);
        return AME_OK;
    }

    // Higher Levels: Build Internal Nodes Bottom-Up
    int curFirstChild = firstLeafPage;
    int curNumItems = numParentItems;
    AM_ChildItem *curItems = parentItems;

    while (1) {
        if (curNumItems <= maxKeys) {
            // All items fit in ONE node -> This is the ROOT, written into Page 0!
            errVal = PF_GetThisPage(fileDesc, 0, &rootBuf);
            if (errVal != PFE_OK) {
                if (curItems != parentItems) free(curItems);
                free(parentItems);
                PF_CloseFile(fileDesc);
                AM_Errno = AME_PF;
                return AME_PF;
            }

            memset(rootBuf, 0, PF_PAGE_SIZE);
            AM_INTHEADER *ihdr = (AM_INTHEADER *)rootBuf;
            ihdr->pageType = 'i';
            ihdr->numKeys = curNumItems;
            ihdr->maxKeys = maxKeys;
            ihdr->attrLength = attrLength;

            int intRecSize = attrLength + AM_si;
            memcpy(rootBuf + AM_sint, (char *)&curFirstChild, AM_si);

            for (int j = 0; j < curNumItems; j++) {
                memcpy(rootBuf + AM_sint + AM_si + j * intRecSize,
                       curItems[j].key, attrLength);
                memcpy(rootBuf + AM_sint + AM_si + j * intRecSize + attrLength,
                       (char *)&curItems[j].childPageNum, AM_si);
            }

            PF_UnfixPage(fileDesc, 0, TRUE);
            break; // Tree root created!
        }

        // More items than 1 internal node capacity -> partition into multiple nodes
        int intCapacity = (maxKeys * fillFactor) / 100;
        if (intCapacity < 2) intCapacity = 2;
        if (intCapacity > maxKeys) intCapacity = maxKeys;

        int nextFirstChild = -1;
        AM_ChildItem *nextItems = (AM_ChildItem *)malloc(curNumItems * sizeof(AM_ChildItem));
        if (nextItems == NULL) {
            if (curItems != parentItems) free(curItems);
            free(parentItems);
            PF_CloseFile(fileDesc);
            AM_Errno = AME_INTERROR;
            return AME_INTERROR;
        }
        int nextNumItems = 0;

        int itemIdx = 0;
        while (itemIdx < curNumItems) {
            int keysThisNode = curNumItems - itemIdx;
            if (keysThisNode > intCapacity) {
                keysThisNode = intCapacity;
            }

            int intPageNum;
            char *intPageBuf;
            errVal = PF_AllocPage(fileDesc, &intPageNum, &intPageBuf);
            if (errVal != PFE_OK) {
                free(nextItems);
                if (curItems != parentItems) free(curItems);
                free(parentItems);
                PF_CloseFile(fileDesc);
                AM_Errno = AME_PF;
                return AME_PF;
            }

            memset(intPageBuf, 0, PF_PAGE_SIZE);
            AM_INTHEADER *ihdr = (AM_INTHEADER *)intPageBuf;
            ihdr->pageType = 'i';
            ihdr->numKeys = keysThisNode;
            ihdr->maxKeys = maxKeys;
            ihdr->attrLength = attrLength;

            int intRecSize = attrLength + AM_si;
            memcpy(intPageBuf + AM_sint, (char *)&curFirstChild, AM_si);

            for (int j = 0; j < keysThisNode; j++) {
                memcpy(intPageBuf + AM_sint + AM_si + j * intRecSize,
                       curItems[itemIdx + j].key, attrLength);
                memcpy(intPageBuf + AM_sint + AM_si + j * intRecSize + attrLength,
                       (char *)&curItems[itemIdx + j].childPageNum, AM_si);
            }
            PF_UnfixPage(fileDesc, intPageNum, TRUE);

            if (nextFirstChild == -1) {
                nextFirstChild = intPageNum;
            } else {
                memcpy(nextItems[nextNumItems].key, curItems[itemIdx - 1].key, attrLength);
                nextItems[nextNumItems].childPageNum = intPageNum;
                nextNumItems++;
            }

            itemIdx += keysThisNode;
            if (itemIdx < curNumItems) {
                curFirstChild = curItems[itemIdx].childPageNum;
                itemIdx++; // Skip separator key promoted to parent
            }
        }

        if (curItems != parentItems) {
            free(curItems);
        }
        curItems = nextItems;
        curNumItems = nextNumItems;
        curFirstChild = nextFirstChild;
    }

    if (curItems != parentItems) {
        free(curItems);
    }
    free(parentItems);

    AM_RootPageNum = 0;
    AM_LeftPageNum = firstLeafPage;

    PF_CloseFile(fileDesc);
    return AME_OK;
}
