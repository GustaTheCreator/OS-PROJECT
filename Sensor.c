//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"
#include "Funcoes.c"

//$ sensor {identificador do sensor} {intervalo entre envios em segundos(>=0)} {chave} {valor inteiro mínimo a ser enviado} {valor inteiro máximo a ser enviado}

void sensor(int argc, char *argv[]) {
    //verifica o número de argumentos
    if (argc != 6) {
        printf("Número de argumentos inválido\n");
        exit(1);
    }

    sensor s;
    s.sensor_id = argv[1];
    s.segundos = atoi(argv[2]);
    s.chave = argv[3];
    s.minimo = atoi(argv[4]);
    s.max = atoi(argv[5]);

    //a chave é uma string com tamanho entre 3 e 32 caracteres, contem digitos, caracteres alfabeticos e o caracter _
    //serve para identificar o tipo de informação que está a ser enviada
    //vai ser usada para agrupar os dados na memoria partilhada
    if (strlen(s.chave) < MIN || strlen(s.chave) > MAX){
        printf("A chave tem de ter entre 3 e 32 caracteres\n");
        exit(1);
    }

    //verifica se a chave tem apenas caracteres alfanumericos e _
    for (int i = 0; i < strlen(s.chave); i++){
        if (!isalnum(s.chave[i]) && s.chave[i] != '_'){
            printf("A chave tem de ter apenas caracteres alfanumericos e _\n");
            exit(1);
        }
    }

    //o valor minimo tem de ser menor que o valor maximo
    if (s.minimo >= s.max){
        printf("O valor minimo tem de ser menor que o valor maximo\n");
        exit(1);
    }

    //o intervalo entre envios tem de ser maior ou igual a 0
    if (s.segundos < 0){
        printf("O intervalo entre envios tem de ser maior ou igual a 0\n");
        exit(1);
    }

    //cria a memoria partilhada
    int shmid = shmget(IPC_PRIVATE, sizeof(sensor), IPC_CREAT | 0666);
    if (shmid == -1){
        printf("Erro ao criar a memoria partilhada\n");
        exit(1);
    }

    //liga a memoria partilhada
    sensor *shm = shmat(shmid, NULL, 0);
    if (shm == (void *) -1){
        printf("Erro ao ligar a memoria partilhada\n");
        shmctl(shmid, IPC_RMID, NULL);
        exit(1);
    }

    //inicializa os semaforos
    sem_init(&shm->mutex, 1, 1);
    sem_init(&shm->empty, 1, 1);
    sem_init(&shm->full, 1, 0);

    //inicializa o buffer
    shm->buffer = malloc(sizeof(sensor));
    shm->buffer[0] = s;

    //inicializa o contador
    shm->count = 1;

    //inicializa o tamanho do buffer
    shm->size = 1;

    //inicializa o indice de escrita
    shm->write = 0;

    //inicializa o indice de leitura
    shm->read = 0;

    return 0;
}