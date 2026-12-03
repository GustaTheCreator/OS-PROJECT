// OS project by Luís Henriques e Gustavo Alves
// DEI/FCTUC 2022/2023

#include "includes.h"

//reads and validates config file and starts the system

//$ home_iot {config_file}

config c;
shared_memory *shm;
FILE *log_file;
queue q;
int msgid = -1;
int fdConsole = -1;
int fdSensor = -1;

static int shmid = -1;
static pid_t alertswatcher_pid;

//remove todos os recursos do sistema (aceita um arranque incompleto)
static void clean(void) {
    if (msgid != -1) {
        msgctl(msgid, IPC_RMID, NULL);
    }
    if (fdSensor != -1) {
        close(fdSensor);
    }
    if (fdConsole != -1) {
        close(fdConsole);
    }
    unlink("SENSOR_PIPE");
    unlink("CONSOLE_PIPE");
    free(q.console.item);
    free(q.sensor.item);
    if (shm != NULL) {
        pthread_mutex_destroy(&shm->shm_mutex);
        pthread_mutex_destroy(&shm->shm_mutex_worker);
        pthread_mutex_destroy(&shm->mutex_log);
        pthread_cond_destroy(&shm->shm_cond_alert);
        pthread_cond_destroy(&shm->shm_cond_checked);
        sem_destroy(&shm->free_workers);
        shmdt(shm);
        shm = NULL;
    }
    if (shmid != -1) {
        shmctl(shmid, IPC_RMID, NULL);
    }
    if (log_file != NULL) {
        fclose(log_file);
    }
}

//erro no arranque: termina os processos já criados e limpa
static void fail(const char *msg) {
    errorlog(msg);
    if (shm != NULL) {
        for (int i = 0; i < c.n_workers; i++) {
            if (shm->workers[i].pid > 0) {
                kill(shm->workers[i].pid, SIGKILL);
            }
        }
    }
    if (alertswatcher_pid > 0) {
        kill(alertswatcher_pid, SIGKILL);
    }
    while (wait(NULL) > 0);
    clean();
    exit(1);
}

static void read_config(const char *path) {
    FILE *configfile = fopen(path, "r");
    if (configfile == NULL) {
        fail("ERROR OPENING CONFIG FILE");
    }
    int n = fscanf(configfile, "%d %d %d %d %d", &c.queue_size, &c.n_workers,
                   &c.max_keys, &c.max_sensors, &c.max_alerts);
    fclose(configfile);
    if (n != 5 || c.queue_size < 1 || c.n_workers < 1 || c.max_keys < 1 ||
        c.max_sensors < 1 || c.max_alerts < 0) {
        fail("INVALID CONFIG FILE");
    }
    writelog("CONFIG FILE READ");
}

static void create_shared_memory(void) {
    size_t size = sizeof(shared_memory)
                + c.max_keys * sizeof(sensor_value)
                + c.max_alerts * sizeof(alert_struct)
                + c.n_workers * sizeof(worker_struct)
                + (size_t) c.max_sensors * NAME_SIZE;
    shmid = shmget(IPC_PRIVATE, size, IPC_CREAT | 0600);
    if (shmid == -1) {
        fail("ERROR CREATING SHARED MEMORY");
    }
    shared_memory *mem = shmat(shmid, NULL, 0);
    if (mem == (void *) -1) {
        fail("ERROR ATTACHING SHARED MEMORY");
    }
    memset(mem, 0, size);
    //ordem por alinhamento: keys (double), alertas, workers (int), ids (char)
    mem->keys = (sensor_value *) (mem + 1);
    mem->alerts = (alert_struct *) (mem->keys + c.max_keys);
    mem->workers = (worker_struct *) (mem->alerts + c.max_alerts);
    mem->sensor_ids = (char (*)[NAME_SIZE]) (mem->workers + c.n_workers);

    pthread_mutexattr_t mattr;
    pthread_condattr_t cattr;
    if (pthread_mutexattr_init(&mattr) != 0 ||
        pthread_mutexattr_setpshared(&mattr, PTHREAD_PROCESS_SHARED) != 0 ||
        pthread_mutex_init(&mem->mutex_log, &mattr) != 0 ||
        pthread_mutex_init(&mem->shm_mutex, &mattr) != 0 ||
        pthread_mutex_init(&mem->shm_mutex_worker, &mattr) != 0 ||
        pthread_condattr_init(&cattr) != 0 ||
        pthread_condattr_setpshared(&cattr, PTHREAD_PROCESS_SHARED) != 0 ||
        pthread_cond_init(&mem->shm_cond_alert, &cattr) != 0 ||
        pthread_cond_init(&mem->shm_cond_checked, &cattr) != 0 ||
        sem_init(&mem->free_workers, 1, c.n_workers) != 0) {
        shmdt(mem);
        fail("ERROR INITIALIZING SHARED MEMORY SYNCHRONIZATION");
    }
    pthread_mutexattr_destroy(&mattr);
    pthread_condattr_destroy(&cattr);
    shm = mem;
    writelog("SHARED MEMORY CREATED");
    DEBUG_PRINT("SHARED MEMORY SIZE %zu BYTES", size);
}

static void create_message_queue(void) {
    key_t key = ftok(MSG_KEY_PATH, MSG_KEY_ID);
    msgid = msgget(key, IPC_CREAT | IPC_EXCL | 0600);
    if (msgid == -1 && errno == EEXIST) {
        //fila deixada por uma execução anterior
        msgctl(msgget(key, 0), IPC_RMID, NULL);
        msgid = msgget(key, IPC_CREAT | IPC_EXCL | 0600);
    }
    if (msgid == -1) {
        fail("ERROR CREATING MESSAGE QUEUE");
    }
    writelog("MESSAGE QUEUE CREATED");
}

//O_RDWR: o read bloqueia (em vez de devolver EOF) quando não há escritores
static int create_pipe(const char *name) {
    if (mkfifo(name, 0600) == -1 && errno != EEXIST) {
        fail("COULD NOT CREATE NAMED PIPE");
    }
    int fd = open(name, O_RDWR);
    if (fd == -1) {
        fail("ERROR OPENING NAMED PIPE");
    }
    writelog("%s CREATED", name);
    return fd;
}

static void create_queue(void) {
    q.size = c.queue_size;
    q.console.item = calloc(q.size, RECORD_SIZE);
    q.sensor.item = calloc(q.size, RECORD_SIZE);
    if (q.console.item == NULL || q.sensor.item == NULL ||
        pthread_mutex_init(&q.mutex, NULL) != 0 ||
        pthread_cond_init(&q.not_empty, NULL) != 0 ||
        pthread_cond_init(&q.not_full, NULL) != 0) {
        fail("ERROR CREATING INTERNAL QUEUE");
    }
}

static void create_processes(void) {
    for (int i = 0; i < c.n_workers; i++) {
        int fds[2];
        if (pipe(fds) == -1) {
            fail("ERROR CREATING WORKER PIPE");
        }
        worker_struct *w = &shm->workers[i];
        w->id = i + 1;
        w->readfd = fds[0];
        w->writefd = fds[1];
        pid_t pid = fork();
        if (pid == 0) {
            //sem as pontas de escrita dos pipes, o EOF chega ao fechar no pai
            for (int j = 0; j <= i; j++) {
                close(shm->workers[j].writefd);
            }
            worker_func(w);
            _exit(0);
        }
        if (pid < 0) {
            fail("ERROR CREATING WORKER PROCESS");
        }
        w->pid = pid;
        close(w->readfd);
    }

    alertswatcher_pid = fork();
    if (alertswatcher_pid == 0) {
        for (int j = 0; j < c.n_workers; j++) {
            close(shm->workers[j].writefd);
        }
        alertswatcher();
        _exit(0);
    }
    if (alertswatcher_pid < 0) {
        fail("ERROR CREATING ALERTS WATCHER PROCESS");
    }
    writelog("PROCESS ALERTS_WATCHER CREATED");
}

static void log_pending(ring *r) {
    for (int i = 0; i < r->count; i++) {
        char task[RECORD_SIZE];
        describe_record(r->item[(r->head + i) % q.size], task, sizeof(task));
        writelog("TASK NOT EXECUTED => %s", task);
    }
}

//termina o sistema de forma controlada
static void shutdown_system(pthread_t *threads) {
    writelog("HOME_IOT SIMULATOR WAITING FOR LAST TASKS TO FINISH");
    for (int i = 0; i < 3; i++) {
        pthread_cancel(threads[i]);
    }
    for (int i = 0; i < 3; i++) {
        pthread_join(threads[i], NULL);
    }
    //cada worker acaba a tarefa atual, recebe EOF e sai
    for (int i = 0; i < c.n_workers; i++) {
        close(shm->workers[i].writefd);
    }
    for (int i = 0; i < c.n_workers; i++) {
        waitpid(shm->workers[i].pid, NULL, 0);
    }
    log_pending(&q.console);
    log_pending(&q.sensor);

    pthread_mutex_lock(&shm->shm_mutex);
    shm->closing = 1;
    pthread_cond_signal(&shm->shm_cond_alert);
    pthread_mutex_unlock(&shm->shm_mutex);
    waitpid(alertswatcher_pid, NULL, 0);

    writelog("HOME_IOT SIMULATOR CLOSING");
    clean();
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("INVALID NUMBER OF ARGUMENTS\n");
        printf("USAGE: ./home_iot {config_file}\n");
        exit(1);
    }

    log_file = fopen("log.txt", "a");
    if (log_file == NULL) {
        printf("ERROR OPENING LOG FILE\n");
        exit(1);
    }

    //SIGINT e SIGTSTP bloqueados em todos os processos e threads;
    //só a thread principal os recebe, com sigwait
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTSTP);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    ignore_unspecified_signals();

    writelog("HOME_IOT SIMULATOR STARTING");
    read_config(argv[1]);
    create_shared_memory();
    create_message_queue();
    fdSensor = create_pipe("SENSOR_PIPE");
    fdConsole = create_pipe("CONSOLE_PIPE");
    create_queue();
    create_processes();

    void *(*funcs[3])(void *) = {Dispatcher, SensorReader, ConsoleReader};
    const char *names[3] = {"DISPATCHER", "SENSOR_READER", "CONSOLE_READER"};
    pthread_t threads[3];
    for (int i = 0; i < 3; i++) {
        if (pthread_create(&threads[i], NULL, funcs[i], NULL) != 0) {
            fail("ERROR CREATING THREAD");
        }
        writelog("THREAD %s CREATED", names[i]);
    }

    int sig;
    while (sigwait(&set, &sig) == 0 && sig != SIGINT) {
        writelog("SIGNAL SIGTSTP RECEIVED");
    }
    writelog("SIGNAL SIGINT RECEIVED");
    shutdown_system(threads);
    return 0;
}
