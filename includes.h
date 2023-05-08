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
#include <sys/types.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/un.h>
#include <fcntl.h>

#define MAX 32
#define MIN 3

sem_t* sem_console;
pthread_mutex_t* mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t* cond = PTHREAD_COND_INITIALIZER;
pthread_cond_t* workeravailable = PTHREAD_COND_INITIALIZER;
pthread_mutex_t* queueMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t* queueNotEmpty = PTHREAD_COND_INITIALIZER;
pthread_cond_t* queueNotFull = PTHREAD_COND_INITIALIZER;
pthread_mutex_t* mutex_log = PTHREAD_MUTEX_INITIALIZER;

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
    int val_max_reg;
    int val_min_reg;
    int val_avg_reg;
    int count;
    int last_value;
} sensor_struct;

typedef struct Sensor_List {
    sensor_struct *sensor;
    int count;
} sensor_list;

typedef struct Alert {
    char *id;
    char *chave;
    int minimo;
    int max;
} alert_struct;

typedef struct shared_memory {
    int n_alerts;
    int n_sensors;
    int n_keys;
    int n_workers;
    sensor_list sensors;
} shared_memory;


typedef struct worker_struct {
    //pid, disponibilidade
    int id;
    pid_t pid;
    int status;
    int fd[2];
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
FILE *log_file;
int msgid;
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