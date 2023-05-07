OBJS = Sensor.o UserConsole.o Home_iot.o Funcoes.o
OUT	 = Sensor,UserConsole,Home_iot

OBJS0	= Sensor.o Funcoes.o
SOURCE0	= Sensor.c Funcoes.c
OUT0	= Sensor

OBJS1	= UserConsole.o Funcoes.o
SOURCE1	= UserConsole.c Funcoes.c
OUT1	= UserConsole

OBJS2	= Home_iot.o Funcoes.o
SOURCE2	= Home_iot.c Funcoes.c
OUT2	= Home_iot

CC    = gcc
FLAGS = -g -c -Wall

all: Sensor UserConsole Home_iot

UserConsole: $(OBJS1)
	$(CC) -g $(OBJS1) -o $(OUT1) -pthread

Home_iot: $(OBJS2)
	$(CC) -g $(OBJS2) -o $(OUT2) -pthread

Sensor: $(OBJS0) 
	$(CC) -g $(OBJS0) -o $(OUT0) -pthread

Funcoes.o: Funcoes.c
	$(CC) $(FLAGS) Funcoes.c

UserConsole.o: UserConsole.c
	$(CC) $(FLAGS) UserConsole.c

Home_iot.o: Home_iot.c
	$(CC) $(FLAGS) Home_iot.c 

Sensor.o: Sensor.c
	$(CC) $(FLAGS) Sensor.c 
