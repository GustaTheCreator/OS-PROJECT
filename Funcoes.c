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

void handle_sigint_homeiot(int signum) { //TODO: terminar o programa
    //se receber um sinal SIGINT, termina o processo
    exit(0);
}

void worker(worker_struct *worker) { //TODO
    while(1){
        //fecha o descritor de escrita do pipe
        close(worker->writefd);
        //altera o status do worker para 1
        worker->status = 1;
        //lê a mensagem do pipe
        char msg[200];
        char info[200];
        sprintf(info, "WORKER %d: WAITING FOR MESSAGE\n", worker.id);
        writelog(info);
        ssize_t bytesRead = read(worker->readfd, msg, sizeof(msg));
        if (bytesRead <= 0) {
            char error[200];
            sprintf(error, "WORKER %d: ERROR READING FROM PIPE\n", worker.id);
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
            int id = atoi(token);
            token = strtok(NULL, "#");
            char *command = token;
            //se o comando for "STATS"
            if(strcmp(command, "STATS") == 0){//TODO
                //envia a mensagem para o user console
                //atraves da message queue
                //com a lista de sensores da shared memory
            }
            //se o comando for "RESET"
            else if(strcmp(command, "RESET") == 0){//TODO
            }
            //se o comando for "SENSORS"
            else if(strcmp(command, "SENSORS") == 0){//TODO
            }
            //se o comando for "ADD_ALERT"
            else if(strcmp(command, "ADD_ALERT") == 0){//TODO
            }
            //se o comando for "REMOVE_ALERT"
            else if(strcmp(command, "REMOVE_ALERT") == 0){//TODO
            }
            //se o comando for "LIST_ALERTS"
            else if(strcmp(command, "LIST_ALERTS") == 0){//TODO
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
            while(1){
                //procura a chave na memória partilhada
                //se a chave não existir, cria uma nova chave
                //se a chave existir, adiciona o valor a um array
                //se o numero maximo de sensores for atingido, nao cria o sensor
                if(shm->n_sensors < c.max_sensors){
                    for(int i = 0; i < shm->n_sensors; i++){
                        if(strcmp(chave, shm->sensors[i].chave) == 0){
                            //adiciona o valor a um array
                            shm->sensors[i].values[shm->sensors[i].n_values] = value;
                            shm->n_sensors++;
                            break;
                        }
                        //se a chave não existir, cria uma nova chave
                        else if(i == shm->n_sensors - 1){
                            strcpy(shm->sensors[shm->n_sensors].chave, chave);
                            shm->sensors[shm->n_sensors].values[0] = value;
                            shm->n_sensors++;
                            break;
                        }
                    }
                }
                else{
                    char error[200];
                    sprintf(error, "WORKER %d: MAX NUMBER OF SENSORS REACHED\n", worker.id);
                    errorlog(error);
                    break;
                }
            }
        }
        //worker fica livre
        worker->status = 0;  
    }
    exit(0);
}

int alertswatcher(){ //TODO
    while(1){
        //acede à memória partilhada
        //verifica se existem alertas
        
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
    exit(0);
}

void SensorReader(){
    //OPEN SENSOR_PIPE FOR READING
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
    exit(0);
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
            if (workers[i].fd == 0) {
                // worker disponivel
                // fecha o pipe de leitura
                close(workers[i].fd[0]);
                // envia a mensagem para o worker
                write(workers[i].fd[1], string, strlen(string));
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
    exit(0);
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







