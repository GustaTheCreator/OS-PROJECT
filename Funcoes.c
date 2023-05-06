//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

//mutex para o ficheiro de log
pthread_mutex_t mutex_log = PTHREAD_MUTEX_INITIALIZER;

void writelog(FILE f,char *msg) {
    //bloqueia o mutex para escrever no ficheiro de log
    pthread_mutex_lock(&mutex_log);
    if (f == NULL) {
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
    fprintf(f, "%s %s", time_str, msg);
    //desbloqueia o mutex
    pthread_mutex_unlock(&mutex_log);
}

void errorlog(FILE f,char *msg){
    char *error = "ERROR: ";
    strcat(error, msg);
    writelog(f,error);
}

void handle_sigint(int signum) {
    //se receber um sinal SIGINT, termina o processo
    exit(0);
}

void handle_sigtstp(int signum) {
    //se receber um sinal SIGTSTP, o processo deve apresentar o número de mensagens que enviou desde o inicio
    //o número de mensagens enviadas é guardado no ficheiro com o nome do id do sensor
    //abre o ficheiro para leitura
    //lê o número de mensagens enviadas
    //fecha o ficheiro
    //apresenta o número de mensagens enviadas
    exit(0);
}

int worker(int fd, worker_struct *worker) {
    while(1){
        if (read(pipeRead, &value, sizeof(value)) == -1) {
            exit(1);
            }
        //marca o worker como ocupado
        worker->status = 1;
        //processa a mensagem

        //marca o worker como livre
        worker->status = 0;
        close(fd);
        //envia um sinal ao dispatcher
        pthread_cond_signal(&workersAvailable);
    }
}

int alertswatcher(){
    exit(0);
}

void ConsoleReader(int fd){
    char string[200];
    while (1) {
        // Lê mensagem do named pipe
        ssize_t bytesRead = read(fd, string, sizeof(string));
        if (bytesRead <= 0) {
            perror("Error reading from console pipe");
            break;
        }
        buffer[bytesRead] = '\0';
        
        // Adiciona mensagem na fila interna
        pthread_mutex_lock(&mutex);
        while (q->count == c.queue_size) {
            // Fila cheia, espera por espaço livre
            pthread_cond_wait(&cond, &mutex);
        }
        enQueue(string);
        pthread_mutex_unlock(&mutex);
    }
    exit(0);
}

void Dispatcher(int fd[2], worker_struct *workers){
    while (1) {
        // Retira mensagem da fila interna
        pthread_mutex_lock(&mutex);
        if (q->count == 0) {
            // Fila vazia, espera por mensagem
            pthread_mutex_unlock(&mutex);
            continue;
        }
        // Retira mensagem da fila
        char *msg = deQueue(q);
        // verifica se a cond de workersAvailable é verdadeira
        // se nao for, espera
        while (workersAvailable == 0) {
            pthread_cond_wait(&workersAvailable, &mutex);
        }
        
        write(fd[1], msg, strlen(msg));
        pthread_mutex_unlock(&mutex);
        
    }

    
    return NULL;
}

void SensorReader(int fd){
    //OPEN SENSOR_PIPE FOR READING
    char str[200];
    // recebe a mensagem do named pipe
    while (1)
    {
        read(fd, str, sizeof(str));
        // coloca a mensagem na fila
        enQueue(str);
    }
    exit(0);
}

void CleanUp(){
    unlink("CONSOLE_PIPE");
    unlink("SENSOR_PIPE");
    pthread_cancel(threads[0]);
    pthread_cancel(threads[1]);
    pthread_cancel(threads[2]);
    for (int j = 0; j < i; j++){
        kill(pid, SIGKILL);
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