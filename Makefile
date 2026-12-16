CC = cc
CFLAGS = -std=gnu99 -O2 -Wall -Wextra
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
LIBOMP_PREFIX ?= $(shell brew --prefix libomp 2>/dev/null)
OMP_CFLAGS = -Xpreprocessor -fopenmp -I$(LIBOMP_PREFIX)/include
OMP_LDFLAGS = -L$(LIBOMP_PREFIX)/lib -lomp
else
OMP_CFLAGS = -fopenmp
OMP_LDFLAGS = -fopenmp
endif
.PHONY: all check clean
all: kmp_serial kmp
kmp_serial: kmp_serial.c kmp_serial.h common.c common.h
	$(CC) $(CFLAGS) -o $@ kmp_serial.c common.c -lm
kmp: kmp.c kmp.h common.c common.h
	$(CC) $(CFLAGS) $(OMP_CFLAGS) -o $@ kmp.c common.c $(OMP_LDFLAGS) -lm
check: all
	python3 tests/check.py
clean:
	rm -f kmp kmp_serial
	rm -rf build
