# PF layer

## Introduction

The Paged file implementation is divided into 3 parts: The external interface,
the buffer manager, and the hash table routines.
1. The external interface, found in the file pf.c, keeps track of the opened file table, and communicates with the buffer manager to read/write pages of the file.
2. The buffer manager, in the file buf.c, uses the hash table entries to store and retrieve memory buffer addresses given file descriptors and page 
numbers.
3. The hash table functions can be found in the file hash.c

### External Interface

The file header contains the following information:

typedef struct PFhdr_str {
	int	firstfree;	/* first free page in the linked list of
				free pages, or PF_PAGE_LIST_END */
	int	numpages;	/* # of pages in the file */
} PFhdr_str;

Each page on the disk contains the following information:

typedef struct PFfpage {
	int nextfree;	/* page number of next free page in the linked
			list of free pages, or PF_PAGE_LIST_END if
			end of list, or PF_PAGE_USED if this page is not free */
	char pagebuf[PF_PAGE_SIZE];	/* actual page data visible to
					the user */
} PFfpage;


This implementation uses an array, called an open file table, to keep track of the files that have been opened with PFopen().
Each element of the array contains the following information:

typedef struct PFftab_ele {
	char *fname;	/* file name, or NULL if entry not used */
	int unixfd;	/* unix file descriptor*/
	PFhdr_str hdr;	/* file header */
	short hdrchanged; /* TRUE if file header has changed */
} PFftab_ele;

Whenever a file is opened, an entry in this table is allocated, and the information in the table is initialized. At this level no actual I/O is performed except reading/writing the file header. The buffer manager decides when to read/write the file pages.


### Buffer Manager

A doubly linked list of the buffer pages plus a singly linked list of free pages is maintained by the buffer manager. When the caller tries to get a page using PFbufGet(), and the page is already in the buffer, the buffer manager will return that page immediately. If the page is not in the buffer, and there is a page in the free list, the page data is read into the free buffer page, and the page is returned to the caller. If there are no pages in the free list, but the number of buffer pages in use is less than PF_MAX_BUFS, then a new page is allocated using malloc(). When all of the above fails, a page is chosen as a victim and written to the disk. The desired page is then read into now free page, and the page is returned to the user.

The buffer manager currently uses the global LRU algorithm. When searching for a victim to page out to disk, it searches from the back of the list of buffer pages. Whenever a page is used, it is moved to the head of the list.


### Hash Table

The hash table is used by the buffer manager in order to efficiently find out the buffer address for a given page of a given file descriptor. The data strucutre for the hash table is quite simple: an array of pointer to the linked hashed entries.