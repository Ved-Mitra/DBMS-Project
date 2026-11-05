# Root Makefile for ToyDB (Objectives 1, 2, and 3)
CC = cc
MAKE = make
PYTHON = $(shell if [ -x graph/venv/bin/python3 ]; then echo graph/venv/bin/python3; else which python3 2>/dev/null || echo python3; fi)

.PHONY: all clean pflayer slotted amlayer test test_pf test_slotted test_am test_indexing plots run_experiments help

all: pflayer slotted amlayer

pflayer:
	$(MAKE) -C toydb/pflayer all

slotted: pflayer
	$(MAKE) -C toydb/slotted all

amlayer: pflayer slotted
	$(MAKE) -C toydb/amlayer all

# Test Suites
test: test_pf test_slotted test_am test_indexing plots
	@echo ""
	@echo "ALL TOYDB TESTS (OBJECTIVES 1, 2, AND 3) PASSED!"
	@echo "Generated plots:"
	@echo "  - graph/buffer_performance.png  (Objective 1 Buffer Evaluation)"
	@echo "  - graph/space_utilization.png    (Objective 2 Space Evaluation)"
	@echo "  - graph/indexing_performance.png (Objective 3 Indexing Evaluation)"

test_pf: pflayer
	@echo ""
	@echo ">>> [1/4] Running PF Layer Tests (testpf & testbuffer)..."
	@rm -f toydb/pflayer/file1 toydb/pflayer/file2 toydb/pflayer/test_buffer_db*
	cd toydb/pflayer && ./testpf
	cd toydb/pflayer && ./testbuffer

test_slotted: slotted
	@echo ""
	@echo ">>> [2/4] Running Slotted Page Layer Tests (testslotted & evaluatespace)..."
	@rm -f toydb/slotted/testslotted_db* toydb/slotted/bench_*.db*
	cd toydb/slotted && ./testslotted
	cd toydb/slotted && ./evaluatespace

test_am: amlayer
	@echo ""
	@echo ">>> [3/4] Running AM Layer Tests (test1, test2, test3, testbulk)..."
	@rm -f toydb/amlayer/testrel* toydb/amlayer/test_bulk_rel*
	cd toydb/amlayer && rm -f testrel* && ./test1
	cd toydb/amlayer && rm -f testrel* && ./test2
	cd toydb/amlayer && rm -f testrel* && ./test3
	cd toydb/amlayer && rm -f test_bulk_rel* && ./testbulk

test_indexing: amlayer
	@echo ""
	@echo ">>> [4/4] Running Objective 3 Indexing Evaluation (evaluateindexing)..."
	@rm -f toydb/amlayer/student_*
	cd toydb/amlayer && ./evaluateindexing

# Graph Generation
plots:
	@echo ""
	@echo ">>> Generating Performance Visualization Plots..."
	@if command -v $(PYTHON) >/dev/null 2>&1; then \
		$(PYTHON) graph/plot_buffer.py 2>/dev/null || echo "Note: Python plotting skipped or dependencies missing."; \
		$(PYTHON) graph/plot_space.py 2>/dev/null || true; \
		$(PYTHON) graph/plot_indexing.py 2>/dev/null || true; \
	else \
		echo "Warning: Python3 not found, skipping plot rendering."; \
	fi

run_experiments: test

# Cleanup
clean:
	@echo "=== Cleaning ToyDB Build Artifacts and Test Databases ==="
	$(MAKE) -C toydb/pflayer clean
	$(MAKE) -C toydb/slotted clean
	$(MAKE) -C toydb/amlayer clean
	@rm -f file1 file2 testrel* test_bulk_rel* student_* bench_*.db* test_buffer_db* testslotted_db*
	@echo "=== Cleanup Complete! ==="

help:
	@echo "ToyDB Build System"
	@echo "Targets:"
	@echo "  make              - Compile all layers and test executables"
	@echo "  make test         - Run all unit tests and evaluation benchmarks across Objectives 1, 2, and 3"
	@echo "  make test_pf      - Run PF layer unit & buffer tests (Objective 1)"
	@echo "  make test_slotted - Run Slotted page tests & space evaluation (Objective 2)"
	@echo "  make test_am      - Run AM B+ tree unit tests & bulk loading test"
	@echo "  make test_indexing- Run Objective 3 3-way indexing evaluation"
	@echo "  make plots        - Render evaluation graphs using Python matplotlib"
	@echo "  make clean        - Remove all compiled objects, binaries, and test databases"
