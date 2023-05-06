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

int worker(){
    exit(0);
}

int alertswatcher(){
    exit(0);
}

void ConsoleReader(int fd){
    char str[200];
    while (1) {
        // Lê mensagem do named pipe
        ssize_t bytesRead = read(fd, str, sizeof(str));
        if (bytesRead <= 0) {
            errorlog(f,"ERROR READING FROM CONSOLEPIPE\n");
            break;
        }
        buffer[bytesRead] = '\0';
        
        // Adiciona mensagem na fila interna
        pthread_mutex_lock(&mutex);
        while (queueSize >= MAX_QUEUE_SIZE) {
            // Fila cheia, espera por espaço livre
            pthread_cond_wait(&condQueueNotFull, &mutex);
        }
        internalQueue[queueSize] = strdup(buffer);
        queueSize++;
        pthread_mutex_unlock(&mutex);
    }
    return NULL;
}
}
void Dispatcher(){
    // Thread responsável por pegar nas entradas que estão na fila e de as enviar para um Worker que 
    // esteja livre (não ocupado). Caso não existam Workers disponíveis, a thread Dispatcher aguarda 
    // (sem busy wait) até um Worker ficar disponível.  
    
    // As mensagens enviadas pelos processos Sensor têm menor prioridade do que as mensagens dos User Console.  
    // Isto  quer  dizer  que  o  Dispatcher  deve  dar  prioridade  às  mensagens  dos  User 
    // Console e enviá-las primeiro para serem processadas pelos processos Worker. 
    
    // A comunicação entre o Dispatcher e o Worker é feita através do unnamed pipe que é criado para 
    // cada Worker. Quando uma entrada é enviada para um Worker, esta deve ser removida da fila e 
    // o Worker deve passar a estar num estado ocupado (para que o Dispatcher não lhe envie outra 
    // mensagem enquanto esta não tiver sido processada).

    

    exit(0);
}

void SensorReader(int fd){
    //OPEN SENSOR_PIPE FOR READING
    char str[200];
    // Thread responsável por gerir a receção de dados dos sensores e de os colocar numa estrutura de 
    // dados (fila INTERNAL_QUEUE) para serem processados pela thread Dispatcher.  
    
    // Quando uma nova mensagem chega através do named pipe SENSOR_PIPE, a informação (ou seja, 
    // o ID do sensor, chave e valor) é colocado na fila INTERNAL_QUEUE. Esta fila tem um tamanho 
    // máximo de QUEUE_SZ (este parâmetro é fornecido pelo ficheiro de configurações). Se a fila já 
    // estiver cheia, o pedido é eliminado e essa informação é escrita no ecrã e no ficheiro de log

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

void enQueueSensor(char *str){
    //verifica se a fila está cheia
    if (queue->count == c.queue_size){
        //se estiver cheia, escreve no ecrã e no ficheiro de log
        errorlog("QUEUE IS FULL\n");
    }
    else{
        //se não estiver cheia, coloca a mensagem na fila
        if (queue->front == - 1){
            queue->front = 0;
        }
        queue->rear++;
        queue->string[queue->rear] = str;
    }
}

void enQueueConsole(char *str){
    //verifica se a fila está cheia
    if (queue->count == c.queue_size){
        // Se a fila estiver cheia então a thread deve bloquear até haver espaço
        // livre na fila para acomodar a nova entrada.
        errorlog("QUEUE IS FULL\n");
    }
    while(queue->rear == c.queue_size- 1){
        pthread_cond_wait(cond, mutex);
    }
    else{
        //se não estiver cheia, coloca a mensagem na fila
        if (queue->front == - 1){
            queue->front = 0;
        }
        queue->rear++;
        queue->string[queue->rear] = str;
    }
}