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
    sem_t semaphore;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
} shared_memory;

typedef struct alert {
    char *id;
    char *chave;
    int minimo;
    int max;
} alert;

int home_iot(int argc, char *argv[]);
void writelog(char *msg);
void errorlog(char *msg);
void handle_sigint(int signum);
void handle_sigtstp(int signum);
int worker();
int alertswatcher();
int sensor(int argc, char *argv[]);
void ConsoleReader();
void Dispatcher();
void SensorReader();