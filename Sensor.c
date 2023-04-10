//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

//$ sensor {identificador do sensor} {intervalo entre envios em segundos(>=0)} {chave} {valor inteiro mínimo a ser enviado} {valor inteiro máximo a ser enviado}

int main(int argc, char *argv[]) {
    //verifica o número de argumentos
    if (argc != 6) {
        printf("Número de argumentos inválido\n");
        exit(1);
    }

    sensor_struct s;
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
    char* validos = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
    for (int i = 0; i < strlen(s.chave); i++){
        if (strchr(validos, s.chave[i]) == NULL){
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

    printf("Sensor %s criado com sucesso\n", s.sensor_id);
    return 0;
}