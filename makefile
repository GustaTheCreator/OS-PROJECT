CC = gcc
CFLAGS = -Wall

SRC = home_iot.c funcoes.c

OBJ = $(SRC:.c=.o)

TARGET = home_iot

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $(TARGET) -pthread

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

