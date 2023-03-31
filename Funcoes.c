//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

void writelog(char *msg) {
    //abre o ficheiro de log para escrita
    FILE *f = fopen("log.txt", "a");
    if (f == NULL) {
        printf("Erro ao abrir o ficheiro de log\n");
        exit(1);
    }
    //escreve a mensagem no ficheiro de log
    time_t current_time;
    time(&current_time);
    char *time_str = ctime(&current_time);
    printf("%s %s", time_str, msg);
    fprintf(f, "%s %s", time_str, msg);
    //fecha o ficheiro de log
    fclose(f);
}

void errorlog(char *msg){
    char *error = "ERROR: ";
    strcat(error, msg);
    writelog(error);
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
}

int worker(){
    
}

int alertswatcher(){
    
}

