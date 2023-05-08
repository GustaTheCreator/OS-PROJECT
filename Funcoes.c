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

void handle_sigint(int signum) { //TODO: terminar o programa
    //se receber um sinal SIGINT, termina o processo
    exit(0);
}

int worker(worker_struct worker) { //TODO
    while(1){
        //fecha o descritor de escrita do pipe
        close(worker->fd[1]);
        //lê a mensagem do pipe
        char msg[200];
        ssize_t bytesRead = read(worker->fd[0], msg, sizeof(msg));
        if (bytesRead <= 0) {
            errorlog("WORKER %d: ERROR READING FROM PIPE\n", worker->id);
            break;
        }
        buffer[bytesRead] = '\0';
        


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
    while (1) {
        // Lê mensagem do named pipe
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            perror("Error reading from console pipe");
            break;
        }
        buffer[bytesRead] = '\0';
        
        // Adiciona mensagem na fila interna
        pthread_mutex_lock(&queueMutex);
        while (q->count == c.queue_size) {
            // Fila cheia, espera por espaço livre
            pthread_cond_wait(&queueNotFull, &queueMutex);
        }
        enQueue(q, string);
        pthread_mutex_unlock(&queueMutex);
        //se a fila não estiver vazia, envia um sinal
        pthread_cond_signal(&queueNotEmpty);
    }
    exit(0);
}

void SensorReader(){
    //OPEN SENSOR_PIPE FOR READING
    char str[200];
    // recebe a mensagem do named pipe
    int fd;
    if ((fd = open("SENSOR_PIPE", O_RDONLY)) < 0) {
        perror("Error opening SENSOR_PIPE");
        exit(1);
    }
    while (1)
    {
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            perror("Error reading from console pipe");
            break;
        }
        buffer[bytesRead] = '\0';
        // se a fila estiver cheia, elimina a mensagem
        if (q->count == c.queue_size) {
            continue;
        }
        // adiciona a mensagem à fila
        pthread_mutex_lock(&queueMutex);
        enQueue(q, string);
        pthread_mutex_unlock(&queueMutex);
        //envia um sinal que a fila não está vazia
        pthread_cond_signal(&queueNotEmpty);
    }
    exit(0);
}

void Dispatcher(){
    while (1) {
        // Retira mensagem da fila interna
        pthread_mutex_lock(&queueMutex);
        if (q->count == 0) {
            // Fila vazia, espera por mensagem
            pthread_mutex_unlock(&queueMutex);
            pthread_cond_wait(&queueNotEmpty, &queueMutex);
            continue;
        }
        // Retira mensagem da fila
        char *msg = deQueue(q);
        // verifica se a cond de workersAvailable é verdadeira
        // se nao for, espera
        while (available_workers == 0) {
            pthread_cond_wait(&workersAvailable, &queueMutex);
        }
        // envia a mensagem para um worker disponivel
        for (int i = 0; i < c.n_workers; i++) {
            if (workers[i].fd == 0) {
                // worker disponivel
                // fecha o pipe de leitura
                close(workers[i].fd[0]);
                // envia a mensagem para o worker
                write(workers[i].fd[1] msg, strlen(msg));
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

void CleanUp(){
    unlink("CONSOLE_PIPE");
    unlink("SENSOR_PIPE");
    pthread_cancel(threads[0]);
    pthread_cancel(threads[1]);
    pthread_cancel(threads[2]);
    for (int j = 0; j < c.n_workers; j++){
        wait(NULL);
    }
    pthread_cond_destroy(cond);
    pthread_mutex_destroy(mutex);
    sem_close(semaphore);
    shmdt(shm);
    shmctl(shmid, IPC_RMID, NULL);
}

void enQueue(queue *queue, char *str){
    if (queue->front == - 1){
        queue->front = 0;
    }
    queue->rear++;
    queue->string[queue->rear] = str;
}

void deQueue(queue *queue){
    if (queue->front == - 1 || queue->front > queue->rear){
        return;
    }
    queue->front++;
    //retorna a mensagem retirada da fila
    return queue->string[queue->front - 1];
}