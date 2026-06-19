.PHONY: build run clean

build:
	@mkdir -p bin
	@gcc -O2 -Wall -Wextra -march=native nsbench.c -o bin/nsbench

run: build
	@./bin/nsbench

clean:
	@rm -rf bin
