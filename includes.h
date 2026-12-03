//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#ifndef INCLUDES_H
#define INCLUDES_H

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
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
#include <limits.h>
#include <unistd.h>
#include <errno.h>
#include <sys/msg.h>

#define DEBUG //remove this line to remove debug messages

#define MAX 32
#define MIN 3
#define NAME_SIZE (MAX + 1)
//registos de tamanho fixo nos pipes: escritas <= PIPE_BUF são atómicas
#define RECORD_SIZE 160
#define MSG_SIZE 160
#define MSG_KEY_PATH "/tmp"
#define MSG_KEY_ID 'a'
//segundos até desistir de uma consola que deixou de ler as respostas
#define REPLY_TIMEOUT 2

//structs for message queues
typedef struct msgtext {
    long mtype;
    char mtext[MSG_SIZE];
} msgtext;

typedef struct Config {
    int queue_size;
    int n_workers;
    int max_keys;
    int max_sensors;
    int max_alerts;
} config;

typedef struct Sensor_Value {
    double avg;
    char chave[NAME_SIZE];
    int last;
    int max;
    int min;
    int n_values;
    int pending; //último valor ainda não verificado pelo Alerts Watcher
} sensor_value;

typedef struct Alert {
    char alert_id[NAME_SIZE];
    char chave[NAME_SIZE];
    int console_id;
    int min;
    int max;
} alert_struct;

typedef struct worker_struct {
    int id;
    pid_t pid;
    int status; //0 = livre, 1 = ocupado
    int writefd;
    int readfd;
} worker_struct;

//tudo o que é partilhado entre processos vive aqui
typedef struct shared_memory {
    pthread_mutex_t mutex_log;
    pthread_mutex_t shm_mutex;        //keys, sensores e alertas
    pthread_mutex_t shm_mutex_worker; //estado dos workers
    pthread_cond_t shm_cond_alert;    //há um valor por verificar
    pthread_cond_t shm_cond_checked;  //o Alerts Watcher já verificou
    sem_t free_workers;
    int closing;
    int n_alerts;
    int n_sensors;
    int n_keys;
    sensor_value *keys;
    alert_struct *alerts;
    worker_struct *workers;
    char (*sensor_ids)[NAME_SIZE];
} shared_memory;

//INTERNAL_QUEUE: dois buffers circulares (consolas têm prioridade) com limite comum
typedef struct ring {
    char (*item)[RECORD_SIZE];
    int head;
    int count;
} ring;

typedef struct queue {
    ring console;
    ring sensor;
    int size;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} queue;

//global variables (definidas em home_iot.c)
extern config c;
extern shared_memory *shm;
extern FILE *log_file;
extern queue q;
extern int msgid;
extern int fdConsole;
extern int fdSensor;

void writelog(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void errorlog(const char *msg);
void worker_func(worker_struct *worker);
void alertswatcher(void);
void *ConsoleReader(void *arg);
void *Dispatcher(void *arg);
void *SensorReader(void *arg);

#ifdef DEBUG
#define DEBUG_PRINT(...) writelog("DEBUG: " __VA_ARGS__)
#else
#define DEBUG_PRINT(...) ((void) 0)
#endif

//os sinais que o enunciado não especifica não podem interromper os processos
//(SIGCHLD fica de fora: ignorá-lo impediria o waitpid)
static inline void ignore_unspecified_signals(void) {
    const int signals[] = {SIGHUP, SIGQUIT, SIGTERM, SIGUSR1, SIGUSR2, SIGALRM, SIGPIPE};
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); i++) {
        signal(signals[i], SIG_IGN);
    }
}

//descrição legível de um registo da INTERNAL_QUEUE, para o log
static inline void describe_record(const char *msg, char *out, size_t size) {
    char a[NAME_SIZE], b[NAME_SIZE], command[16];
    int console_id, x, y;
    if (sscanf(msg, "USER_CONSOLE#%d#%15[^#]", &console_id, command) == 2) {
        if (sscanf(msg, "USER_CONSOLE#%*d#ADD_ALERT#%32[^#]#%32[^#]#%d#%d", a, b, &x, &y) == 4) {
            snprintf(out, size, "ADD ALERT %s (%s %d TO %d)", a, b, x, y);
        } else if (sscanf(msg, "USER_CONSOLE#%*d#REMOVE_ALERT#%32[^#]", a) == 1) {
            snprintf(out, size, "REMOVE ALERT %s", a);
        } else {
            snprintf(out, size, "%s (FROM USER CONSOLE %d)", command, console_id);
        }
    } else if (sscanf(msg, "%32[^#]#%32[^#]#%d", a, b, &x) == 3) {
        snprintf(out, size, "%s DATA (FROM %s SENSOR)", b, a);
    } else {
        snprintf(out, size, "%s", msg);
    }
}

//converte uma string inteira para int; false se não for um inteiro válido
static inline bool parse_int(const char *s, int *out) {
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || errno != 0 || v < INT_MIN || v > INT_MAX) {
        return false;
    }
    *out = (int) v;
    return true;
}

//identificadores: 3 a 32 caracteres alfanuméricos (e '_' se for uma chave)
static inline bool valid_name(const char *s, bool underscore) {
    size_t len = strlen(s);
    if (len < MIN || len > MAX) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        if (!isalnum((unsigned char) s[i]) && !(underscore && s[i] == '_')) {
            return false;
        }
    }
    return true;
}

//lê exatamente um registo
static inline bool read_record(int fd, char *record) {
    size_t done = 0;
    while (done < RECORD_SIZE) {
        ssize_t n = read(fd, record + done, RECORD_SIZE - done);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        done += (size_t) n;
    }
    record[RECORD_SIZE - 1] = '\0';
    return true;
}

#endif
