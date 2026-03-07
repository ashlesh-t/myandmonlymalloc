CFLAGS = -Wall -Wextra -std=c11 -ggdb
CC = gcc
INCLUDES = -Iinclude
LIBS = -lpthread

SRC = src/arena.c src/bins.c src/pages.c src/locks.c
MAIN_SRC = main.c $(SRC)
TEST_SRC = tests/test_coalesce.c $(SRC)

heap:
	$(CC) $(CFLAGS) $(INCLUDES) -o heap $(MAIN_SRC) $(LIBS)

test:
	$(CC) $(CFLAGS) $(INCLUDES) -o test_coalesce $(TEST_SRC) $(LIBS)
	./test_coalesce

clean:
	rm -f heap test_coalesce
