CFLAGS = -Wall -Wextra -std=c11 -ggdb
CC = gcc

SRC = main.c src/*.c

heap:
	$(CC) $(CFLAGS) -Iinclude -o heap $(SRC)

clean:
	rm -f heap