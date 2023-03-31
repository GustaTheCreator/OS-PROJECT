//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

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

    //o id é um codigo alfanumerico tamanho minimo de 3 caracteres e maximo de 32
    //serve para identificar o sensor
    if (strlen(s.sensor_id) < MIN || strlen(s.sensor_id) > MAX){
        printf("O id tem de ter entre 3 e 32 caracteres\n");
        exit(1);
    }

    //a chave é uma string com tamanho entre 3 e 32 caracteres, contem digitos, caracteres alfabeticos e o caracter _
    //serve para identificar o tipo de informação que está a ser enviada
    //vai ser usada para agrupar os dados na memoria partilhada
    if (strlen(s.chave) < MIN || strlen(s.chave) > MAX){
        printf("A chave tem de ter entre 3 e 32 caracteres\n");
        exit(1);
    }

    return 0;
}