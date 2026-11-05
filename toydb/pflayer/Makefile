#PUBLICDIR= /usr0/cs564/public/project
SRC= buf.c hash.c pf.c
OBJ= buf.o hash.o pf.o
HDR = pftypes.h pf.h 

all: pflayer.o tests

pflayer.o: $(OBJ)
	ld -r -o pflayer.o $(OBJ)

tests: testhash testpf testbuffer

testpf: testpf.o pflayer.o
	cc -o testpf testpf.o pflayer.o

testhash: testhash.o pflayer.o
	cc -o testhash testhash.o pflayer.o

testbuffer: testbuffer.o pflayer.o
	cc -o testbuffer testbuffer.o pflayer.o

$(OBJ): $(HDR)

testhash.o: $(HDR)

testpf.o: $(HDR)

testbuffer.o: $(HDR)

lint: 
	lint $(SRC)

install: pflayer.o 

clean:
	rm -f *.o testpf testhash testbuffer file1 file2 test_buffer_db* a.out

