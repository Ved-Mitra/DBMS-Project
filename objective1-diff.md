commit ac9b4750f0cd6440f7258451a4713334d5571586
Author: Ved Mitra Verma <vedmitraverma24@gmail.com>
Date:   Tue Nov 3 08:24:45 2026 +0530

    objective-1: configurable buffer, mark dirty page, selectable strategy LRU/MRU, testing

diff --git a/toydb/pflayer/Makefile b/toydb/pflayer/Makefile
index 2249d1b..2084495 100644
--- a/toydb/pflayer/Makefile
+++ b/toydb/pflayer/Makefile
@@ -6,7 +6,7 @@ HDR = pftypes.h pf.h
 pflayer.o: $(OBJ)
 	ld -r -o pflayer.o $(OBJ)
 
-tests: testhash testpf
+tests: testhash testpf testbuffer
 
 testpf: testpf.o pflayer.o
 	cc -o testpf testpf.o pflayer.o
@@ -14,12 +14,17 @@ testpf: testpf.o pflayer.o
 testhash: testhash.o pflayer.o
 	cc -o testhash testhash.o pflayer.o
 
+testbuffer: testbuffer.o pflayer.o
+	cc -o testbuffer testbuffer.o pflayer.o
+
 $(OBJ): $(HDR)
 
 testhash.o: $(HDR)
 
 testpf.o: $(HDR)
 
+testbuffer.o: $(HDR)
+
 lint: 
 	lint $(SRC)
 
diff --git a/toydb/pflayer/buf.c b/toydb/pflayer/buf.c
index 7cef1b3..8892851 100644
--- a/toydb/pflayer/buf.c
+++ b/toydb/pflayer/buf.c
@@ -9,7 +9,10 @@ static int PFnumbpage = 0;	/* # of buffer pages in memory */
 static PFbpage *PFfirstbpage= NULL;	/* ptr to first buffer page, or NULL */
 static PFbpage *PFlastbpage = NULL;	/* ptr to last buffer page, or NULL */
 static PFbpage *PFfreebpage= NULL;	/* list of free buffer pages */
+static PFstats PFStatistics={0}; // Statistics struct variable for Physical and Logical I/O
+int PF_bufSize=PF_MAX_BUFS;
 
+extern int PF_GetStrategy(); // function in pf.c to get strategy for that fd
 extern char *malloc();
 
 static void PFbufInsertFree(bpage)
@@ -90,10 +93,49 @@ GLOBAL VARIABLES MODIFIED:
 
 }
 
+int PFbufMarkDirty(fd,pagenum)
+int fd; // file descriptor
+int pagenum; // page number
+/*
+SPECIFICATIONS:
+	Marks a buffer page as dirty
+AUTHOR:
+	Ved
+RETURN VALUE:
+	integer
+GLOBAL VERIABLES MODIFIED:
+	PFbpage
+*/
+{
+	PFbpage *bpage;
+	/* Find page in hash table */
+	if ((bpage = PFhashFind(fd, pagenum)) == NULL) {
+		PFerrno = PFE_PAGENOTINBUF;
+		return(PFerrno);
+	}
+
+	/* Page must be pinned/fixed in buffer to be safely
+	updated */
+	if (!bpage->fixed) {
+		PFerrno = PFE_PAGEUNFIXED;
+		return(PFerrno);
+	}
+
+	/* Mark dirty */
+	bpage->dirty = TRUE;
+
+	/* Increment logical write statistics counter for
+	Objective 1 */
+	PFStatistics.logical_writes++;
 
-static PFbufInternalAlloc(bpage,writefcn)
+	return(PFE_OK);
+}
+
+
+static PFbufInternalAlloc(bpage,writefcn,strategy)
 PFbpage **bpage;	/* pointer to pointer to buffer bpage to be allocated*/
 int (*writefcn)();
+int strategy; // strategy LRU or MRU
 /****************************************************************************
 SPECIFICATIONS:
 	Allocate a buffer page and set *bpage to point to it. *bpage
@@ -107,7 +149,7 @@ ALGORITHM:
 	If free list is empty, and there are less than PF_MAX_BUFS 
 	number of pages allocated, then malloc() one.
 	Otherwise, choose a victim to write out, and then use that
-	page as the page to be used.
+	page as the page to be used. Victim is chosen based on selected strategy.
 	If a victim cannot be chosen (because all the pages are fixed),
 	then return error.
 
@@ -126,60 +168,56 @@ GLOBAL VARIABLES MODIFIED:
 PFbpage *tbpage;	/* temporary pointer to buffer page */
 int error;		/* error value returned*/
 
-	/* Set *bpage to the buffer page to be returned */
-	if (PFfreebpage != NULL){
-		/* Free list not empty, use the one from the free list. */
+	if (PFfreebpage != NULL) {
 		*bpage = PFfreebpage;
 		PFfreebpage = (*bpage)->nextpage;
 	}
-	else if (PFnumbpage < PF_MAX_BUFS){
-		/* We have not reached max buffer limit, so
-		malloc() a new one */
-		if ((*bpage=(PFbpage *)malloc(sizeof(PFbpage)))==NULL){
-			/* no mem */
+	else if (PFnumbpage < PF_bufSize) {
+		if ((*bpage = (PFbpage *)malloc(sizeof(PFbpage))) ==NULL){
 			*bpage = NULL;
 			PFerrno = PFE_NOMEM;
 			return(PFerrno);
 		}
-		/* increment # of pages allocated */
 		PFnumbpage++;
 	}
 	else {
-		/* we have reached max buffer limit */
-		/* choose a victim from the buffer*/
-
-		*bpage = NULL;		/* set initial return value */
-
-		for (tbpage=PFlastbpage;tbpage!=NULL;tbpage=tbpage->prevpage){
-			if (!tbpage->fixed)
-				/* found a page that can be swapped out */
-				break;
+		/* Buffer full: choose victim based on strategy */
+		*bpage = NULL;
+		if (strategy == PF_STRAT_MRU) {
+			/* MRU: Search from HEAD forward for first unfixed page */
+			for (tbpage = PFfirstbpage; tbpage != NULL; tbpage = tbpage->nextpage) {
+				if (!tbpage->fixed) break;
+			}
+		} else {
+			/* LRU: Search from TAIL backward for first	unfixed page */
+			for (tbpage = PFlastbpage; tbpage != NULL; tbpage= tbpage->prevpage) {
+				if (!tbpage->fixed) break;
+			}
 		}
 
-		if (tbpage == NULL){
-			/* couldn't find a free page */
+		if (tbpage == NULL) {
 			PFerrno = PFE_NOBUF;
 			return(PFerrno);
 		}
 
-		/* write out the dirty page */
-		if (tbpage->dirty&&((error=(*writefcn)(tbpage->fd,
-				tbpage->page,&tbpage->fpage))!= PFE_OK))
-			return(error);
+		/* Write out dirty page */
+		if (tbpage->dirty) {
+			PFStatistics.physical_writes++;
+			if ((error = (*writefcn)(tbpage->fd, tbpage->page,&tbpage->fpage)) != PFE_OK)
+				return(error);
+		}
 		tbpage->dirty = FALSE;
 
-		/* unlink from hash table */
-		if ((error=PFhashDelete(tbpage->fd,tbpage->page))!= PFE_OK)
+		/* Unlink from hash table */
+		if ((error = PFhashDelete(tbpage->fd, tbpage->page))!= PFE_OK)
 			return(error);
-		
-		/* unlink from buffer list */
-		PFbufUnlink(tbpage);
 
+		/* Unlink from buffer list */
+		PFbufUnlink(tbpage);
 		*bpage = tbpage;
-
 	}
 
-	/* Link the page as the head of the used list */
+	/* Link newly used page at the head */
 	PFbufLinkHead(*bpage);
 	return(PFE_OK);
 }
@@ -222,17 +260,19 @@ GLOBAL VARIABLES MODIFIED:
 {
 PFbpage *bpage;	/* pointer to buffer */
 int error;
+int strategy=PF_GetStrategy(fd);
+	PFStatistics.logical_reads++; // increase logical reads
+	PFStatistics.pages_accessed++; // increase pages accessed
 
 	if ((bpage=PFhashFind(fd,pagenum)) == NULL){
 		/* page not in buffer. */
-		
+		PFStatistics.page_misses++; //increase page miss
 		/* allocate an empty page */
-		if ((error=PFbufInternalAlloc(&bpage,writefcn))!= PFE_OK){
+		if ((error=PFbufInternalAlloc(&bpage,writefcn,strategy))!= PFE_OK){
 			/* error */
 			*fpage = NULL;
 			return(error);
 		}
-		
 		/* read the page */
 		if ((error=(*readfcn)(fd,pagenum,&bpage->fpage))!= PFE_OK){
 			/* error reading the page. put buffer back into 
@@ -242,6 +282,7 @@ int error;
 			*fpage = NULL;
 			return(error);
 		}
+		PFStatistics.physical_reads++; //increase Physical read count
 
 		/* insert new page into hash table */
 		if ((error=PFhashInsert(fd,pagenum,bpage))!=PFE_OK){
@@ -257,12 +298,16 @@ int error;
 		bpage->page = pagenum;
 		bpage->dirty = FALSE;
 	}
-	else if (bpage->fixed){
-		/* page already in memory, and is fixed, so we can't
-		get it again. */
-		*fpage = &bpage->fpage;
-		PFerrno = PFE_PAGEFIXED;
-		return(PFerrno);
+	else{
+		PFStatistics.page_hits++; // page hit
+
+		if (bpage->fixed){
+			/* page already in memory, and is fixed, so we can't
+			get it again. */
+			*fpage = &bpage->fpage;
+			PFerrno = PFE_PAGEFIXED;
+			return(PFerrno);
+		}
 	}
 
 	/* Fix the page in the buffer then return*/
@@ -303,9 +348,13 @@ PFbpage *bpage;
 		return(PFerrno);
 	}
 
-	if (dirty)
+	if (dirty){
 		/* mark this page dirty */
+		if(!bpage->dirty){
+			PFStatistics.logical_writes++;
+		}
 		bpage->dirty = TRUE;
+	}
 	
 	/* unfix the page */
 	bpage->fixed = FALSE;
@@ -339,16 +388,17 @@ RETURN VALUE:
 {
 PFbpage *bpage;
 int error;
+int strategy=PF_GetStrategy(fd);
 
 	*fpage = NULL;	/* initial value of fpage */
-
+	PFStatistics.pages_accessed++;
 	if ((bpage=PFhashFind(fd,pagenum))!= NULL){
 		/* page already in buffer*/
 		PFerrno = PFE_PAGEINBUF;
 		return(PFerrno);
 	}
 
-	if ((error=PFbufInternalAlloc(&bpage,writefcn))!= PFE_OK)
+	if ((error=PFbufInternalAlloc(&bpage,writefcn,strategy))!= PFE_OK)
 		/* can't get any buffer */
 		return(error);
 	
@@ -405,12 +455,14 @@ int error;		/* error code */
 				return(PFerrno);
 			}
 
-			/* write out dirty page */
-			if (bpage->dirty&&((error=(*writefcn)(fd,bpage->page,
-					&bpage->fpage))!= PFE_OK))
-				/* error writing file */
-				return(error);
-			bpage->dirty = FALSE;
+			// write out dirty page and increase counter
+			if(bpage->dirty){
+				PFStatistics.physical_writes++;
+				if((error=(*writefcn)(fd,bpage->page,&bpage->fpage))!=PFE_OK){
+					return (error);
+				}
+				bpage->dirty=FALSE;
+			}
 
 			/* get rid of it from the hash table */
 			if ((error=PFhashDelete(fd,bpage->page))!= PFE_OK){
@@ -494,3 +546,40 @@ PFbpage *bpage;
 				(int)bpage->dirty,(int)&bpage->fpage);
 	}
 }
+
+
+PFstats PFbufGetStats()
+/*
+SPECIFICATIONS:
+	PF Statistics getter functions
+AUTHOR:
+	Ved
+RETURN VALUE:
+	none
+GLOBAL VARIABLES MODIFIED:
+	PFStatitics
+*/
+{
+	return PFStatistics;
+}
+
+void PFbufResetStats()
+/*
+SPECIFICATIONS:
+	PF Statistics reset functions
+AUTHOR:
+	Ved
+RETURN VALUE:
+	none
+GLOBAL VARIABLES MODIFIED:
+	PFStatitics
+*/
+{
+	PFStatistics.logical_reads=0;
+	PFStatistics.logical_writes=0;
+	PFStatistics.physical_reads=0;
+	PFStatistics.physical_writes=0;
+	PFStatistics.page_hits=0;
+	PFStatistics.page_misses=0;
+	PFStatistics.pages_accessed=0;
+}
\ No newline at end of file
diff --git a/toydb/pflayer/pf.c b/toydb/pflayer/pf.c
index ca37d3b..3cec810 100644
--- a/toydb/pflayer/pf.c
+++ b/toydb/pflayer/pf.c
@@ -3,6 +3,7 @@
 #include <sys/types.h>
 #include <fcntl.h>
 #include <sys/file.h>
+#include <string.h>
 #include "pf.h"
 #include "pftypes.h"
 
@@ -14,6 +15,7 @@
 int PFerrno = PFE_OK;	/* last error message */
 
 static PFftab_ele PFftab[PF_FTAB_SIZE]; /* table of opened files */
+PFstats PFStatistics;
 
 /* true if file descriptor fd is invaild */
 #define PFinvalidFd(fd) ((fd) < 0 || (fd) >= PF_FTAB_SIZE \
@@ -67,6 +69,24 @@ int i;
 	return(-1);
 }
 
+int PF_GetStrategy(fd)
+int fd; // file descriptor
+/*
+SPECIFICATION:
+	Returns the strategy for respective file dscriptor
+AUTHRO:
+	Ved
+RETURN VALUE:
+	PF_STRAT_MRU if strategy for that fd is MRU 
+	otherwise LRU
+*/
+{
+	if(PFinvalidFd(fd)){
+		return PF_STRAT_LRU;
+	}
+	return PFftab[fd].strategy;
+}
+
 static PFftabFindFree()
 /****************************************************************************
 SPECIFICATIONS:
@@ -334,6 +354,73 @@ int fd; /* file descriptor */
 		return(PFerrno);
 	}
 
+	PFftab[fd].strategy=PF_STRAT_LRU;
+	return(fd);
+}
+
+PF_OpenFileWithStrategy(fname,strategy)
+char *fname;		/* name of the file to open */
+int strategy; //strategy to open file with
+/****************************************************************************
+SPECIFICATIONS:
+	Open the paged file whose name is fname with startegy (LRU/MRU).  It is possible to open
+	a file more than once. Warning: Openinging a file more than once for 
+	write operations is not prevented. The possible consequence is
+	the corruption of the file structure, which will crash
+	the Paged File functions. On the other hand, opening a file
+	more than once for reading is OK.
+
+AUTHOR: Ved
+
+RETURN VALUE:
+	The file descriptor, which is >= 0, if no error.
+	PF error codes otherwise.
+
+IMPLEMENTATION NOTES:
+	A file opened more than once will have different file descriptors
+	returned. Separate buffers are used.
+*****************************************************************************/
+{
+int count;	/* # of bytes in read */
+int fd; /* file descriptor */
+
+	/* find a free entry in the file table */
+	if ((fd=PFftabFindFree())< 0){
+		/* file table full */
+		PFerrno = PFE_FTABFULL;
+		return(PFerrno);
+	}
+
+	/* open the file */
+	if ((PFftab[fd].unixfd = open(fname,O_RDWR))< 0){
+		/* can't open the file */
+		PFerrno = PFE_UNIX;
+		return(PFerrno);
+	}
+
+	/* Read the file header */
+	if ((count=read(PFftab[fd].unixfd,(char *)&PFftab[fd].hdr,PF_HDR_SIZE))
+				!= PF_HDR_SIZE){
+		if (count < 0)
+			/* unix error */
+			PFerrno = PFE_UNIX;
+		else	/* not enough bytes in file */
+			PFerrno = PFE_HDRREAD;
+		close(PFftab[fd].unixfd);
+		return(PFerrno);
+	}
+	/* set file header to be not changed */
+	PFftab[fd].hdrchanged = FALSE;
+
+	/* save the file name */
+	if ((PFftab[fd].fname = savestr(fname)) == NULL){
+		/* no memory */
+		close(PFftab[fd].unixfd);
+		PFerrno = PFE_NOMEM;
+		return(PFerrno);
+	}
+
+	PFftab[fd].strategy=strategy;
 	return(fd);
 }
 
@@ -700,6 +787,103 @@ RETURN VALUE:
 	return(PFbufUnfix(fd,pagenum,dirty));
 }
 
+int PF_MarkDirty(fd, pagenum)
+int fd; //file descriptor
+int pagenum; //page number
+/*
+SPECIFICATIONS:
+	this function marks a pagen dirty
+AUTHOR:	
+	Ved
+RETURN VALUE:
+	integer
+*/
+{
+	if(PFinvalidFd(fd)){
+		PFerrno=PFE_FD;
+		return (PFerrno);
+	}
+	if(PFinvalidPagenum(fd,pagenum)){
+		PFerrno=PFE_INVALIDPAGE;
+		return PFerrno;
+	}
+	return PFbufMarkDirty(fd,pagenum);
+}
+
+int PF_SetBufferSize(size)
+int size; //buffer size to set
+/*
+SPECIFICATIONS:
+	Sets the buffer size
+AUTHOR:
+	Ved
+RETURN VALUE:
+	integer
+*/
+{
+	if(size<=0){
+		PFerrno=PFE_BUFFERSIZE;
+		return PFerrno;
+	}
+	PF_bufSize=size;
+	return PFE_OK;
+}
+
+void PF_GetStats(stats)
+PFstats *stats; // statistics variable
+/*
+SPECIFICATIONS:
+	Gets the statististics from buf.c
+AUTHOR:
+	Ved
+RETURN VALUE:
+	none
+GLOBAL VARIABLES MODIFIED:
+	PFStatitics
+*/
+{
+	PFStatistics=PFbufGetStats();
+	if(stats!=NULL){
+		*stats=PFStatistics;
+	}
+}
+
+void PF_PrintStats()
+/*
+SPECIFICATIONS:
+	Prints PF statistics
+AUTHOR:
+	Ved
+RETURN VALUE:
+	none
+*/
+{
+	PF_GetStats(&PFStatistics);
+	fprintf(stdout,"Logical reads: \t%ld\n",PFStatistics.logical_reads);
+	fprintf(stdout,"Logical writes: \t%ld\n",PFStatistics.logical_writes);
+	fprintf(stdout,"Physical reads: \t%ld\n",PFStatistics.physical_reads);
+	fprintf(stdout,"Physical writes: \t%ld\n",PFStatistics.physical_writes);
+	fprintf(stdout,"Page Hits: \t%ld\n",PFStatistics.page_hits);
+	fprintf(stdout,"Page Miss: \t%ld\n",PFStatistics.page_misses);
+	fprintf(stdout,"Page Accessed: \t%ld\n",PFStatistics.pages_accessed);
+}
+
+void PF_ResetStats()
+/*
+SPECIFICATIONS:
+	Resets all PF Statistics to zero
+AUTHOR:
+	Ved
+RETURN VALUE:
+	none
+GLOBAL VARIABLES MODIFIED:
+	PFStatistics
+*/
+{
+	memset(&PFStatistics, 0, sizeof(PFstats));
+	PFbufResetStats();
+}
+
 /* error messages */
 static char *PFerrormsg[]={
 "No error",
@@ -721,7 +905,8 @@ static char *PFerrormsg[]={
 "page already unfixed",
 "new page to be allocated already in buffer",
 "hash table entry not found",
-"page already in hash table"
+"page already in hash table",
+"invalid buffer size"
 };
 
 void PF_PrintError(s)
diff --git a/toydb/pflayer/pf.h b/toydb/pflayer/pf.h
index b68bf3b..304d956 100644
--- a/toydb/pflayer/pf.h
+++ b/toydb/pflayer/pf.h
@@ -24,6 +24,7 @@
 #define PFE_EOF		-14	/* end of file */
 #define PFE_PAGEFREE	-15	/* page already free */
 #define PFE_PAGEUNFIXED	-16	/* page already unfixed */
+#define PFE_BUFFERSIZE -20 // Invalid page buffer size
 
 /* Internal error: please report to the TA */
 #define PFE_PAGEINBUF	-17	/* new page to be allocated already in buffer */
@@ -34,7 +35,30 @@
 /* page size */
 #define PF_PAGE_SIZE	4096
 
+// Page replacement algorithm Policy
+#define PF_STRAT_LRU 0
+#define PF_STRAT_MRU 1
+
 /* externs from the PF layer */
 extern int PFerrno;		/* error number of last error */
 extern void PF_Init();
 extern void PF_PrintError();
+
+// PF Statistics
+typedef struct PFstats{
+	long logical_reads;
+	long logical_writes;
+	long physical_reads;
+	long physical_writes;
+	long page_hits;
+	long page_misses;
+	long pages_accessed;
+}PFstats;
+
+// Page replacement algorithm policy methods
+int  PF_OpenFileWithStrategy(char *fname, int strategy);
+int  PF_MarkDirty(int fd, int pagenum);
+int PF_SetBufferSize(int size);
+void PF_GetStats(PFstats *stats);
+void PF_PrintStats(void);
+void PF_ResetStats(void);
\ No newline at end of file
diff --git a/toydb/pflayer/pftypes.h b/toydb/pflayer/pftypes.h
index 9935a80..b515dce 100644
--- a/toydb/pflayer/pftypes.h
+++ b/toydb/pflayer/pftypes.h
@@ -1,5 +1,10 @@
 /* pftypes.h: declarations for Paged File interface */
 
+// MRU / LRU selection startegy
+#define PF_STRAT_LRU 0
+#define PF_STRAT_MRU 1
+
+
 /**************************** File Page Decls *********************/
 /* Each file contains a header, which is a integer pointing
 to the first free page, or -1 if no more free pages in the file.
@@ -31,10 +36,12 @@ typedef struct PFftab_ele {
 	int unixfd;	/* unix file descriptor*/
 	PFhdr_str hdr;	/* file header */
 	short hdrchanged; /* TRUE if file header has changed */
+	int strategy;
 } PFftab_ele;
 
 /************************** Buffer Page Decls *********************/
 #define PF_MAX_BUFS	20	/* max # of buffers */
+extern int PF_bufSize;
 
 /* buffer page decl */
 typedef struct PFbpage {
@@ -76,5 +83,8 @@ extern PFhashPrint();
 /****************** Interface functions from Buffer Manager *************/
 extern PFbufGet();
 extern PFbufUnfix();
-extern PFbufalloc();
+extern PFbufAlloc();
 extern PFbufReleaseFile();
+extern PFbufMarkDirty();
+extern PFstats PFbufGetStats();
+extern void PFbufResetStats();
\ No newline at end of file
