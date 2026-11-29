CC     = gcc
CFLAGS = -Wall -Wextra -std=gnu11 -O2 -g

test: genarraylib.c genarraylib.h driver.c
	$(CC) $(CFLAGS) genarraylib.c driver.c -o test

check: test
	./test

valgrind: test
	valgrind --leak-check=full --error-exitcode=1 ./test

clean:
	rm -f test

.PHONY: check valgrind clean
