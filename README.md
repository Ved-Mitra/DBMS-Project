# ToyDB - Database Management System

ToyDB is a simplified educational relational database management system comprising the fundamental lower DBMS layers:
1. **Paged File (PF) Layer**: Provides abstracted storage of fixed-size (4096-byte) pages on disk and handles buffer pool caching (LRU/MRU), dirty page tracking, and page allocation.
2. **Slotted Page (Record) Layer**: Manages variable-length record storage, insertion, deletion, compaction, and sequential scanning on top of the PF layer.
3. **Access Method (AM) Layer**: Implements a B+ tree index structure on top of the PF layer for indexing and range searches.

---

## Directory Structure

```
.
├── Assignment.pdf          # Assignment requirements & specifications
├── TODO.md                 # Master task list and implementation roadmap
├── data/                   # Academic datasets (student.txt, courses.txt, etc.)
├── graph/                  # Benchmark scripts, CSV data, and generated visualization plots
└── toydb/
    ├── pflayer/            # Paged File Layer (buf.c, pf.c, hash.c, pf.h, pftypes.h)
    ├── slotted/            # Slotted Page Record Layer (slotted.c, static_record.c, etc.)
    └── amlayer/            # Access Method B+ Tree Layer (am.c, amfns.c, amscan.c, etc.)
```

---

## Quick Start (Automated Scripts)

You can run the entire test suite across both PF and AM layers with one command:
```bash
./start.sh
```

To clean up all compiled binaries, intermediate objects, and generated test database files for a fresh run:
```bash
./delete.sh
```

---

## How to Compile and Run ToyDB Tests Manually

### 1. Paged File (PF) Layer Tests

The PF layer tests verify low-level page allocation, reading, writing, buffer unfixing, and page recycling.

```bash
cd toydb/pflayer

# Step 1: Remove old test database files (ToyDB enforces exclusive file creation)
rm -f file1 file2

# Step 2: Compile the test executable
make testpf

# Step 3: Run the test
./testpf
```

#### What is tested:
- **Writes:**
  - `PF_CreateFile(FILE1)`: Creates a new paged file on disk.
  - `PF_AllocPage(fd, &pagenum, &pagebuf)`: Allocates new pages and returns memory buffer pointers.
  - `PF_UnfixPage(fd, pagenum, TRUE)`: Marks pages as dirty and releases the buffer pin.
- **Reads:**
  - `PF_OpenFile(FILE1)`: Opens a paged file and loads its header.
  - `PF_GetFirstPage(fd, &pagenum, &pagebuf)`: Reads the first valid data page into the buffer pool.
  - `PF_GetNextPage(fd, &pagenum, &pagebuf)`: Sequentially reads the next valid data page.
  - `PF_GetThisPage(fd, pagenum, &pagebuf)`: Direct page lookup by page number.
- **Disposal & Free List:** `PF_DisposePage(fd, pagenum)` frees pages and chains them into the free page list for recycling.

---

### 2. Slotted Page (Record) Layer Tests (Objective 2)

The slotted page layer implements variable-length record management on top of the PF layer:
- **`testslotted`**: Verifies variable-length insertion, lookup by RID, deletion, slot directory reuse, in-place compaction, and sequential full-table scans.
- **`evaluatespace`**: Evaluates space utilization across 17,813 student records, comparing slotted pages against static fixed-length storage across different slot sizes (110B, 130B, 150B, 200B, 250B, 500B).

```bash
cd toydb/slotted
make
./testslotted
./evaluatespace
```

---

### 3. Access Method (AM) Layer Tests (B+ Tree)

The AM layer tests verify B+ tree creation, key-pointer insertions, splits, deletions, and index scans.

#### Step 2.1: Pre-requisites (Build object files)
Ensure the PF layer and AM layer relocatable objects are built:
```bash
# Build PF layer object
make -C toydb/pflayer pflayer.o

# Build AM layer object
cd toydb/amlayer
make amlayer.o
```

#### Step 2.2: Test 1 - Basic Insert (Write) and Scan (Read)
Tests character and integer key insertions followed by index scans:
```bash
cd toydb/amlayer

# Remove old test index files
rm -f testrel*

# Compile and run test1
cc test1.c misc.c amlayer.o ../pflayer/pflayer.o -o test1
./test1
```
- **Writes:** `AM_CreateIndex()`, `AM_InsertEntry()`
- **Reads:** `AM_OpenIndexScan()`, `AM_FindNextEntry()`, `AM_CloseIndexScan()`

---

#### Step 2.3: Test 2 - High-Volume Inserts & Page Splitting
Tests deep B+ tree splits by inserting long character keys and verifying all records via scan:
```bash
cd toydb/amlayer
rm -f testrel*
cc test2.c misc.c amlayer.o ../pflayer/pflayer.o -o test2
./test2
```

---

#### Step 2.4: Test 3 - Deletions and Scans
Tests writing entries, deleting subsets (`AM_DeleteEntry`), verifying scans return only active records, and deleting all records:
```bash
cd toydb/amlayer
rm -f testrel*
cc test3.c misc.c amlayer.o ../pflayer/pflayer.o -o test3
./test3
```

---

### 4. Objective 3: B+ Tree Indexing & Bulk-Loading Evaluation

Objective 3 evaluates three standard indexing strategies on `data/student.txt` using the `roll-no` field as the key:
1. **Approach 1 (Batch / Static build)**: Starting with an existing populated slotted-page file (`student_slotted.db`), the B+ tree index is constructed in a single batch operation by sequentially scanning records and inserting entries via `AM_InsertEntry`.
2. **Approach 2 (Incremental build)**: Starting with an empty file, both the slotted data file and the B+ tree index are constructed simultaneously through record-by-record inserts.
3. **Approach 3 (Bottom-up Bulk-Loading)**: Pre-sorts student keys and constructs the B+ tree bottom-up:
   - Packs leaf pages sequentially up to 90% fill factor and chains them via `nextLeafPage`.
   - Promotes separator keys (the lowest key of each subsequent leaf) and child pointers to the parent level.
   - Recursively/iteratively builds internal node levels bottom-up until a single root node is formed and placed at Page 0.

#### Running the Unit Test for Bulk-Loading:
```bash
cd toydb/amlayer
make testbulk
./testbulk
```

#### Running the Comprehensive Indexing Benchmark:
```bash
cd toydb/amlayer
make evaluateindexing
./evaluateindexing
```

#### Generating the Evaluation Plot:
```bash
cd graph
venv/bin/python3 plot_indexing.py
```
This generates `graph/indexing_performance.png` comparing construction time, physical/logical I/O operations, index footprint, and query latencies.

---

## Important Notes & Troubleshooting

1. **`unix error : File exists`**:
   ToyDB uses `open(..., O_CREAT | O_EXCL, ...)` when creating files. If `file1`, `file2`, or `testrel*` already exist from a previous run, file creation will fail. Always remove them before re-running tests:
   ```bash
   rm -f toydb/pflayer/file1 toydb/pflayer/file2 toydb/amlayer/testrel*
   ```

2. **Clean All Build Artifacts**:
   ```bash
   rm -f toydb/pflayer/*.o toydb/pflayer/testpf toydb/pflayer/testhash toydb/pflayer/file1 toydb/pflayer/file2
   rm -f toydb/amlayer/*.o toydb/amlayer/test1 toydb/amlayer/test2 toydb/amlayer/test3 toydb/amlayer/testrel*
   ```
