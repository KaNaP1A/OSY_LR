CC = cc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -pthread -Iinclude

.PHONY: all test clean
all: lab2

lab2: src/bench.c src/quicksort.c include/quicksort.h
	$(CC) $(CFLAGS) src/bench.c src/quicksort.c -o lab2

test_sort: tests/test_sort.c src/quicksort.c include/quicksort.h
	$(CC) $(CFLAGS) tests/test_sort.c src/quicksort.c -o test_sort

test: test_sort
	./test_sort

clean:
	rm -f lab2 test_sort
