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
    printf("HOME_IOT STARTING\n");

    //creates mutex for log file
     //initialize mutex attribute, shm
    if(pthread_mutexattr_init(&attrmutex_log) != 0){
        printf("ERROR INITIALIZING MUTEX ATTRIBUTE\n");
        exit(1);
    }
    if(pthread_mutexattr_setpshared(&attrmutex_log, PTHREAD_PROCESS_SHARED) != 0){
        printf("ERROR SETTING MUTEX ATTRIBUTE\n");
        pthread_mutexattr_destroy(&attrmutex_log);
        exit(1);
    }
    if(pthread_mutex_init(&mutex_log, &attrmutex_log) != 0){
        errorlog("ERROR INITIALIZING MUTEX\n");
        pthread_mutexattr_destroy(&attrmutex_log);
        exit(1);
    }

    //opens log file
    log_file = fopen("log.txt", "a");
    if (log_file == NULL){
        printf("ERROR OPENING LOG FILE\n");
        pthread_mutexattr_destroy(&attrmutex_log);
        pthread_mutex_destroy(&mutex_log);
        exit(1);
    }

    writelog("----------------------------------------\n");
    writelog("HOME_IOT SIMULATOR STARTING\n");

    //open config file
    FILE *configfile = fopen(argv[1], "r");
    if (configfile == NULL){
        errorlog("ERROR OPENING CONFIG FILE\n");
        pthread_mutexattr_destroy(&attrmutex_log);
        pthread_mutex_destroy(&mutex_log);
        fclose(configfile);
        exit(1);
    }
    writelog("CONFIG FILE OPENED\n");

    //reads config file
    fscanf(configfile, "%d", &c.queue_size);
    fscanf(configfile, "%d", &c.n_workers);
    fscanf(configfile, "%d", &c.max_keys);
    fscanf(configfile, "%d", &c.max_sensors);
    fscanf(configfile, "%d", &c.max_alerts);

    //validates config file
    if (c.queue_size < 1 || c.n_workers < 1 || c.max_keys < 1 || c.max_sensors < 1 || c.max_alerts < 0){
        errorlog("INVALID CONFIG FILE\n");
        fclose(configfile);
        pthread_mutexattr_destroy(&attrmutex_log);
        pthread_mutex_destroy(&mutex_log);
        fclose(log_file);
        exit(1);
    }
    writelog("CONFIG FILE READ\n");

    //close config file
    fclose(configfile);

    //creates shared memory
    int size = sizeof(shared_memory) + c.max_sensors*sizeof(sensor_struct) + c.max_alerts*sizeof(alert_struct) + c.n_workers*sizeof(worker_struct) + c.max_sensors*sizeof(char*);
    int shmid = shmget(IPC_PRIVATE, size, IPC_CREAT | 0777);
    if (shmid == -1){
        errorlog("ERROR CREATING SHARED MEMORY\n");
        clean();
        exit(1);
    }
    if((shm = (shared_memory*) shmat(shmid, NULL, 0)) == (void *) -1){
        errorlog("ERROR ATTACHING SHARED MEMORY\n");
        clean();
        exit(1);
    }
    writelog("SHARED MEMORY CREATED\n");

    //initialize shm mutex attribute
    if(pthread_mutexattr_init(&shm->shm_mutex_attr) != 0){
        printf("ERROR INITIALIZING SHARED MEMORY MUTEX ATTRIBUTE\n");
        clean();
        exit(1);
    }
    if(pthread_mutexattr_setpshared(&shm->shm_mutex_attr, PTHREAD_PROCESS_SHARED) != 0){
        printf("ERROR SETTING SHARED MEMORY MUTEX ATTRIBUTE\n");
        clean();
        exit(1);
    }
    if(pthread_mutex_init(&shm->shm_mutex, &shm->shm_mutex_attr) != 0){
        errorlog("ERROR INITIALIZING SHARED MEMORY MUTEX\n");
        clean();
        exit(1);
    }

    //initializes shm mutex worker attribute
    if(pthread_mutexattr_init(&shm->shm_mutex_worker_attr) != 0){
        printf("ERROR INITIALIZING SHARED MEMORY MUTEX WORKER ATTRIBUTE\n");
        clean();
        exit(1);
    }
    if(pthread_mutexattr_setpshared(&shm->shm_mutex_worker_attr, PTHREAD_PROCESS_SHARED) != 0){
        printf("ERROR SETTING SHARED MEMORY MUTEX WORKER ATTRIBUTE\n");
        clean();
        exit(1);
    }
    if(pthread_mutex_init(&shm->shm_mutex_worker, &shm->shm_mutex_worker_attr) != 0){
        errorlog("ERROR INITIALIZING SHARED MEMORY MUTEX WORKER \n");
        clean();
        exit(1);
    }
    //initializes shm cond alert attribute
    //pthread_cond_t shm_cond_alert;
    //pthread_condattr_t shm_cond_alert_attr;
    if(pthread_condattr_init(&shm->shm_cond_alert_attr) != 0){
        printf("ERROR INITIALIZING SHARED MEMORY COND ALERT ATTRIBUTE\n");
        clean();
        exit(1);
    }
    if(pthread_condattr_setpshared(&shm->shm_cond_alert_attr, PTHREAD_PROCESS_SHARED) != 0){
        printf("ERROR SETTING SHARED MEMORY COND ALERT ATTRIBUTE\n");
        clean();
        exit(1);
    }
    if(pthread_cond_init(&shm->shm_cond_alert, &shm->shm_cond_alert_attr) != 0){
        errorlog("ERROR INITIALIZING SHARED MEMORY COND ALERT \n");
        clean();
        exit(1);
    }
    

    //initializes shared memory
    shm->n_sensors = 0;
    shm->n_alerts = 0;
    shm->n_keys = 0;
    shm->n_workers = c.n_workers;//workers disponiveis
    shm->alerts = (alert_struct*) (shm + 1);
    shm->sensors = (sensor_value*) (shm->alerts + c.max_sensors);
    shm->sensor_ids = (char**) (shm->sensors + c.max_sensors);
    shm->workers =  (worker_struct*) (shm->sensors + c.n_workers);
    //inicialia os alertas, sensores, sensor_ids
    for (int i = 0; i < c.max_alerts; i++){
        shm->alerts[i].alert_id = "-1";
        shm->alerts[i].chave = "-1";
    }
    for (int i = 0; i < c.max_sensors; i++){
        shm->sensors[i].chave = "-1";
        shm->sensor_ids[i] = "-1";
    }
    for(int i = 0; i < c.max_sensors; i++){
        shm->sensors[i].chave = "-1";
    }



    writelog("SHARED MEMORY INITIALIZED\n");

    msgkey = ftok("/tmp", 'a');

    //creates message queue
    msgid = msgget(msgkey, IPC_CREAT | 0777);
    
    if (msgid  == -1){
        errorlog("ERROR CREATING MESSAGE QUEUE\n");
        clean();
        exit(1);
    }
    writelog("MESSAGE QUEUE CREATED\n");

    //initialize sensor pipe
    if (mkfifo("SENSOR_PIPE", 0777) == -1){
        if (errno != EEXIST){
            errorlog("COULD NOT CREATE SENSOR_PIPE\n");
            clean();
            exit(1);
        }
    }
    writelog("SENSOR_PIPE CREATED\n");

    //initialize console pipe
    if (mkfifo("CONSOLE_PIPE", 0777) == -1){
        if (errno != EEXIST){
            errorlog("COULD NOT CREATE CONSOLE_PIPE\n");
            clean();
            exit(1);
        }
    }
    writelog("CONSOLE_PIPE CREATED\n");

    //initialize queue mutex
    if(pthread_mutex_init(&queueMutex, NULL) != 0){
        errorlog("ERROR INITIALIZING MUTEX\n");
        clean();
        exit(1);
    }

    //initialize queue mutex worker
    if(pthread_mutex_init(&queueMutexWorker, NULL) != 0){
        errorlog("ERROR INITIALIZING MUTEX\n");
        clean();
        exit(1);
    }

    //initialize condition attribute
    if(pthread_condattr_init(&attrWorkerAvailable) != 0){
        errorlog("ERROR INITIALIZING CONDITION ATTRIBUTE\n");
        clean();
        exit(1);
    }

    if (pthread_condattr_setpshared(&attrWorkerAvailable, PTHREAD_PROCESS_SHARED) != 0){
        errorlog("ERROR SETTING CONDITION ATTRIBUTE\n");
        clean();
        exit(1);
    }

    //initialize worker available condition variable
    if(pthread_cond_init(&workeravailable, &attrWorkerAvailable) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        clean();
        exit(1);
    }

    //initialize queue not full condition variable
    if(pthread_cond_init(&queueNotFull, NULL) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        clean();
        exit(1);
    }

    //initialize queue not empty condition variable
    if(pthread_cond_init(&queueNotEmpty, NULL) != 0){
        errorlog("ERROR INITIALIZING CONDITION VARIABLE\n");
        clean();
        exit(1);
    }


    //initialize queue q
    //o tamanho da queue é c.queue_size
    //todos os elementos da queue sao uma string "-1"
    //a q.size é c.queue_size
    //a q.count é 0

    q.size = c.queue_size;
    q.count = 0;
    q.array = (char**) malloc(sizeof(char*) * c.queue_size);

    if (q.array != NULL) {
        for (int i = 0; i < c.queue_size; i++) {
            q.array[i] = (char*) malloc(sizeof(char) * 100);
            if (q.array[i] != NULL) {
                strncpy(q.array[i], "-1", 100);
            }
        }
    }

    // Inicializa pipes para workers
    int workerPipes[c.n_workers][2];
    for (int i = 0; i < c.n_workers; i++){
        if (pipe(workerPipes[i]) == -1) {
            errorlog("ERROR CREATING WORKER PIPE\n");
            clean();
            exit(1);
        }
        shm->workers[i].id = i+1;
        shm->workers[i].writefd = workerPipes[i][1]; //write end of pipe
        shm->workers[i].readfd = workerPipes[i][0]; //read end of pipe
        shm->workers[i].status = 0; //0 = not working, 1 = working
    }
    writelog("WORKER PIPES CREATED\n");

    //initialize workers
    char str[100];
    for (int i = 0; i < c.n_workers; i++){
        pid_t pid_worker = fork();
        if(pid_worker == 0){
            //atribui o pid do worker ao worker
            shm->workers[i].pid = getpid();
            worker_func(&shm->workers[i]);
        }
        else if(pid_worker > 0){
            sprintf(str, "WORKER %d READY\n", i+1);
            writelog(str);
        }
        else if (pid_worker < 0) {
            errorlog("ERROR CREATING WORKER PROCESS(ES)\n");
            for (int j = 0; j < i; j++){
                kill(shm->workers[j].pid, SIGKILL);
            }
            clean();
            exit(1);
        }
    }

    //initialize alerts watcher
    alertswatcher_pid = fork();
    if(alertswatcher_pid == 0){
        alertswatcher();
    }
    else if(alertswatcher_pid > 0){
        writelog("ALERTS WATCHER PROCESS CREATED\n");
    }
    else if (alertswatcher_pid < 0){
        errorlog("ERROR CREATING ALERTS WATCHER PROCESS\n");
        clean();
    }

    //initialize threads
    //dispatcher, sensor reader, console reader
    threads = malloc(3*sizeof(pthread_t));
    //thread for dispatcher
    // Dispatcher(q, workers, fd_worker);
    if(pthread_create(&threads[0], NULL, (void *)Dispatcher, NULL) != 0){
        errorlog("ERROR CREATING DISPATCHER THREAD\n");
        clean();
        exit(1);
    }
    writelog("DISPATCHER THREAD CREATED\n");

    //thread for reading from sensor pipe
    if(pthread_create(&threads[1], NULL, (void *)SensorReader, NULL) != 0){
        errorlog("ERROR CREATING SENSOR READER THREAD\n");
        clean();
        exit(1);
    }
    writelog("SENSOR READER THREAD CREATED\n");

    //thread for reading from console pipe
    if(pthread_create(&threads[2], NULL, (void *)ConsoleReader, NULL) != 0){
        errorlog("ERROR CREATING CONSOLE READER THREAD\n");
        clean();
        exit(1);
    }
    writelog("CONSOLE READER THREAD CREATED\n");

    //paizao = getpid();
    //install sigaction with sing
    struct sigaction sa;
    sa.sa_handler = handle_sigint_homeiot;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    
    for(int i = 0; i < 3; i++){
        pthread_join(threads[i], NULL);
    }
    waitpid(alertswatcher_pid, NULL, 0);
    //paizao = getpid();
    //teste
    for(int i = 0; i < c.n_workers; i++){
        wait(NULL);
    }

    return 0;
}
