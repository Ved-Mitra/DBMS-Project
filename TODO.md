# ToyDB Assignment - Master TODO & Implementation Plan

This document outlines the detailed roadmap, files to modify, files to add, and task checklists for completing all objectives in [Assignment.pdf](Assignment.pdf).

---

## Table of Contents
1. [Assignment Overview](#assignment-overview)
2. [Objective 1: Buffer Management in the PF Layer](#objective-1-buffer-management-in-the-pf-layer)
3. [Objective 2: Slotted-Page Structure & Student Data Management](#objective-2-slotted-page-structure--student-data-management)
4. [Objective 3: B+ Tree Indexing & Bulk-Loading Evaluation](#objective-3-b-tree-indexing--bulk-loading-evaluation)
5. [System, Configuration & Submission Deliverables](#system-configuration--submission-deliverables)
6. [Summary Checklist Table](#summary-checklist-table)

---

## Assignment Overview

The assignment requires extending and evaluating **toyDB**, a simplified DBMS consisting of:
- **Paged File (PF) Layer**: Manages fixed-size 4096-byte pages and abstracts low-level file I/O.
- **Access Method (AM) Layer**: Implements B+ tree index structures on top of the PF layer.
- **Datasets**: Academic records in `data/`, specifically `data/student.txt` (semicolon-separated variable-length records).

---

## Objective 1: Buffer Management in the PF Layer

### Requirements
1. **Replacement Strategies**: Support both **LRU** (Least Recently Used) and **MRU** (Most Recently Used, ideal for sequential scans). The strategy must be **selectable when opening a file**.
2. **Dirty Page Tracking**: Maintain a dirty flag per page, with an **explicit API call** provided to mark a page as updated/dirty.
3. **Configurable Buffer Size**: Buffer pool size must be configurable as a parameter (and read from `config.ini`).
4. **I/O Statistics Tracking**: Collect and report statistics including:
   - Number of pages accessed (read/write).
   - Logical I/O counts vs. Physical I/O counts.
   - Cache hit / miss ratios.
   - Across different mixtures of read and write queries (e.g. 100/0, 80/20, 60/40, 50/50, 40/60, 20/80, 0/100).
5. **Visualization**: Plot graphs where X-axis = Read/Write mixture (%) and Y-axis = I/O counts and hit/miss statistics.

### Files to Modify
- **`toydb/pflayer/pftypes.h`**:
  - Add strategy defines:
    ```c
    #define PF_STRAT_LRU 0
    #define PF_STRAT_MRU 1
    ```
  - Extend `PFftab_ele` (open file table entry) with `int strategy;`.
  - Replace hardcoded `#define PF_MAX_BUFS 20` with `extern int PF_bufSize;` (configurable pool size).
  - Add `PFstats` structure definition:
    ```c
    typedef struct PFstats {
        long logical_reads;
        long logical_writes;
        long physical_reads;
        long physical_writes;
        long page_hits;
        long page_misses;
        long pages_accessed;
    } PFstats;
    ```
- **`toydb/pflayer/pf.h`**:
  - Expose `PF_STRAT_LRU` and `PF_STRAT_MRU`.
  - Declare functions:
    ```c
    int  PF_OpenFileWithStrategy(char *fname, int strategy);
    int  PF_MarkDirty(int fd, int pagenum);
    void PF_SetBufferSize(int size);
    void PF_GetStats(PFstats *stats);
    void PF_PrintStats(void);
    void PF_ResetStats(void);
    ```
- **`toydb/pflayer/buf.c`**:
  - Replace hardcoded `PF_MAX_BUFS` checks with the configurable `PF_bufSize`.
  - In `PFbufInternalAlloc`, implement **MRU** victim selection (scan from head `PFfirstbpage` forward) alongside **LRU** (scan from tail `PFlastbpage` backward).
  - Implement `PFbufMarkDirty(int fd, int pagenum)` to search the hash table and mark `bpage->dirty = TRUE`.
  - Instrument `PFbufGet`, `PFbufUnfix`, and page evictions to record logical reads/writes and cache hits/misses.
- **`toydb/pflayer/pf.c`**:
  - Update `PF_OpenFile` / implement `PF_OpenFileWithStrategy` to record the strategy in `PFftab[fd].strategy`.
  - Implement `PF_MarkDirty(int fd, int pagenum)` to validate `fd`/`pagenum` and delegate to `PFbufMarkDirty`.
  - Implement `PF_SetBufferSize`, `PF_GetStats`, `PF_PrintStats`, and `PF_ResetStats`.
  - Instrument `PFreadfcn` and `PFwritefcn` to track physical disk reads and writes.
- **`toydb/pflayer/Makefile`**:
  - Ensure 64-bit compilation compatibility and add rules for new test executables.

### Files to Add
- **`toydb/pflayer/test_buffer.c`**: Unit test verifying buffer size configuration, LRU vs. MRU eviction correctness, and `PF_MarkDirty` persistence.
- **`experiments/benchmark_buffer.c`**: Benchmark running random and sequential workloads across different read/write query mixtures, outputting CSV/JSON statistics.
- **`experiments/plot_buffer.py`**: Python script using `matplotlib` to parse benchmark results and plot graphs (X-axis = Read/Write mixture, Y-axis = Logical/Physical I/O and Hit/Miss counts).

### Task Checklist
- [ ] Add strategy defines and `PFstats` struct to `pftypes.h` and `pf.h`.
- [ ] Implement configurable buffer pool size in `buf.c` and `pf.c`.
- [ ] Implement LRU and MRU victim selection in `buf.c`.
- [ ] Implement `PF_OpenFileWithStrategy` in `pf.c` and store strategy in file table.
- [ ] Implement `PF_MarkDirty` in `pf.c` and `PFbufMarkDirty` in `buf.c`.
- [ ] Instrument logical I/O and physical I/O counters in `buf.c` and `pf.c`.
- [ ] Add `test_buffer.c` to test LRU/MRU, buffer sizing, and dirty writes.
- [ ] Build `benchmark_buffer.c` to evaluate read/write mixtures.
- [ ] Write `plot_buffer.py` to generate evaluation graphs.

---

## Objective 2: Slotted-Page Structure & Student Data Management

### Requirements
1. **Slotted-Page Implementation**: Build a variable-length record manager on top of the PF layer using a slotted-page architecture.
2. **Operations Supported**:
   - Record insertion (`Slotted_InsertRecord`).
   - Record deletion (`Slotted_DeleteRecord`).
   - Sequential scanning (`Slotted_OpenScan`, `Slotted_GetNextRecord`, `Slotted_CloseScan`).
3. **Student Data Management**: Load, store, and manipulate records from `data/student.txt`.
4. **Space Utilization Evaluation**:
   - Measure actual data bytes vs. total allocated page bytes (`utilization %`).
   - Compare with **static (fixed-length) record management** across different maximum record lengths (e.g. 100, 150, 200, 250, 500 bytes).
5. **Comparison Table**: Present space utilization, internal fragmentation, and page count results in a formatted table.

### Slotted Page Architecture
```
+---------------------------------------------------------------+
| Page Header: numSlots, freeSpaceOffset, totalFreeBytes        |
+---------------------------------------------------------------+
| Slot Directory (grows forward from header):                   |
| Slot 0: [offset, length]                                      |
| Slot 1: [offset, length]                                      |
| ...                                                           |
|                 ====== FREE SPACE ======                      |
| ...                                                           |
| Record 1 data                                                 |
| Record 0 data (records grow backward from page end)           |
+---------------------------------------------------------------+
```

### Files to Modify
- **`toydb/amlayer/testam.h`** *(optional)*: Ensure `recId` representation (`RID: (pageNum, slotNum)`) can be stored as an integer (`(pageNum << 16) | (slotNum & 0xFFFF)`) for seamless integration with B+ tree indexing in Objective 3.

### Files to Add
- **`toydb/slotted/slotted.h`**:
  - Structures: `Slot`, `SlottedPageHeader`, `RID`, and `SlottedScanDesc`.
  - API declarations:
    ```c
    int  Slotted_CreateFile(char *fname);
    int  Slotted_OpenFile(char *fname);
    int  Slotted_CloseFile(int fd);
    int  Slotted_InsertRecord(int fd, char *record, int recLen, RID *rid);
    int  Slotted_DeleteRecord(int fd, RID rid);
    int  Slotted_GetRecord(int fd, RID rid, char *buf, int *recLen);
    int  Slotted_OpenScan(int fd, SlottedScanDesc *scan);
    int  Slotted_GetNextRecord(SlottedScanDesc *scan, RID *rid, char *buf, int *recLen);
    int  Slotted_CloseScan(SlottedScanDesc *scan);
    void Slotted_GetSpaceStats(int fd, long *usedBytes, long *totalPageBytes, double *utilization);
    ```
- **`toydb/slotted/slotted.c`**:
  - Implements slotted-page operations, page initialization, slot allocation/reuse, space compaction after deletions, and sequential scanning across pages.
- **`toydb/slotted/static_record.h` & `toydb/slotted/static_record.c`**:
  - Implements static (fixed-length) record storage on top of PF layer using fixed `MAX_RECORD_LEN` slots per page for baseline comparison.
- **`toydb/slotted/load_student.c`**:
  - Reads `data/student.txt`, parses semicolon-separated fields, and populates both slotted-page and static-record files.
- **`toydb/slotted/test_slotted.c`**:
  - Unit tests verifying insertion, deletion, slot reuse, and full file scan on student data.
- **`experiments/evaluate_space.c`**:
  - Benchmark comparing slotted-page vs. static record management across various maximum record lengths, generating a comparative table of storage metrics.

### Task Checklist
- [ ] Define `Slot`, `SlottedPageHeader`, and `RID` in `toydb/slotted/slotted.h`.
- [ ] Implement page formatting and record insertion in `toydb/slotted/slotted.c`.
- [ ] Implement record deletion and space defragmentation/compaction in `toydb/slotted/slotted.c`.
- [ ] Implement sequential scan in `toydb/slotted/slotted.c`.
- [ ] Implement fixed-length record manager in `toydb/slotted/static_record.c`.
- [ ] Write student data parser in `toydb/slotted/load_student.c`.
- [ ] Write unit tests in `toydb/slotted/test_slotted.c`.
- [ ] Implement `evaluate_space.c` to generate the comparison table.

---

## Objective 3: B+ Tree Indexing & Bulk-Loading Evaluation

### Requirements
1. **Student Indexing**: Construct a B+ tree index on `student.txt` using the `roll-no` field as the key.
2. **Evaluate Standard Indexing Approaches**:
   - **Approach 1**: Start with an existing populated student file and build the index in a single batch pass.
   - **Approach 2**: Start with an empty file and build the index incrementally with each record insert.
3. **Bulk-Loading Technique**:
   - Implement bottom-up B+ tree bulk loading for pre-sorted inputs.
   - Sequential leaf page construction up to a configurable fill factor.
   - Bottom-up recursive internal node creation level by level until root.
4. **Performance Evaluation**:
   - Compare all 3 indexing methods:
     - Index construction / query completion time.
     - Number of pages accessed (logical & physical I/O from Objective 1 PF stats).
     - Point query and range scan performance.

### Files to Modify
- **`toydb/amlayer/am.h`**:
  - Add function prototypes for bulk loading:
    ```c
    int AM_BulkLoad(char *fileName, int indexNo, char attrType, int attrLength,
                    int fillFactor, char *sortedKeyFile);
    ```
- **`toydb/amlayer/amfns.c`**:
  - Add helper routines to initialize headers and register root page for bulk loading.
- **`toydb/amlayer/makefile`**:
  - Add `ambulk.o` to `amlayer.o` build rule and add evaluation executable targets.

### Files to Add
- **`toydb/amlayer/ambulk.c`**:
  - Bottom-up B+ tree bulk loading:
    - Reads sorted `(roll_no, recId)` pairs.
    - Packs leaf pages sequentially according to `fillFactor`.
    - Chains leaf pages via `nextLeafPage`.
    - Pushes boundary keys to parent internal node builders.
    - Recursively creates parent internal levels bottom-up.
    - Sets `AM_RootPageNum` and `AM_LeftPageNum`.
- **`experiments/evaluate_indexing.c`**:
  - Driver program executing all three indexing methods on `data/student.txt`:
    1. Single-operation index from existing file.
    2. Incremental inserts into empty file + index.
    3. Bulk-loaded index from pre-sorted file.
  - Measures execution time, queries PF statistics, and outputs comparative results in a table.
- **`experiments/sort_students.py` / `sort_students.sh`**:
  - Utility script to sort student records by `roll-no` to prepare input for bulk loading.

### Task Checklist
- [ ] Declare `AM_BulkLoad` in `toydb/amlayer/am.h`.
- [ ] Implement bottom-up bulk loader in `toydb/amlayer/ambulk.c`.
- [ ] Implement single-operation index builder from existing file.
- [ ] Implement incremental index builder for empty file.
- [ ] Write sorting script for student keys (`sort_students.py`).
- [ ] Implement `evaluate_indexing.c` to benchmark completion time and page I/O.
- [ ] Verify query search correctness on all 3 generated B+ tree indexes.

---

## System, Configuration & Submission Deliverables

Per the assignment submission guidelines:
- **`config.ini`**: Tunable parameters (buffer size, default replacement strategy, static record size, fill factor) allowing configuration changes without modifying code.
- **`Makefile`** (root level): Automates compiling `pflayer`, `amlayer`, `slotted`, and all benchmark executables with one command.
- **`run_experiments.sh`**: Single script to run all tests, execute benchmarks for Objectives 1, 2, and 3, output tables, and plot graphs.
- **`README.md`**: Comprehensive documentation with code descriptions, build instructions, and execution commands.
- **`rollno1-rollno2.tar.gz`**: Final archive for submission.

---

## Summary Checklist Table

| Objective | Files to Modify | Files to Add | Key Deliverable |
| :--- | :--- | :--- | :--- |
| **Obj 1: Buffer Management** | `toydb/pflayer/pftypes.h`<br>`toydb/pflayer/pf.h`<br>`toydb/pflayer/buf.c`<br>`toydb/pflayer/pf.c`<br>`toydb/pflayer/Makefile` | `toydb/pflayer/test_buffer.c`<br>`experiments/benchmark_buffer.c`<br>`experiments/plot_buffer.py` | Configurable buffer, LRU & MRU eviction, `PF_MarkDirty`, I/O stats, and plotted graphs |
| **Obj 2: Slotted Pages** | `toydb/amlayer/testam.h` *(optional)* | `toydb/slotted/slotted.h`<br>`toydb/slotted/slotted.c`<br>`toydb/slotted/static_record.h`<br>`toydb/slotted/static_record.c`<br>`toydb/slotted/load_student.c`<br>`toydb/slotted/test_slotted.c`<br>`experiments/evaluate_space.c` | Variable-length slotted page (insert, delete, scan), student data manager, and space utilization comparison table |
| **Obj 3: B+ Tree Bulk Loading** | `toydb/amlayer/am.h`<br>`toydb/amlayer/amfns.c`<br>`toydb/amlayer/makefile` | `toydb/amlayer/ambulk.c`<br>`experiments/evaluate_indexing.c`<br>`experiments/sort_students.py` | Bottom-up bulk loading implementation and 3-way performance comparison table |
| **System & Setup** | None | `config.ini`<br>`Makefile`<br>`run_experiments.sh`<br>`README.md` | Configuration file, automated execution script, and submission package |
