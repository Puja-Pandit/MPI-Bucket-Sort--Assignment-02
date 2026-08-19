# Makefile for 159.735 Assignment 2 - Parallel Bucket Sort
# Usage:
#   make          - build all targets
#   make run      - quick test with 4 processes, N=1M
#   make bench    - sequential reference timing
#   make clean    - remove binaries

CXX      = mpic++
CXXFLAGS = -O3 -std=c++11 -Wall

SEQCXX   = g++
SEQFLAGS = -O3 -std=c++11 -Wall

.PHONY: all clean run bench

all: bucketsort seq_bucketsort

bucketsort: src/bucketsort.cpp
	$(CXX) $(CXXFLAGS) -o bucketsort src/bucketsort.cpp

seq_bucketsort: src/seq_bucketsort.cpp
	$(SEQCXX) $(SEQFLAGS) -o seq_bucketsort src/seq_bucketsort.cpp

run: bucketsort
	mpirun -np 4 ./bucketsort 1000000

bench: seq_bucketsort
	./seq_bucketsort 1000000

clean:
	rm -f bucketsort seq_bucketsort
