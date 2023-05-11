//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#ifndef INCLUDES_H
#define INCLUDES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <stdbool.h>
#include <ctype.h>
#include <unistd.h>
#include <errno.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <semaphore.h>

#define MAX 32
#define MIN 3

sem_t semaphore;
pthread_cond_t workeravailable;
pthread_condattr_t attrWorkerAvailable;
pthread_mutex_t queueMutex;
pthread_cond_t queueNotEmpty;
pthread_cond_t queueNotFull;
pthread_mutex_t mutex_log;
pthread_mutex_t alertMutex;


typedef struct Config {
    int queue_size;
    int n_workers;
    int max_keys;
    int max_sensors;
    int max_alerts;
} config;

typedef struct Sensor {
    char *sensor_id;
    int segundos;
    char *chave;
    int minimo;
    int max;
} sensor_struct;

typedef struct Sensor_List {
    sensor_struct *sensors;
    int count;
} sensor_list;

typedef struct Sensor_Value {
    char *chave;
    int *values;
    int n_values;
} sensor_value;

typedef struct Alert {
    char *alert_id;
    char *chave;
    int console_id;
    int min;
    int max;
} alert_struct;

typedef struct shared_memory {
    int n_alerts;
    int n_sensors;
    int n_keys;
    int n_workers;
    alert_struct *alerts;
    sensor_value *sensors;
    char **sensor_ids;
} shared_memory;

typedef struct worker_struct {
    //pid, disponibilidade
    int id;
    pid_t pid;
    int status;
    int writefd;
    int readfd;
} worker_struct;

typedef struct queue {
    char **array;
    int size;
    int count;
} queue;

//global variables
pthread_t *threads;
pid_t alertswatcher_pid;
config c;
shared_memory *shm;
queue *q;
worker_struct *workers;
FILE *log_file;
int msgid;
int available_workers;
int shmid;
int fdConsole;
int fdSensor;


void writelog(char *msg);
void errorlog(char *msg);
void handle_sigint_homeiot(int signum);
void worker(worker_struct *worker);
void alertswatcher();
void ConsoleReader();
void Dispatcher();
void SensorReader();
void deQueue();
void enQueue(char *string);

#endif