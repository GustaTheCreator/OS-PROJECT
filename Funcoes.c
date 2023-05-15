//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

void writelog(char *msg) {
    pthread_mutex_lock(&mutex_log);
    //bloqueia o mutex para escrever no ficheiro de log
    if (log_file == NULL) {
        printf("ERROR OPENING LOG FILE\n");
        pthread_mutex_unlock(&mutex_log);
        exit(1);
    }
    if(strcmp(msg, "\n") == 0){
        printf("\n");
        fprintf(log_file, "\n");
        pthread_mutex_unlock(&mutex_log);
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
    //wait for workers, if worker is not available, wait for it to be available
    //if worker process status 1, he is busy, wait for him to finish and kill him
    //if worker status 0, he is available, kill him
    if (shm->workers != NULL){
        for (int i = 0; i < c.n_workers; i++){
            if (shm->workers[i].status == 1){
                waitpid(shm->workers[i].pid, &shm->workers[i].status, 0);
            }
            close(shm->workers[i].writefd);
            close(shm->workers[i].readfd);
            kill(shm->workers[i].pid, SIGKILL);
        }
    }
    if(alertswatcher_pid != 0){
        kill(alertswatcher_pid, SIGKILL);
    }
    //exit system
    pthread_cancel(threads[0]);
    pthread_cancel(threads[1]);
    pthread_cancel(threads[2]);
    sem_close(&semaphore);
    pthread_mutexattr_destroy(&attrmutex_log);
    pthread_mutex_destroy(&mutex_log);
    pthread_mutex_destroy(&shm->shm_mutex);
    pthread_mutexattr_destroy(&shm->shm_mutex_attr);
    pthread_mutex_destroy(&queueMutex);
    pthread_mutex_destroy(&queueMutexWorker);
    pthread_cond_destroy(&queueNotEmpty);
    pthread_cond_destroy(&workeravailable);
    pthread_cond_destroy(&queueNotFull);
    shmdt(shm);
    shmctl(shmid, IPC_RMID, NULL);
    unlink("SENSOR_PIPE");
    unlink("CONSOLE_PIPE");
    msgctl(msgid, IPC_RMID, NULL);
    fclose(log_file);
    exit(0);
}

void handle_sigint_homeiot(int signum) { 
    writelog("SIGNAL SIGINT RECEIVED\n");
    writelog("HOME_IOT SIMULATOR CLOSING\n");
    clean();
    exit(0);
}

void handle_sigint_worker(int signum) {
    sigintworker = 1;
    exit(0);
}

void handle_sigint_alertswatcher(int signum) {
    sigintalertswatcher = 1;
    exit(0);
}

void worker_func(worker_struct *worker) {
    char info[200];
    //instala o signal handler para SIGINT
    signal(SIGINT, handle_sigint_worker);
    if(sigintworker == 1){
        printf(info, "WORKER %d: CLOSING\n", worker->id);
        exit(0);
    }
    while(1){
        //fecha o descritor de escrita do pipe
        close(worker->writefd);
        //altera o status do worker para 1
        //lê a mensagem do pipe
        char msg[200];
        ssize_t bytesRead = read(worker->readfd, msg, sizeof(msg));
        if (bytesRead <= 0) {
            char error[200];
            sprintf(error, "WORKER %d: ERROR READING FROM PIPE\n", worker->id);
            errorlog(error);
            break;
        }
        pthread_mutex_lock(&shm->shm_mutex_worker);
        worker->status = 1;
        shm->n_workers--;
        pthread_mutex_unlock(&shm->shm_mutex_worker);
        msg[bytesRead] = '\0';
        //processa a mensagem
        char *token = strtok(msg, "#");
        //se a mensagem for de um user console
        //formato da mensagem: "USER_CONSOLE#ID#COMMANDO"
        msgtext resposta;
        if (strcmp(token, "USER_CONSOLE") == 0){
            sprintf(info, "WORKER %d: RECEIVED MESSAGE FROM USER_CONSOLE\n", worker->id);
            writelog(info);
            token = strtok(NULL, "#");
            int console_id = atoi(token);
            token = strtok(NULL, "#");
            char *command = token;
            //se o comando for "STATS"
            resposta.mtype = console_id;
            if(strcmp(command, "STATS") == 0){
                sprintf(info, "WORKER %d: COMMAND STATS\n", worker->id);
                writelog(info);
                //key, array of values, n_values
                pthread_mutex_lock(&shm->shm_mutex);
                //Key   Last   Min   Max   Avg   Count 
                for (int i=0; i < shm->n_keys; i++){
                    // strcpy(values[i].chave, shm->sensors[i].chave);
                    // values[i].n_values = shm->sensors[i].n_values;
                    // values[i].last = shm->sensors[i].last;
                    // values[i].max = shm->sensors[i].max;
                    // values[i].min = shm->sensors[i].min;
                    // values[i].avg = shm->sensors[i].avg;
                    sprintf(resposta.mtext, "%s   %d   %d   %d   %d   %d", shm->sensors[i].chave, shm->sensors[i].last, shm->sensors[i].min, shm->sensors[i].max, shm->sensors[i].avg, shm->sensors[i].n_values);
                    msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                }
                pthread_mutex_unlock(&shm->shm_mutex);
                sprintf(info, "WORKER %d: SENT MESSAGE TO USER_CONSOLE\n", worker->id);
                writelog(info);
            }
            //se o comando for "RESET"
            else if(strcmp(command, "RESET") == 0){
                sprintf(info, "WORKER %d: COMMAND RESET\n", worker->id);
                writelog(info);
                //limpa todos os valores
                pthread_mutex_lock(&shm->shm_mutex);
                if(shm->n_sensors == 0){
                    pthread_mutex_unlock(&shm->shm_mutex);
                    sprintf(info, "WORKER %d: NO SENSORS TO RESET\n", worker->id);
                    writelog(info);
                    strcpy(resposta.mtext, "ERROR");
                    msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                    continue;
                }
                for(int i=0; i < shm->n_sensors; i++){
                    shm->sensors[i].n_values = 0;
                    shm->sensors[i].last = 0;
                    shm->sensors[i].max = 0;
                    shm->sensors[i].min = 0;
                    shm->sensors[i].avg = 0;
                }

                //limpa todos os sensores
                shm->n_sensors = 0;
                for(int i=0; i < c.max_sensors; i++){
                    shm->sensor_ids[i] = NULL;
                }

                pthread_mutex_unlock(&shm->shm_mutex);
                sprintf(info, "WORKER %d: RESET COMPLETE\n", worker->id);
                writelog(info);
                strcpy(resposta.mtext, "OK");
                msgsnd(msgid, &msg, sizeof(msg) - sizeof(long), 0);
            }
            //se o comando for "SENSORS"
            else if(strcmp(command, "SENSORS") == 0){
                sprintf(info, "WORKER %d: COMMAND SENSORS\n", worker->id);
                writelog(info);
                //envia a mensagem para o user console
                //pela message queue
                pthread_mutex_lock(&shm->shm_mutex);
                for(int i=0; i < shm->n_sensors; i++){
                    sprintf(resposta.mtext, "%s", shm->sensor_ids[i]);
                    msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                }
                pthread_mutex_unlock(&shm->shm_mutex);
            }
            //se o comando for "ADD_ALERT"
            else if(strcmp(command, "ADD_ALERT") == 0){
                int key_exists = 0;
                sprintf(info, "WORKER %d: COMMAND ADD_ALERT\n", worker->id);
                writelog(info);
                //adiciona o alerta à memória partilhada
                //formato da mensagem recebida "USER_CONSOLE#ID#COMMAND#ALERT_ID#CHAVE#MIN#MAX"
                pthread_mutex_lock(&shm->shm_mutex);
                //verifica se o número máximo de alertas foi atingido
                if (shm->n_alerts == c.max_alerts){
                    sprintf(info, "WORKER %d: MAX ALERTS EXCEEDED\n", worker->id);
                    writelog(info);
                    strcpy(resposta.mtext, "ERROR_MAX_ALERTS");
                    msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                    pthread_mutex_unlock(&shm->shm_mutex);
                    continue;
                }
                //verifica se o alerta já existe
                token = strtok(NULL, "#");
                char alert_id[33];
                strcpy(alert_id, token);
                token = strtok(NULL, "#");
                char chave[33];
                strcpy(chave, token);
                for (int i=0; i < shm->n_alerts; i++){
                    if(strcmp(shm->alerts[i].chave,chave)==0){
                        key_exists = 1;
                    }
                    if (strcmp(shm->alerts[i].alert_id, alert_id) == 0){
                        sprintf(info, "WORKER %d: ALERT %s ALREADY EXISTS\n",worker->id, shm->alerts[i].alert_id);
                        writelog(info);
                        sprintf(resposta.mtext, "ERROR_ALERT_EXISTS");
                        msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                        pthread_mutex_unlock(&shm->shm_mutex);
                        continue;
                    }
                }
                //verifica se a chave existe, na lista de sensores
                //se nao existir e o maximo de keys tinha sido atingido
                //envia mensagem de erro
                for(int i=0; i < shm->n_sensors; i++){
                    if(strcmp(shm->sensors[i].chave, chave) == 0){
                        key_exists = 1;
                    }
                }

                if(key_exists == 0){
                    if(shm->n_sensors == c.max_keys){
                        sprintf(info, "WORKER %d: MAX KEYS EXCEEDED\n", worker->id);
                        writelog(info);
                        strcpy(resposta.mtext, "ERROR_MAX_KEYS");
                        msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                        pthread_mutex_unlock(&shm->shm_mutex);
                        continue;
                    }
                }
                //cria o alerta
                alert_struct alert;
                alert.alert_id = malloc(sizeof(char) * 33);
                alert.chave = malloc(sizeof(char) * 33);
                strcpy(alert.alert_id, alert_id);
                strcpy(alert.chave, chave);
                token = strtok(NULL, "#");
                alert.min = atoi(token);
                token = strtok(NULL, "#");
                alert.max = atoi(token);
                alert.console_id = console_id;

                //adiciona o alerta à memória partilhada
                shm->alerts[shm->n_alerts] = alert;
                if(shm->n_alerts == 0){
                    shm->n_alerts++;
                }
                else{
                    shm->n_alerts++;
                }
                pthread_mutex_unlock(&shm->shm_mutex);
                sprintf(resposta.mtext, "OK");
                msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                sprintf(info, "WORKER %d: ALERT %s ADDED\n", worker->id, alert.alert_id);
                writelog(info);
            }
            //se o comando for "REMOVE_ALERT"
            else if(strcmp(command, "REMOVE_ALERT") == 0){
                int chave_exists = 0;
                sprintf(info, "WORKER %d: COMMAND REMOVE_ALERT\n", worker->id);
                writelog(info);
                //remove o alerta da memória partilhada
                //formato da mensagem recebida "USER_CONSOLE#ID#COMMAND#ALERT_ID"
                pthread_mutex_lock(&shm->shm_mutex);
                token = strtok(NULL, "#");
                if(shm->n_alerts>0){
                    for (int i=0; i < shm->n_alerts; i++){
                        if(strcmp(shm->alerts[i].alert_id, token) == 0){
                            //verifica se a chave do alerta está a ser usada por outro alerta ou por um sensor
                            for(int j=0; j < shm->n_alerts; j++){
                                if(strcmp(shm->alerts[i].chave, shm->alerts[j].chave) == 0 && i != j){
                                    chave_exists = 1;
                                    break;//se a chave estiver a ser usada por outro alerta
                                }
                            }
                            if(chave_exists == 0){
                                for(int j=0; j < shm->n_sensors; j++){
                                    if(strcmp(shm->alerts[i].chave, shm->sensors[j].chave) == 0){
                                        chave_exists = 1;
                                        break;//se a chave estiver a ser usada por um sensor
                                    }
                                }
                            }
                            //se a chave não estiver a ser usada
                            if(chave_exists == 0 ){
                                shm->n_keys--;
                            }

                            //remove o alerta da memória partilhada
                            for (int j=i; j < shm->n_alerts; j++){
                                shm->alerts[j] = shm->alerts[j+1];
                            }
                            shm->n_alerts--;
                            //envia a mensagem para o user console
                            //pela message queue
                            strcpy(resposta.mtext, "OK");
                            msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                            sprintf(info, "WORKER %d: ALERT %s REMOVED\n", worker->id, token);
                            writelog(info);
                            // if(shm->n_alerts == 0){
                            //     sem_wait(&shm->alert_sem);
                            // }
                            break;
                        }
                        //se o alerta não existir
                        if(i == shm->n_alerts - 1){
                            sprintf(info, "WORKER %d: ALERT %s DOES NOT EXIST\n", worker->id, token);
                            writelog(info);
                            //envia a mensagem para o user console
                            //pela message queue
                            strcpy(resposta.mtext, "ERROR_NOT_EXISTS");
                            msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                        }
                    }
                }
                else{
                    sprintf(info, "WORKER %d: ALERT %s DOES NOT EXIST\n", worker->id, token);
                    writelog(info);
                    //envia a mensagem para o user console
                    //pela message queue
                    strcpy(resposta.mtext, "ERROR_NOT_EXISTS");
                    msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                }
                pthread_mutex_unlock(&shm->shm_mutex);
            }
            //se o comando for "LIST_ALERTS"
            else if(strcmp(command, "LIST_ALERTS") == 0){
                sprintf(info, "WORKER %d: COMMAND LIST_ALERTS\n", worker->id);
                writelog(info);
                //envia a mensagem para o user console
                //pela message queue
                pthread_mutex_lock(&shm->shm_mutex);
                for(int i=0; i < shm->n_alerts; i++){
                    sprintf(resposta.mtext, "%s    %s  %d  %d", shm->alerts[i].alert_id, shm->alerts[i].chave, shm->alerts[i].min, shm->alerts[i].max);
                    msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                }
                pthread_mutex_unlock(&shm->shm_mutex);
            }
        }
        //se a mensagem for de um sensor
        //formato da mensagem: "SENSOR_ID#CHAVE#VALUE"
        else if(strcmp(token, "USER_CONSOLE") != 0){
            sprintf(info, "WORKER %d: RECEIVED MESSAGE FROM SENSOR\n", worker->id);
            writelog(info);
            char sensor_id[20];
            char chave[20];
            int value;
            //guarda o id do sensor
            strcpy(sensor_id, token);
            //guarda a chave
            token = strtok(NULL, "#");
            strcpy(chave, token);
            //guarda o valor
            token = strtok(NULL, "#");
            value = atoi(token);
            //adiciona o valor à memória partilhada, agrupa os valores por chave
            pthread_mutex_lock(&shm->shm_mutex);
            if(shm->n_keys < c.max_keys){
                for(int i = 0; i < shm->n_sensors; i++){
                    if(strcmp(chave, shm->sensors[i].chave) == 0){//se a chave já existir

                        shm->sensors[i].n_values++;
                        shm->sensors[i].last=value;
                        if(value > shm->sensors[i].max){
                            shm->sensors[i].max = value;
                        }
                        if(value < shm->sensors[i].min){
                            shm->sensors[i].min = value;
                        }
                        shm->sensors[i].avg = (shm->sensors[i].avg + value) / shm->sensors[i].n_values;

                        for (int j = 0; j < shm->n_sensors; j++){
                            if(strcmp(sensor_id, shm->sensor_ids[j]) == 0){
                                break; //se o id do sensor existir, sai do ciclo
                            }
                            //se o id do sensor não existir, cria um novo sensor
                            else if(j == shm->n_sensors - 1){
                                strcpy(shm->sensor_ids[shm->n_sensors], sensor_id);
                                shm->n_sensors++;
                            }
                        }
                        break;
                    }
                    else if(i == shm->n_sensors - 1){ //se a chave não existir, cria um novo sensor
                        strcpy(shm->sensors[shm->n_sensors].chave, chave);
                        shm->sensors[shm->n_sensors].n_values = 1;
                        shm->sensors[shm->n_sensors].last = value;
                        shm->sensors[shm->n_sensors].max = value;
                        shm->sensors[shm->n_sensors].min = value;
                        shm->sensors[shm->n_sensors].avg = value;
                        shm->sensors[shm->n_sensors].verified = 0;
                        strcpy(shm->sensor_ids[shm->n_sensors], sensor_id);
                        shm->n_sensors++;
                        shm->n_keys++;
                    }
                }
                sprintf(info, "WORKER %d: SENSOR %s VALUE %d\n", worker->id, sensor_id, value);
                writelog(info);
                pthread_cond_signal(&shm->shm_cond_alert);
            }
            else{
                char error[200];
                sprintf(error, "WORKER %d: MAX NUMBER OF KEYS REACHED\n", worker->id);
                errorlog(error);
                break;
            }   
            pthread_mutex_unlock(&shm->shm_mutex);
        }
    
        //worker fica livre
        pthread_mutex_lock(&shm->shm_mutex_worker);
        worker->status = 0;
        shm->n_workers++;
        pthread_mutex_unlock(&shm->shm_mutex_worker);
        //envia o signal que há um worker livre
        //deixa o worker descansar
        pthread_cond_signal(&workeravailable);
    }
    exit(0);
}

void alertswatcher(){
    // Deve ser possível enviar notificações de alertas para os processos User Console em tempo real. 
    // Para isso é necessário que na memória partilhada estejam os valores a serem verificados. Quando 
    // os valores saírem do intervalo especificado, então o Alerts Watcher deve enviar um alerta para 
    // os processos User Console através da fila de mensagem. Apenas os processos User Console que 
    // tiverem  colocado  o  alerta,  o  devem  receber.  Sempre  que  isto  ocorra  durante  a  execução  da 
    // simulação, deve ser gerada uma mensagem indicando que determinado alerta foi despoletado. 
    // Esta notificação também deve ser escrita no log.

    //envia a mensagem para o user console
    //pela message queue
    // formato da mensagem: ALERT "ID" ("CHAVE" "MIN" TO "MAX") TRIGGERED
    // char message[200];
    // sprintf(message, "ALERT %s (%s %d TO %d) TRIGGERED\n", shm->alerts[i].id, shm->alerts[i].chave, shm->alerts[i].min, shm->alerts[i].max);
    // msgsnd(msgid, &message, sizeof(message) - sizeof(long), shm->alerts[i].console_id);
    // escreve no log

    // verifica se a shared memory tem valores
    signal(SIGINT, handle_sigint_alertswatcher);
    if(sigintalertswatcher == 1){
        writelog("ALERTS WATCHER: FINISHED\n");
        exit(0);
    }
    while (1){
        printf("ALERTS WATCHER: WAITING FOR ALERTS\n");
        //espera pelo semaforo que indica que há valores na shared memory
        //verifica se o ultimo valor que entrou na shared memory está dentro dos limites+
        pthread_mutex_lock(&shm->shm_mutex);
        if(shm->n_alerts < 0 ){
            writelog("ALERTS WATCHER: NO ALERTS\n");
            pthread_cond_wait(&shm->shm_cond_alert, &shm->shm_mutex);
        }
        else{
            for(int i = 0; i < shm->n_alerts; i++){
                writelog("ALERTS WATCHER: DOING SOME WATCHING\n");
                //procura o sensor com o id do alerta
                //verifica se o ultimo valor está dentro dos limites
                //verifica se verified = 0
                //se sim, envia a mensagem para o user console
                //pela message queue
                if(strcmp(shm->alerts[i].chave, shm->sensors[i].chave) == 0){
                    if(shm->sensors[i].last < shm->alerts[i].min || shm->sensors[i].last > shm->alerts[i].max){
                        if(shm->sensors[i].verified == 0){
                            //envia a mensagem para o user console
                            //pela message queue
                            // formato da mensagem: ALERT "ID" ("CHAVE" "MIN" TO "MAX") TRIGGERED
                            msgtext resposta;
                            resposta.mtype = shm->alerts[i].console_id;
                            sprintf(resposta.mtext, "ALERT %s (%s %d TO %d) TRIGGERED\n", shm->alerts[i].alert_id, shm->alerts[i].chave, shm->alerts[i].min, shm->alerts[i].max);
                            msgsnd(msgid, &resposta, sizeof(resposta) - sizeof(long), 0);
                            writelog(resposta.mtext);
                            shm->sensors[i].verified = 1;
                        }
                    }
                }
            }
            pthread_mutex_unlock(&shm->shm_mutex);
        }
    }
    exit(0);
}

void ConsoleReader(){
    char info[200];
    int fd;
    fd = open("CONSOLE_PIPE", O_RDONLY);
    if ((fd == -1)) {
        errorlog("ERROR OPENING CONSOLE PIPE\n");
        clean();
        exit(1);
    }
    while (1) {
        char string[100];
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            errorlog("ERROR READING FROM SENSOR PIPE\n");
            break;
        }
        string[bytesRead] = '\0';
        sprintf(info, "CONSOLE READER: %s\n", string);
        writelog(info);
        // Adiciona mensagem na fila interna
        pthread_mutex_lock(&queueMutex);
        printf("queue count: %d\n", q.count);
        printf("queue size: %d\n", q.size);
        while (q.count == q.size){
            // Fila cheia, espera por espaço livre
            pthread_cond_wait(&queueNotFull, &queueMutex);
        }
        //substitui a string "-1" por uma string com o conteudo da mensagem
        //na q.array
        for (int i = 0; i < q.size; i++) {
            if (strcmp(q.array[i], "-1") == 0) {
                strcpy(q.array[i], string);
                printf("string: %s\n", q.array[i]);
                break;
            }
        }
    
        q.count++;
        printf("queue count: %d\n", q.count);
        pthread_mutex_unlock(&queueMutex);
        //se a fila não estiver vazia, envia um sinal
        pthread_cond_signal(&queueNotEmpty);
    }
    pthread_exit(NULL);
}

void Dispatcher(){
    while (1) {
        char info[200];
        int dequeue = 0;
        char *token;
        char string[200];
        char verify[200];
        // Retira mensagem da fila interna
        pthread_mutex_lock(&queueMutex);
        if (q.count == 0) {
            // Fila vazia, espera por mensagem
            pthread_cond_wait(&queueNotEmpty, &queueMutex);
        }
        //procura mensagens da userconsole na queue
        for (int i = 0; i < q.count; i++) {
            strcpy(verify, q.array[i]);
            token = strtok(verify, "#");
            if (strcmp(token, "USER_CONSOLE") == 0) {
                printf("DISPATCHER: DEQUEUED MESSAGE: %s\n", q.array[i]);
                //mensagem da userconsole
                strncpy(string, q.array[i], BUFFER_SIZE);
                //remove a mensagem da queue
                strncpy(q.array[i], "-1", BUFFER_SIZE);
                dequeue = 1;
                q.count--;
                break;
            }
        }
        if (dequeue == 0){//se não encontrar mensagens da userconsole, envia a primeira mensagem da queue
            for (int i = 0; i < q.count;i++){
                if (strcmp(q.array[i], "-1") != 0) {
                    strncpy(string, q.array[i], BUFFER_SIZE);
                    strncpy(q.array[i], "-1", BUFFER_SIZE);
                    q.count--;
                    break;
                }
            }
            
        }
        writelog("DISPATCHER: DEQUEUED SUCCESSFULLY\n");
        pthread_cond_signal(&queueNotFull);
        // verifica se a cond de workersAvailable é verdadeira
        // se nao for, espera
        pthread_mutex_lock(&shm->shm_mutex_worker);
        if(shm->n_workers == 0){
            pthread_cond_wait(&workeravailable, &queueMutex);
        }
        pthread_mutex_unlock(&shm->shm_mutex_worker);
        pthread_mutex_unlock(&queueMutex);

        pthread_mutex_lock(&shm->shm_mutex_worker);
        // envia a mensagem para um worker disponivel
        for (int i = 0; i < c.n_workers; i++) {
            if(shm->workers[i].status == 0){
                // worker disponivel
                // fecha o pipe de leitura
                close(shm->workers[i].readfd);
                // envia a mensagem para o worker
                write(shm->workers[i].writefd, string, strlen(string));
                sprintf(info, "DISPATCHER: SENT MESSAGE TO WORKER %d\n", shm->workers[i].id);
                writelog(info);
                pthread_mutex_unlock(&shm->shm_mutex_worker);
                break;
            }
        }
    }
    pthread_exit(NULL);
}

void SensorReader(){
    char info[400];
    // recebe a mensagem do named pipe
    int fd = open("SENSOR_PIPE", O_RDONLY);
    if (fd == -1) {
        errorlog("ERROR OPENING SENSOR PIPE\n");
        clean();
        exit(1);
    }
    while (1){
        char string[100];
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            errorlog("ERROR READING FROM SENSOR PIPE\n");
            break;
        }
        string[bytesRead] = '\0';
        // se a fila estiver cheia, elimina a mensagem
        sprintf(info, "SENSOR READER: %s\n", string);
        writelog(info);
        pthread_mutex_lock(&queueMutex);
        if (q.count == c.queue_size) {
            writelog("QUEUE IS FULL\n");
            continue;
        }
        pthread_mutex_unlock(&queueMutex);
        // a informação recebida é do tipo "SENSOR_ID#CHAVE#VALUE"
        // se o numero de sensores for igual ao maximo e o sensor nao existir, elimina a mensagem
        pthread_mutex_lock(&shm->shm_mutex);
        if (shm->n_sensors == c.max_sensors) {
            writelog("MAX NUMBER OF SENSORS REACHED\n");
            char *token = strtok(string, "#");
            token = strtok(NULL, "#");
            token = strtok(NULL, "#");
            char *chave = token;
            int sensorExists = 0;
            for (int i = 0; i < shm->n_sensors; i++) {
                if (strcmp(shm->sensors[i].chave, chave) == 0) {
                    sensorExists = 1;
                    break;
                }
            }
            if (sensorExists == 0) {
                pthread_mutex_unlock(&shm->shm_mutex);
                continue;
            }
        }
        pthread_mutex_unlock(&shm->shm_mutex);
        // adiciona a mensagem à fila
        //se a fila estiver vazia, envia um sinal
        pthread_mutex_lock(&queueMutex);
        for (int i = 0; i < q.size; i++) {
            if (strcmp(q.array[i], "-1") == 0) {
                strcpy(q.array[i], string);
                break;
            }
        }
        q.count++;
        pthread_mutex_unlock(&queueMutex);
        pthread_cond_signal(&queueNotEmpty);
    }
    pthread_exit(NULL);
}







