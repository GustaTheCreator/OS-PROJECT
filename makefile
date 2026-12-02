CC = gcc
CFLAGS = -g -Wall -Wextra -std=gnu11 -pthread
LDFLAGS = -pthread

all: home_iot sensor user_console

home_iot: home_iot.o Funcoes.o
	$(CC) $(LDFLAGS) $^ -o $@

sensor: Sensor.o
	$(CC) $(LDFLAGS) $^ -o $@

user_console: UserConsole.o
	$(CC) $(LDFLAGS) $^ -o $@

%.o: %.c includes.h
	$(CC) $(CFLAGS) -c $< -o $@

test: all
	bash smoke.sh

clean:
	rm -f *.o home_iot sensor user_console log.txt

.PHONY: all test clean
