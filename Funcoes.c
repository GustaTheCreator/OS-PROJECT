//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

void writelog(char *msg) {
    //bloqueia o mutex para escrever no ficheiro de log
    pthread_mutex_lock(&mutex_log);
    if (log_file == NULL) {
        printf("ERROR OPENING LOG FILE\n");
        pthread_mutex_unlock(&mutex_log);
        exit(1);
    }
    //escreve a mensagem no ficheiro de log
    time_t current_time;
    struct tm *time_info;
    char time_str[9];
    current_time = time(NULL);
    time_info = localtime(&current_time);
    strftime(time_str, 9, "%H:%M:%S", time_info);
    printf("%s %s", time_str, msg);
    fprintf(log_file, "%s %s", time_str, msg);
    //desbloqueia o mutex
    pthread_mutex_unlock(&mutex_log);
}

void errorlog(char *msg){
    char *error = "ERROR: ";
    strcat(error, msg);
    writelog(error);
}

void clean(){
    
    //wait for threads
    for (int i = 0; i < 3; i++){
        pthread_join(threads[i], NULL);
    }
    for (int i = 0; i < c.n_workers; i++){
        close(workers[i].writefd);
        close(workers[i].readfd);
    }
    //wait for workers, if worker is not available, wait for it to be available
    //if worker process status 1, he is busy, wait for him to finish and kill him
    //if worker status 0, he is available, kill him
    if (workers != NULL){
        for (int i = 0; i < c.n_workers; i++){
            if (workers[i].status == 1){
                pthread_cond_wait(&workeravailable, &queueMutex);
                kill(workers[i].pid, SIGKILL);
            }
            else{
                kill(workers[i].pid, SIGKILL);
            }
        }
    }
    //wait for alerts watcher
    waitpid(alertswatcher_pid, NULL, 0);

    //exit system
    pthread_cancel(threads[0]);
    pthread_cancel(threads[1]);
    pthread_cancel(threads[2]);
    sem_close(&semaphore);
    pthread_mutex_destroy(&queueMutex);
    pthread_cond_destroy(&queueNotEmpty);
    pthread_cond_destroy(&workeravailable);
    pthread_cond_destroy(&queueNotFull);
    shmdt(shm);
    shmctl(shmid, IPC_RMID, NULL);
    unlink("SENSOR_PIPE");
    unlink("CONSOLE_PIPE");
    msgctl(msgid, IPC_RMID, NULL);
    sem_unlink("SEM");
    fclose(log_file);
    free(q);
    free(shm);
    exit(0);
}

void handle_sigint_homeiot(int signum) { //TODO: terminar o programa
    writelog("SIGNAL SIGINT RECEIVED\n");
    writelog("HOME_IOT SIMULATOR CLOSING\n");
    clean();
    exit(0);
}

void worker(worker_struct *worker) {
    while(1){
        char info[200];
        //fecha o descritor de escrita do pipe
        sprintf(info, "WORKER %d: WAITING FOR MESSAGE\n", worker->id);
        writelog(info);
        close(worker->writefd);
        //altera o status do worker para 1
        worker->status = 1;
        //lê a mensagem do pipe
        char msg[200];
        ssize_t bytesRead = read(worker->readfd, msg, sizeof(msg));
        if (bytesRead <= 0) {
            char error[200];
            sprintf(error, "WORKER %d: ERROR READING FROM PIPE\n", worker->id);
            errorlog(error);
            break;
        }
        msg[bytesRead] = '\0';
        //processa a mensagem
        char *token = strtok(msg, "#");
        //se a mensagem for de um user console
        //formato da mensagem: "USER_CONSOLE#ID#COMMANDO"
        if (strcmp(token, "USER_CONSOLE") == 0){
            token = strtok(NULL, "#");
            int console_id = atoi(token);
            token = strtok(NULL, "#");
            char *command = token;
            //se o comando for "STATS"
            if(strcmp(command, "STATS") == 0){//TODO
                //key, array of values, n_values
                sensor_value *values = (sensor_value *) malloc(sizeof(sensor_value) * c.max_keys);
                for (int i=0; i < c.max_keys; i++){
                    strcpy(values[i].chave, shm->sensors[i].chave);
                    values[i].values = shm->sensors[i].values;
                    values[i].n_values = shm->sensors[i].n_values;
                }
                //envia a mensagem para o user console
                //pela message queue
                msgsnd(msgid, &values, sizeof(values) - sizeof(long), console_id);
                free(values);
            }
            //se o comando for "RESET"
            else if(strcmp(command, "RESET") == 0){
                //limpa todos os valores
                for(int i=0; i < c.max_keys; i++){
                    shm->sensors[i].n_values = 0;
                    free(shm->sensors[i].values);
                    shm->sensors[i].values = NULL;
                }
                //limpa todos os sensores
                shm->n_sensors = 0;
                for(int i=0; i < c.max_sensors; i++){
                    shm->sensor_ids[i] = NULL;
                }
            }
            //se o comando for "SENSORS"
            else if(strcmp(command, "SENSORS") == 0){
                //envia a mensagem para o user console
                //pela message queue
                msgsnd(msgid, &shm->sensor_ids, sizeof(shm->sensor_ids) - sizeof(long), console_id);
            }
            //se o comando for "ADD_ALERT"
            else if(strcmp(command, "ADD_ALERT") == 0){
                //adiciona o alerta à memória partilhada
                //formato da mensagem recebida "USER_CONSOLE#ID#COMMAND#ALERT_ID#CHAVE#MIN#MAX"
                if (shm->n_alerts == c.max_alerts){
                    char *msg = "ERROR_ALERTS_EXCEED";
                    msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), console_id);
                    continue;
                }
                //verifica se o alerta já existe
                token = strtok(NULL, "#");
                for (int i=0; i < shm->n_alerts; i++){
                    if (strcmp(shm->alerts[i].alert_id, token) == 0){
                        char *msg = "ERROR_ALERT_EXISTS";
                        msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), console_id);
                        continue;
                    }
                }
                alert_struct alert;
                token = strtok(NULL, "#");
                strcpy(alert.alert_id, token);
                token = strtok(NULL, "#");
                strcpy(alert.chave, token);
                token = strtok(NULL, "#");
                alert.min = atoi(token);
                token = strtok(NULL, "#");
                alert.max = atoi(token);
                alert.console_id = console_id;
                //adiciona o alerta à memória partilhada
                shm->alerts[shm->n_alerts] = alert;
                shm->n_alerts++;
                sem_post(&alert_sem);
            }
            //se o comando for "REMOVE_ALERT"
            else if(strcmp(command, "REMOVE_ALERT") == 0){
                //remove o alerta da memória partilhada
                //formato da mensagem recebida "USER_CONSOLE#ID#COMMAND#ALERT_ID"
                token = strtok(NULL, "#");
                if(shm->n_alerts >0){
                    for (int i=0; i < shm->n_alerts; i++){
                        if(strcmp(shm->alerts[i].alert_id, token) == 0){
                            //remove o alerta da memória partilhada
                            for (int j=i; j < shm->n_alerts; j++){
                                shm->alerts[j] = shm->alerts[j+1];
                            }
                            shm->n_alerts--;
                            //envia a mensagem para o user console
                            //pela message queue
                            char *msg = "OK";
                            msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), console_id);
                            break;
                        }
                        //se o alerta não existir
                        if(i == shm->n_alerts - 1){
                            //envia a mensagem para o user console
                            //pela message queue
                            char *msg = "ERROR_NOT_EXISTS";
                            msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), console_id);
                        }
                    }
                }
                else{
                    char *msg = "ERROR_NOT_EXISTS";
                    msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), console_id);
                }
                
            }
            //se o comando for "LIST_ALERTS"
            else if(strcmp(command, "LIST_ALERTS") == 0){
                //envia a mensagem para o user console
                //pela message queue
                msgsnd(msgid, &shm->alerts, sizeof(shm->alerts) - sizeof(long), console_id);
            }
        }
        //se a mensagem for de um sensor
        //formato da mensagem: "SENSOR_ID#CHAVE#VALUE"
        else{
            token = strtok(NULL, "#");
            char *id = token;
            token = strtok(NULL, "#");
            char *chave = token;
            token = strtok(NULL, "#");
            char *value = token;
            //adiciona o valor à memória partilhada, agrupa os valores por chave
            //se a chave existir, adiciona o valor a um array
            if(shm->n_keys < c.max_keys){
                for(int i = 0; i < shm->n_sensors; i++){
                    if(strcmp(chave, shm->sensors[i].chave) == 0){

                        // realoca o array de valores
                        shm->sensors[i].n_values++;
                        shm->sensors[i].values = (int *) realloc(shm->sensors[i].values, sizeof(int) * (shm->sensors[i].n_values));
                        shm->sensors[i].values[shm->sensors[i].n_values] = atoi(value);
                        
                        for (int j = 0; j < shm->n_sensors; j++){
                            if(strcmp(id, shm->sensor_ids[j]) == 0){
                                break; //se o id do sensor existir, sai do ciclo
                            }
                            //se o id do sensor não existir, cria um novo sensor
                            else if(j == shm->n_sensors - 1){
                                strcpy(shm->sensor_ids[shm->n_sensors], id);
                                shm->n_sensors++;
                            }
                        }
                        break;
                    }
                    else if(i == shm->n_sensors - 1){
                        strcpy(shm->sensor_ids[shm->n_sensors], id);
                        strcpy(shm->sensors[shm->n_sensors].chave, chave);
                        shm->sensors[i].n_values = 1;
                        shm->sensors[i].values = (int *) realloc(shm->sensors[i].values, sizeof(int) * (shm->sensors[i].n_values));
                        shm->sensors[shm->n_sensors].values[0] = atoi(value);
                        shm->n_sensors++;
                        shm->n_keys++;
                    }
                }
            }
            else{
                char error[200];
                sprintf(error, "WORKER %d: MAX NUMBER OF KEYS REACHED\n", worker->id);
                errorlog(error);
                break;
            }   
        }
        //worker fica livre
        worker->status = 0;
        shm->n_workers++;
        //envia o signal que há um worker livre
        pthread_cond_signal(&workeravailable);
    }
    exit(0);
}

void alertswatcher(){ //
    // Deve ser possível enviar notificações de alertas para os processos User Console em tempo real. 
    // Para isso é necessário que na memória partilhada estejam os valores a serem verificados. Quando 
    // os valores saírem do intervalo especificado, então o Alerts Watcher deve enviar um alerta para 
    // os processos User Console através da fila de mensagem. Apenas os processos User Console que 
    // tiverem  colocado  o  alerta,  o  devem  receber.  Sempre  que  isto  ocorra  durante  a  execução  da 
    // simulação, deve ser gerada uma mensagem indicando que determinado alerta foi despoletado. 
    // Esta notificação também deve ser escrita no log.

    //verifica se a shared memory tem valores
    while (1){
        //espera pelo semaforo que indica que há valores na shared memory
        sem_wait(&sensor_sem);
        for(int j = 0; j < shm->n_sensors; j++){
            if(strcmp(shm->alerts[i].chave, shm->sensors[j].chave) == 0){
                for(int k = 0; k < shm->sensors[j].n_values; k++){
                    if(shm->sensors[j].values[k] < shm->alerts[i].min || shm->sensors[j].values[k] > shm->alerts[i].max){
                        //envia a mensagem para o user console
                        //pela message queue
                        // formato da mensagem: ALERT "ID" ("CHAVE" "MIN" TO "MAX") TRIGGERED
                        char message[200];
                        sprintf(message, "ALERT %s (%s %d TO %d) TRIGGERED\n", shm->alerts[i].id, shm->alerts[i].chave, shm->alerts[i].min, shm->alerts[i].max);
                        msgsnd(msgid, &message, sizeof(message) - sizeof(long), shm->alerts[i].console_id);
                        
                    }
                }
            }
        }
    }
    exit(0);
}

void ConsoleReader(){
    char string[200];
    int fd;
    fd = open("CONSOLE_PIPE", O_RDONLY);
    if ((fd == -1)) {
        errorlog("ERROR OPENING CONSOLE PIPE\n");
        exit(1);
    }
    while (1) {
        // Lê mensagem do named pipe
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            errorlog("ERROR READING FROM CONSOLE PIPE\n");
            break;
        }
        string[bytesRead] = '\0';
        
        // Adiciona mensagem na fila interna
        pthread_mutex_lock(&queueMutex);
        while (q->count == c.queue_size){
            // Fila cheia, espera por espaço livre
            pthread_cond_wait(&queueNotFull, &queueMutex);
        }
        enQueue(string);
        pthread_mutex_unlock(&queueMutex);
        //se a fila não estiver vazia, envia um sinal
        pthread_cond_signal(&queueNotEmpty);
    }
    pthread_exit(NULL);
}

void SensorReader(){
    char string[200];
    // recebe a mensagem do named pipe
    int fd = open("SENSOR_PIPE", O_RDONLY);
    if (fd == -1) {
        errorlog("ERROR OPENING SENSOR PIPE\n");
        exit(1);
    }
    while (1)
    {
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            errorlog("ERROR READING FROM SENSOR PIPE\n");
            break;
        }
        string[bytesRead] = '\0';
        // se a fila estiver cheia, elimina a mensagem
        if (q->count == c.queue_size) {
            continue;
        }
        // a informação recebida é do tipo "SENSOR_ID#CHAVE#VALUE"
        // se o numero de sensores for igual ao maximo e o sensor nao existir, elimina a mensagem
        if (shm->n_sensors == c.max_sensors) {
        }   
        // adiciona a mensagem à fila
        pthread_mutex_lock(&queueMutex);
        enQueue(string);
        pthread_mutex_unlock(&queueMutex);
        //envia um sinal que a fila não está vazia
        pthread_cond_signal(&queueNotEmpty);
    }
    pthread_exit(NULL);
}

void Dispatcher(){
    while (1) {
        char *token;
        char string[200] = "";
        // Retira mensagem da fila interna
        pthread_mutex_lock(&queueMutex);
        if (q->count == 0) {
            // Fila vazia, espera por mensagem
            pthread_mutex_unlock(&queueMutex);
            pthread_cond_wait(&queueNotEmpty, &queueMutex);
            continue;
        }

        //procura mensagens da userconsole na queue
        for (int i = 0; i < q->count; i++) {
            token = strtok(q->array[i], "#");
            if (strcmp(token, "USER_CONSOLE") == 0) {
                //mensagem da userconsole
                strcpy(string, q->array[i]);
                //remove a mensagem da queue
                deQueue(q);
                break;
            }
        }
        //se não encontrar mensagens da userconsole, dá strcpy à primeira mensagem da queue
        if (strcmp(string, "") == 0) {
            strcpy(string, q->array[0]);
            deQueue(q);
        }

        // verifica se a cond de workersAvailable é verdadeira
        // se nao for, espera
        while (available_workers == 0) {
            pthread_cond_wait(&workeravailable, &queueMutex);
        }

        // envia a mensagem para um worker disponivel
        for (int i = 0; i < c.n_workers; i++) {
            if (workers[i].status == 0) {
                // worker disponivel
                // fecha o pipe de leitura
                close(workers[i].readfd);
                // envia a mensagem para o worker
                write(workers[i].writefd, string, strlen(string));
                // marca o worker como ocupado
                workers[i].status = 1;
                available_workers--;
                break;
            }
        }
        pthread_mutex_unlock(&queueMutex);
        //envia um sinal que a fila não está cheia
        pthread_cond_signal(&queueNotFull);
    }
    pthreead_exit(NULL);
}

void deQueue() {
    // move todos os elementos para a esquerda
    for (int i = 0; i < q->count - 1; i++) {
        strcpy(q->array[i], q->array[i + 1]);
    }
    q->count--;
}

void enQueue(char *string) {
    strcpy(q->array[q->count], string);
    q->count++;
}







