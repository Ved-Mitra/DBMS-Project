PFLAYER = ../pflayer/pflayer.o
SLOTTED = ../slotted/slotted.o

all: amlayer.o test1 test2 test3 testbulk evaluateindexing

$(PFLAYER):
	$(MAKE) -C ../pflayer pflayer.o

$(SLOTTED):
	$(MAKE) -C ../slotted slotted.o

test1: test1.c misc.c amlayer.o $(PFLAYER)
	cc test1.c misc.c amlayer.o $(PFLAYER) -o test1

test2: test2.c misc.c amlayer.o $(PFLAYER)
	cc test2.c misc.c amlayer.o $(PFLAYER) -o test2

test3: test3.c misc.c amlayer.o $(PFLAYER)
	cc test3.c misc.c amlayer.o $(PFLAYER) -o test3

testbulk: testbulk.o amlayer.o $(PFLAYER)
	cc testbulk.o amlayer.o $(PFLAYER) -o testbulk

testbulk.o: testbulk.c am.h pf.h
	cc -c testbulk.c

test_bulk: testbulk

a.out : am.o amfns.o amsearch.o aminsert.o amstack.o amglobals.o $(PFLAYER) main.o amscan.o amprint.o ambulk.o
	cc am.o amfns.o amsearch.o aminsert.o amstack.o amglobals.o $(PFLAYER) main.o amscan.o amprint.o ambulk.o

amlayer.o : am.o amfns.o amsearch.o aminsert.o amstack.o amglobals.o amscan.o amprint.o ambulk.o
	ld -r am.o amfns.o amsearch.o aminsert.o amstack.o amglobals.o amscan.o amprint.o ambulk.o -o amlayer.o

ambulk.o : ambulk.c am.h pf.h
	cc -c ambulk.c

am.o : am.c am.h pf.h
	cc -c am.c

amfns.o : amfns.c am.h pf.h
	cc -c amfns.c

amsearch.o : amsearch.c am.h pf.h
	cc -c amsearch.c

aminsert.o : aminsert.c am.h pf.h
	cc -c aminsert.c

amscan.o : amscan.c am.h pf.h
	cc -c amscan.c

amstack.o : amstack.c am.h pf.h
	cc -c amstack.c

amglobals.o : amglobals.c am.h
	cc -c amglobals.c

amprint.o : amprint.c am.h pf.h 
	cc -c amprint.c
	
main.o : main.c am.h pf.h 
	cc -c main.c

evaluateindexing : evaluateindexing.o amlayer.o $(PFLAYER) $(SLOTTED)
	cc evaluateindexing.o amlayer.o $(PFLAYER) $(SLOTTED) -o evaluateindexing

evaluateindexing.o : evaluateindexing.c am.h pf.h ../slotted/slotted.h
	cc -c evaluateindexing.c

evaluate_indexing: evaluateindexing

clean:
	rm -f *.o a.out test1 test2 test3 evaluateindexing evaluate_indexing testbulk test_bulk testrel* test_bulk_rel* student_*


