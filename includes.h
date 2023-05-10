//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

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
sem_t* sensor_sem;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
pthread_cond_t workeravailable = PTHREAD_COND_INITIALIZER;
pthread_mutex_t queueMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t queueNotEmpty = PTHREAD_COND_INITIALIZER;
pthread_cond_t queueNotFull = PTHREAD_COND_INITIALIZER;
pthread_mutex_t mutex_log = PTHREAD_MUTEX_INITIALIZER;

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
    char *id;
    char *chave;
    int min;
    int max;
} alert_struct;

typedef struct Alert_List {
    alert_struct *alerts;
    int count;
} alert_list;

typedef struct shared_memory {
    int n_alerts;
    int n_sensors;
    int n_keys;
    int n_workers;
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
int alertswatcher();
void ConsoleReader();
void Dispatcher();
void SensorReader();
void deQueue();
void enQueue(char *string);
void CleanUp();