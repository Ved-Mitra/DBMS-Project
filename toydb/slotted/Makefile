# Makefile for toydb/slotted (Slotted-Page & Static Record Layer)

CC = cc
CFLAGS = -I../pflayer
PFLAYER = ../pflayer/pflayer.o

OBJ = slotted.o staticrecord.o
HDR = slotted.h staticrecord.h ../pflayer/pf.h

all: slotted.o staticrecord.o testslotted evaluatespace

$(PFLAYER):
	$(MAKE) -C ../pflayer pflayer.o

slotted.o: slotted.c slotted.h
	$(CC) $(CFLAGS) -c slotted.c

staticrecord.o: staticrecord.c staticrecord.h
	$(CC) $(CFLAGS) -c staticrecord.c

testslotted: testslotted.o slotted.o $(PFLAYER)
	$(CC) -o testslotted testslotted.o slotted.o $(PFLAYER)

testslotted.o: testslotted.c slotted.h
	$(CC) $(CFLAGS) -c testslotted.c

evaluatespace: evaluatespace.o slotted.o staticrecord.o $(PFLAYER)
	$(CC) -o evaluatespace evaluatespace.o slotted.o staticrecord.o $(PFLAYER)

evaluatespace.o: evaluatespace.c slotted.h staticrecord.h
	$(CC) $(CFLAGS) -c evaluatespace.c

clean:
	rm -f *.o testslotted evaluatespace test_slotted evaluate_space testslotted_db* test_slotted_db* bench_slotted.db* bench_static.db*
