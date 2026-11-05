/* pf.h: externs and error codes for Paged File Interface*/
#ifndef PF_H
#define PF_H

#ifndef TRUE
#define TRUE 1		
#endif
#ifndef FALSE
#define FALSE 0
#endif

/************** Error Codes *********************************/
#define PFE_OK		0	/* OK */
#define PFE_NOMEM	-1	/* no memory */
#define PFE_NOBUF	-2	/* no buffer space */
#define PFE_PAGEFIXED 	-3	/* page already fixed in buffer */
#define PFE_PAGENOTINBUF -4	/* page to be unfixed is not in the buffer */
#define PFE_UNIX	-5	/* unix error */
#define PFE_INCOMPLETEREAD -6	/* incomplete read of page from file */
#define PFE_INCOMPLETEWRITE -7	/* incomplete write of page to file */
#define PFE_HDRREAD	-8	/* incomplete read of header from file */
#define PFE_HDRWRITE	-9	/* incomplte write of header to file */
#define PFE_INVALIDPAGE -10	/* invalid page number */
#define PFE_FILEOPEN	-11	/* file already open */
#define	PFE_FTABFULL	-12	/* file table is full */
#define PFE_FD		-13	/* invalid file descriptor */
#define PFE_EOF		-14	/* end of file */
#define PFE_PAGEFREE	-15	/* page already free */
#define PFE_PAGEUNFIXED	-16	/* page already unfixed */
#define PFE_BUFFERSIZE -20 // Invalid page buffer size

/* Internal error: please report to the TA */
#define PFE_PAGEINBUF	-17	/* new page to be allocated already in buffer */
#define PFE_HASHNOTFOUND -18	/* hash table entry not found */
#define PFE_HASHPAGEEXIST -19	/* page already exist in hash table */


/* page size */
#define PF_PAGE_SIZE	4096

// Page replacement algorithm Policy
#define PF_STRAT_LRU 0
#define PF_STRAT_MRU 1

/* externs from the PF layer */
extern int PFerrno;		/* error number of last error */
extern void PF_Init();
extern void PF_PrintError();

// PF Statistics
typedef struct PFstats{
	long logical_reads;
	long logical_writes;
	long physical_reads;
	long physical_writes;
	long page_hits;
	long page_misses;
	long pages_accessed;
}PFstats;

// Page replacement algorithm policy methods
extern int PF_defaultStrategy;
void PF_LoadConfig(const char *path);
int  PF_OpenFileWithStrategy(char *fname, int strategy);
int  PF_MarkDirty(int fd, int pagenum);
int  PF_SetBufferSize(int size);
int  PF_GetNumPages(int fd);
void PF_GetStats(PFstats *stats);
void PF_PrintStats(void);
void PF_ResetStats(void);

#endif