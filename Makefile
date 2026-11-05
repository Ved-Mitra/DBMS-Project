# ==============================================================================
# Root Makefile for ToyDB (Objectives 1, 2, and 3)
# ==============================================================================

CC = cc
MAKE = make

.PHONY: all clean pflayer slotted amlayer test run_experiments

all: pflayer slotted amlayer

pflayer:
	$(MAKE) -C toydb/pflayer

slotted: pflayer
	$(MAKE) -C toydb/slotted

amlayer: pflayer slotted
	$(MAKE) -C toydb/amlayer all

test:
	./start.sh

run_experiments:
	./start.sh

clean:
	./delete.sh
