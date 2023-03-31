// OS project by Luís Henriques e Gustavo Alves
// DEI/FCTUC 2022/2023

#include "includes.h"
#include "Funcoes.c"

//reads and validates config file and starts the system

//$ home_iot {config_file}

int home_iot(int argc, char *argv[]) {
    writelog("HOME_IOT SIMULATOR STARTING\n")
    //validates number of arguments
    if (argc != 2) {
        errorlog("INVALID NUMBER OF ARGUMENTS\n");
        exit(1);
    }
    
    //open config file
    FILE *f = fopen(argv[1], "r");
    if (f == NULL){
        errorlog("ERROR OPENING CONFIG FILE\n");
        fclose(f);
        exit(1);
    }

    //estrutura do ficheiro de configuração
    //linha 1: queue_size - numero de slots na fila internal queue, para o dispatcher, o sensor reader e o console reader (>=1)
    //linha 2: n workers - numero de processos worker (>=1)
    //linha 3: max keys - numero maximo de chaves que podem ser armazenadas na memoria partilhada (>=1)
    //linha 4: max sensors - numero maximo de sensores que podem ser usados (>=1)
    //linha 5: max alerts - numero maximo de alertas que podem estar registados (>=0)

    //reads config file
    config c;
    fscanf(f, "%d", &c.queue_size);
    fscanf(f, "%d", &c.n_workers);
    fscanf(f, "%d", &c.max_keys);
    fscanf(f, "%d", &c.max_sensors);
    fscanf(f, "%d", &c.max_alerts);

    //validates config file
    if (c.queue_size < 1 || c.n_workers < 1 || c.max_keys < 1 || c.max_sensors < 1 || c.max_alerts < 0){
        errorlog("INVALID CONFIG FILE\n");
        fclose(f);
        exit(1);
    }

    //close config file
    fclose(f);

    //creates shared memory
    int shmid = shmget(IPC_PRIVATE, sizeof(shared_memory), IPC_CREAT | 0666);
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

    //initialize semaphores
    sem_init(&shm->semaphore, 1, 1);ç
    if(sem_init(&shm->semaphore, 1, 1) == -1){
        errorlog("ERROR INITIALIZING SEMAPHORE\n");
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    
    //initialize mutex
    pthread_mutex_init(&shm->mutex, NULL);
    if(pthread_mutex_init(&shm->mutex, NULL) != 0){
        errorlog("ERROR INITIALIZING MUTEX\n");
        sem_close(&shm->semaphore);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    
    //initialize condition variables
    pthread_cond_init(&shm->cond, NULL);
    if(pthread_cond_init(&shm->cond, NULL) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        pthread_mutex_destroy(&shm->mutex);
        sem_close(&shm->semaphore);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }

    //initialize threads
    pthread_t threads[3]; //dispatcher, sensor reader, console reader

    if(pthread_create(&threads[0], NULL, (void *)dispatcher, (void *)shm) != 0){
        errorlog("ERROR CREATING DISPATCHER THREAD\n");
        pthread_cond_destroy(&shm->cond);
        pthread_mutex_destroy(&shm->mutex);
        sem_close(&shm->semaphore);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("DISPATCHER THREAD CREATED\n");

    if(pthread_create(&threads[1], NULL, (void *)sensor_reader, (void *)shm) != 0){
        errorlog("ERROR CREATING SENSOR READER THREAD\n");
        pthread_cancel(threads[0]);
        pthread_cond_destroy(&shm->cond);
        pthread_mutex_destroy(&shm->mutex);
        sem_close(&shm->semaphore);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("SENSOR READER THREAD CREATED\n");

    if(pthread_create(&threads[2], NULL, (void *)console_reader, (void *)shm) != 0){
        errorlog("ERROR CREATING CONSOLE READER THREAD\n");
        pthread_cancel(threads[0]);
        pthread_cancel(threads[1]);
        pthread_cond_destroy(&shm->cond);
        pthread_mutex_destroy(&shm->mutex);
        sem_close(&shm->semaphore);
        shmdt(shm);
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }
    writelog("CONSOLE READER THREAD CREATED\n");

    //initialize alerts watcher
    if(fork() == 0){
        alerts_watcher();
    }
    writelog("ALERTS_WATCHER PROCESS CREATED\n");

    //initialize workers
    for (int i = 0; i < c.n_workers; i++){
        if(fork() == 0){
            worker();
        }
        //write log worker1, worker2, worker3, ...
        writelog("WORKER %d PROCESS CREATED\n", i+1);
    }

    //wait for threads
    for (int i = 0; i < 3; i++){
        pthread_join(threads[i], NULL);
    }

    //wait for alerts watcher
    wait(NULL);

    //wait for workers
    for (int i = 0; i < c.n_workers; i++){
        wait(NULL);
    }
}