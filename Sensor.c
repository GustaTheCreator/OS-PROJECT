//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

volatile sig_atomic_t sigint_received_sensor = 0;
int sigint = 0;
int messages_sent = 0;

void sigint_handler_sensor(int signum);
void sigstp_handler_sensor(int signum);
int fd;
sensor_struct s;

//$ sensor {identificador do sensor} {intervalo entre envios em segundos(>=0)} {chave} {valor inteiro mínimo a ser enviado} {valor inteiro máximo a ser enviado}

int main(int argc, char *argv[]) {
    //verifica o número de argumentos
    if (argc != 6) {
        printf("INVALID NUMBER OF ARGUMENTS\n");
        printf("Usage: ./sensor {id} {intervalo de envios} {key} {valor min} {valor max}\n");
        exit(1);
    }

    //Open SENSOR_PIPE for writing
    // verifica se o pipe existe
    if(access("SENSOR_PIPE", F_OK) == -1){
        printf("SENSOR_PIPE DOES NOT EXIST\n");
        exit(1);
    }
    fd = open("SENSOR_PIPE", O_WRONLY);
    if(fd == -1){
        printf("CANNOT OPEN SENSOR_PIPE FOR WRITING\n");
        exit(1);
    }
    //decrementa o semaforo
    //sem_wait(sensor_sem);
    s.sensor_id = argv[1];
    s.segundos = atoi(argv[2]);
    s.chave = argv[3];
    s.minimo = atoi(argv[4]);
    s.max = atoi(argv[5]);

    //verifica se o id e um valor inteiro superior a 0
    if (strlen(s.sensor_id) < MIN || strlen(s.sensor_id) > MAX){
        printf("INVALID SENSOR\n");
        exit(1);
    }

    //compara o id a "USER_CONSOLE"
    if (strcmp(s.sensor_id, "USER_CONSOLE") == 0){
        printf("INVALID SENSOR - pensavas que me enganavas ehehe\n");
        exit(1);
    }

    //verfifica se a chave tem um tamanho entre 3 e 32 caracteres
    if (strlen(s.chave) < MIN || strlen(s.chave) > MAX){
        printf("INVALID KEY\n");
        exit(1);
    }

    //verifica se a chave tem apenas caracteres alfanumericos e _
    char* validos = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
    for (int i = 0; i < strlen(s.chave); i++){
        if (strchr(validos, s.chave[i]) == NULL){
            printf("INVALID KEY\n");
            exit(1);
        }
    }

    //o valor minimo tem de ser menor que o valor maximo
    if (s.minimo >= s.max){
        printf("INVALID MIN AND MAX VALUES\n");
        exit(1);
    }

    //o intervalo entre envios tem de ser maior ou igual a 0
    if (s.segundos < 0){
        printf("INVALID INTERVAL\n");
        exit(1);
    }

    printf("SENSOR STARTING\n");

    //instala o signal handler para SIGINT
    struct sigaction sb;
    sb.sa_handler = sigint_handler_sensor;
    sigemptyset(&sb.sa_mask);
    sb.sa_flags = 0;
    sigaction(SIGINT, &sb, NULL);


    //instala o signal handler para SIGTSTP
    struct sigaction sa;
    sa.sa_handler = sigstp_handler_sensor;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTSTP, &sa, NULL);


    //envia informaoes para o sensor reader
    while(1){
        //gera um numero random entre minimo e maximo
        int valor = rand() % (s.max - s.minimo + 1) + s.minimo;

        //formata a informacao a enviar em string "sensor_id#chave#valor"
        char info[100];
        sprintf(info, "%s#%s#%d", s.sensor_id, s.chave, valor);

        printf("Value: %d\n", valor);

        //envia a informacao para o sensor reader
        if(write(fd, info, strlen(info)) == -1){
            printf("ERROR WRITING TO SENSOR_PIPE\n");
            exit(1);
        }

        messages_sent++;
        sleep(s.segundos);
    }
    
    exit(0);
}

//signal handler para SIGINT : termina o sensor
void sigint_handler_sensor(int signo){
    sigint_received_sensor = 1;
    printf("\nSENSOR STOPPING\n");
    close(fd);
    exit(0);
}

//signal handler para SIGTSTP : apresenta o numero de mensagens enviadas
void sigstp_handler_sensor(int signo){
    printf("\nMESSAGES SENT: %d\n", messages_sent);
}