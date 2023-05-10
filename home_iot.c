// OS project by Luís Henriques e Gustavo Alves
// DEI/FCTUC 2022/2023

#include "includes.h"

//reads and validates config file and starts the system

//$ home_iot {config_file}

int main(int argc, char *argv[]){

    //validates number of arguments
    if (argc != 2) {
        printf("INVALID NUMBER OF ARGUMENTS\n");
        exit(1);
    }

    //opens log file
    log_file = fopen("log.txt", "a");
    if (log_file == NULL){
        printf("ERROR OPENING LOG FILE\n");
        exit(1);
    }

    //initialize mutex_log
    if (pthread_mutex_init(&mutex_log, NULL) != 0){
        printf("ERROR INITIALIZING MUTEX_LOG\n");
        exit(1);
    }

    writelog("----------------------------------------\n");
    writelog("HOME_IOT SIMULATOR STARTING\n");
    
    //open config file
    FILE *configfile = fopen(argv[1], "r");
    if (configfile == NULL){
        errorlog("ERROR OPENING CONFIG FILE\n");
        fclose(configfile);
        exit(1);
    }
    writelog("CONFIG FILE OPENED\n");

    //reads config file
    config c;
    fscanf(configfile, "%d", &c.queue_size);
    fscanf(configfile, "%d", &c.n_workers);
    fscanf(configfile, "%d", &c.max_keys);
    fscanf(configfile, "%d", &c.max_sensors);
    fscanf(configfile, "%d", &c.max_alerts);

    //validates config file
    if (c.queue_size < 1 || c.n_workers < 1 || c.max_keys < 1 || c.max_sensors < 1 || c.max_alerts < 0){
        errorlog("INVALID CONFIG FILE\n");
        fclose(configfile);
        exit(1);
    }
    writelog("CONFIG FILE READ\n");

    //close config file
    fclose(configfile);

    //creates shared memory
    int shmid = shmget(IPC_PRIVATE, sizeof(shared_memory) + c.max_sensors*sizeof(sensor_struct) + c.max_alerts*sizeof(alert_struct) , IPC_CREAT | 0777);
    if (shmid == -1){
        errorlog("ERROR CREATING SHARED MEMORY\n");
        exit(1);
    }

    //attaches the shared memory
    shared_memory *shm = shmat(shmid, NULL, 0);
    if (shm == (void *) -1){
        errorlog("ERROR ATTACHING SHARED MEMORY\n");
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("SHARED MEMORY CREATED\n");

    //initializes shared memory
    shm->n_sensors = 0;
    shm->n_alerts = 0;
    shm->n_keys = 0;
    shm->n_workers = 0;
    writelog("SHARED MEMORY INITIALIZED\n");

    //creates message queue
    int msgid = msgget(IPC_PRIVATE, IPC_CREAT | 0777);
    
    if (msgid  == -1){
        errorlog("ERROR CREATING MESSAGE QUEUE\n");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("MESSAGE QUEUE CREATED\n");

    //creates sensor semaphore
    sem_t *sensor_sem = sem_open("SENSOR_SEM", O_CREAT, 0777, c.max_sensors);
    if (sensor_sem == SEM_FAILED){
        errorlog("ERROR CREATING SENSOR_SEM\n");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        msgctl(msgid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("SENSOR_SEM CREATED\n");

    //creates alert semaphore
    sem_t *alert_sem = sem_open("ALERT_SEM", O_CREAT, 0777, 0);
    if (alert_sem == SEM_FAILED){
        errorlog("ERROR CREATING ALERT_SEM\n");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        msgctl(msgid, IPC_RMID, NULL);
        sem_close(sensor_sem);
        sem_unlink("SENSOR_SEM");
        exit(1);
    }

    //initialize semaphore
    if (sem_init(&semaphore, 1, 1) == -1){
        errorlog("ERROR INITIALIZING SEMAPHORE\n");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("SEMAPHORE INITIALIZED\n");

    //initialize sensor pipe
    if (mkfifo("SENSOR_PIPE", 0777) == -1){
        if (errno != EEXIST){
            errorlog("COULD NOT CREATE SENSOR_PIPE\n");
            shmdt(shm);
            shmctl(shmid, IPC_RMID, NULL);
            sem_close(&semaphore);
        }
    }
    writelog("SENSOR_PIPE CREATED\n");

    //initialize console pipe
    if (mkfifo("CONSOLE_PIPE", 0777) == -1){
        if (errno != EEXIST){
            errorlog("COULD NOT CREATE CONSOLE_PIPE\n");
            shmdt(shm);
            shmctl(shmid, IPC_RMID, NULL);
            sem_close(&semaphore);
            unlink("SENSOR_PIPE");
        }
    }
    writelog("CONSOLE_PIPE CREATED\n");
    
    //initialize queue mutex
    if(pthread_mutex_init(&queueMutex, NULL) != 0){
        errorlog("ERROR INITIALIZING MUTEX\n");
        sem_close(&semaphore);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }

    //initialize condition attribute
    if(pthread_condattr_init(&attrWorkerAvailable) != 0){
        errorlog("ERROR INITIALIZING CONDITION ATTRIBUTE\n");
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }

    if (pthread_condattr_setpshared(&attrWorkerAvailable, PTHREAD_PROCESS_SHARED) != 0){
        errorlog("ERROR SETTING CONDITION ATTRIBUTE\n");
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }

    //initialize worker available condition variable
    if(pthread_cond_init(&workeravailable, &attrWorkerAvailable) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }

    //initialize

    //initialize queue not full condition variable
    if(pthread_cond_init(&queueNotFull, NULL) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        pthread_cond_destroy(&workeravailable);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }

    //initialize queue not empty condition variable
    if(pthread_cond_init(&queueNotEmpty, NULL) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        pthread_cond_destroy(&workeravailable);
        pthread_cond_destroy(&queueNotFull);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }


    //initialize queue
    queue *q = malloc(c.queue_size*sizeof(queue));
    q->size = c.queue_size;
    q->count = 0;

    //initialize workers
    worker_struct *workers = malloc(c.n_workers*sizeof(worker));

    //initialize threads
    pthread_t threads[3]; //dispatcher, sensor reader, console reader

    //thread for dispatcher
    // Dispatcher(q, workers, fd_worker);
    if(pthread_create(&threads[0], NULL, (void *)Dispatcher, NULL) != 0){
        errorlog("ERROR CREATING DISPATCHER THREAD\n");
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        pthread_cond_destroy(&queueNotEmpty);
        pthread_cond_destroy(&workeravailable);
        pthread_cond_destroy(&queueNotFull);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }
    writelog("DISPATCHER THREAD CREATED\n");

    //thread for reading from sensor pipe
    if(pthread_create(&threads[1], NULL, (void *)SensorReader, NULL) != 0){
        errorlog("ERROR CREATING SENSOR READER THREAD\n");
        pthread_cancel(threads[0]);
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        pthread_cond_destroy(&queueNotEmpty);
        pthread_cond_destroy(&workeravailable);
        pthread_cond_destroy(&queueNotFull);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }
    writelog("SENSOR READER THREAD CREATED\n");

    //thread for reading from console pipe
    if(pthread_create(&threads[2], NULL, (void *)ConsoleReader, NULL) != 0){
        errorlog("ERROR CREATING CONSOLE READER THREAD\n");
        pthread_cancel(threads[0]);
        pthread_cancel(threads[1]);
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        pthread_cond_destroy(&queueNotEmpty);
        pthread_cond_destroy(&workeravailable);
        pthread_cond_destroy(&queueNotFull);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }
    writelog("CONSOLE READER THREAD CREATED\n");

    //initialize alerts watcher
    pid_t pid = fork();
    if(pid == 0){
        alertswatcher();
    }
    else if(pid > 0){
        writelog("ALERTS WATCHER PROCESS CREATED\n");
    }
    else if (pid < 0) {
        errorlog("ERROR CREATING ALERTS WATCHER PROCESS\n");
        pthread_cancel(threads[0]);
        pthread_cancel(threads[1]);
        pthread_cancel(threads[2]);
        sem_close(&semaphore);
        pthread_mutex_destroy(&queueMutex);
        pthread_cond_destroy(&alertNotZero);
        pthread_cond_destroy(&queueNotEmpty);
        pthread_cond_destroy(&workeravailable);
        pthread_cond_destroy(&queueNotFull);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        unlink("SENSOR_PIPE");
        unlink("CONSOLE_PIPE");
        exit(1);
    }

    // Inicializa pipes para workers
    int workerPipes[c.n_workers][2];
    for (int i = 0; i < c.n_workers; i++){
        if (pipe(workerPipes[i]) == -1) {
            errorlog("ERROR CREATING WORKER PIPE\n");
            exit(1);
        }
        workers[i].id = i+1;
        workers[i].writefd = workerPipes[i][1]; //write end of pipe
        workers[i].readfd = workerPipes[i][0]; //read end of pipe
        workers[i].status = 0; //0 = not working, 1 = working
    }
    writelog("WORKER PIPES CREATED\n");
    
    //initialize workers
    char str[100];
    for (int i = 0; i < c.n_workers; i++){
        pid_t pid_worker = fork();
        if(pid_worker == 0){
            worker(&workers[i]);
        }
        else if(pid_worker > 0){
            sprintf(str, "WORKER %d READY\n", i+1);
            writelog(str);
        }
        else if (pid_worker < 0) {
            errorlog("ERROR CREATING WORKER PROCESS(ES)\n");
            pthread_cancel(threads[0]);
            pthread_cancel(threads[1]);
            pthread_cancel(threads[2]);
            for (int j = 0; j < i; j++){
                kill(workers[j].pid, SIGKILL);
            }
            sem_close(&semaphore);
            pthread_mutex_destroy(&queueMutex);
            pthread_cond_destroy(&alertNotZero);
            pthread_cond_destroy(&queueNotEmpty);
            pthread_cond_destroy(&workeravailable);
            pthread_cond_destroy(&queueNotFull);
            shmdt(shm);
            shmctl(shmid, IPC_RMID, NULL);
            unlink("SENSOR_PIPE");
            unlink("CONSOLE_PIPE");
            exit(1);
        }
    }


    signal(SIGINT, handle_sigint_homeiot);
    return 0;
}
