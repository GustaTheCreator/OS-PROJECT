//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>

#define MAX 32
#define MIN 3

sem_t* semaphore;
pthread_mutex_t* mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t* cond = PTHREAD_COND_INITIALIZER;
pthread_cond_t* workeravailable = PTHREAD_COND_INITIALIZER;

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


typedef struct shared_memory {
    sensor_struct sensors[];
    alert alerts[];
} shared_memory;

typedef struct alert {
    char *id;
    char *chave;
    int minimo;
    int max;
} alert;

typedef struct worker_struct {
    //pid, disponibilidade
    pid_t pid;
    int status;
} worker_struct;

typedef struct queue {
    int front;
    int rear;
    int size;
    int count;
    char string[200];  
} queue;

//global variables
config c;
shared_memory *shm;
queue *q;
worker_struct *workers;
int available_workers;
int shmid;
int fdConsole;
int fdSensor;


void writelog(FILE f, char *msg);
void errorlog(FILE f, char *msg);
void handle_sigint(int signum);
void handle_sigtstp(int signum);
int worker();
int alertswatcher();
void ConsoleReader();
void Dispatcher();
void SensorReader();
void CleanUp();