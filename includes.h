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
#define BUFFER_SIZE 100

sem_t semaphore;
pthread_mutex_t mutex_log;
pthread_mutexattr_t attrmutex_log;
pthread_cond_t workeravailable;
pthread_condattr_t attrWorkerAvailable;
pthread_mutex_t queueMutex;
pthread_mutex_t queueMutexWorker;
pthread_cond_t queueNotEmpty;
pthread_cond_t queueNotFull;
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
    int last;
    int max;
    int min;
    int avg;
    int n_values;
    int verified;
} sensor_value;

typedef struct Alert {
    char *alert_id;
    char *chave;
    int console_id;
    int min;
    int max;
} alert_struct;

typedef struct worker_struct {
    //pid, disponibilidade
    int id;
    pid_t pid;
    int status;
    int writefd;
    int readfd;
} worker_struct;

typedef struct shared_memory {
    int n_alerts;
    int n_sensors;
    int n_keys;
    int n_workers; //workers disponiveis
    alert_struct *alerts;
    sensor_value *sensors;
    char **sensor_ids;
    worker_struct *workers; 
    pthread_cond_t shm_cond_alert;
    pthread_condattr_t shm_cond_alert_attr;
    pthread_mutex_t shm_mutex;
    pthread_mutexattr_t shm_mutex_attr;
    pthread_mutex_t shm_mutex_worker;
    pthread_mutexattr_t shm_mutex_worker_attr;
} shared_memory;

//structs for message queues
typedef struct msgtext {
    long mtype;
    char mtext[100];
} msgtext;

typedef struct queue {
    char **array;
    int size;
    int count;
} queue;

//global variables
pthread_t *threads;
pid_t alertswatcher_pid;
pid_t paizao;
config c;
shared_memory *shm;
FILE *log_file;
queue q;
int msgid;
int available_workers;
int shmid;
int fdConsole;
int fdSensor;
int sigintworker;
int sigintalertswatcher;
int id_console;
pthread_t thread_message;
pid_t console_pid;
key_t msgkey;
msgtext msg_console;
int thread_flag;
int argumentos;


void writelog(char *msg);
void errorlog(char *msg);
void handle_sigint_homeiot(int signum);
void worker_func(worker_struct *worker);
void alertswatcher();
void ConsoleReader();
void Dispatcher();
void SensorReader();
void clean();
void handle_sigint_worker(int signum);
void handle_sigint_alertswatcher(int signum);
void message_reciever();

#endif