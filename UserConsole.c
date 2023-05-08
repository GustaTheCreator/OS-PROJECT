//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"
int valido = 0;

int main(int argc, char *argv[]){
    while(valido == 0){
        //verifica o número de argumentos
        if (argc != 2) {
            printf("INVALID NUMBER OF ARGUMENTS\n");
            printf("USAGE: ./UserConsole [id]\n");
            //limpa o buffer
            while ((getchar()) != '\n');
            continue;
        }
        //verifica se o id e um valor inteiro superior a 0
        if (atoi(argv[1]) <= 0){
            printf("INVALID ID\n");
            continue;
        }
        valido = 1;
    }
    int id_console = atoi(argv[1]);

    printf("WELCOME TO THE USER CONSOLE %d\n", id_console);
    printf("                                     exit - sai do user console\n");
    printf("                                    stats - apresenta estatisticas referentes aos dados enviados pelos sensores\n");
    printf("                                    reset - limpa todas as estatisticas\n");
    printf("                                  sensors - lista todos os sensores\n");
    printf(" add_alert [id] [chave] [minimo] [maximo] - adiciona um alerta\n");
    printf("                        remove_alert [id] - remove uma alerta\n");
    printf("                              list_alerts - lista os alertas\n\n");
    char *option = malloc(sizeof(char) * 20);

    //o id de um alerto é um código alfanuméiro com um tamanho mínimo de 3 caracteres e máximo de 32 caracteres
    //os campos min e max são números inteiros e correspondem ao intervalo de valores aceitável para a chave
    char *id = malloc(sizeof(char) * 33);
    char *key = malloc(sizeof(char) * 33);
    int min = 0, max = 1;
    sensor_list stats;

    int fd = open("CONSOLE_PIPE", O_WRONLY);
    if((fd == -1)){
        printf("ERROR OPENING CONSOLE_PIPE\n");
        exit(1);
    }

    ///enquanto o pipe não for fechado
    while(fd != -1){

        printf("> ");
        scanf("%s", option);
        char *info = malloc(sizeof(char) * 30);

        if (strcmp(option, "stats") == 0){
            printf("USER CONSOLE STATS REQUEST\n");
            
            //formata a mensagem
            sprintf(info, "USER CONSOLE %d STATS REQUEST", id_console);
            write(fd, info, sizeof(info));
            close(fd);

            //recebe a mensagem da message queue referente à user console
            stats.count = 0;
            stats.sensors= malloc(sizeof(sensor_struct) * c.max_sensors);
            //espera enquanto nao recebe a mensagem
            while (msgrcv(msgid, &stats, sizeof(sensor_list), id_console, 0) == -1);

            //atribui o numero de sensores
            int n_sensors = stats.count;
            //atribui o array de sensores
            sensor_struct *sensors = stats.sensors;
            //apresenta as estatisticas
            printf("USER CONSOLE STATS RESPONSE\n");
            printf("KEY        LAST   MIN   MAX   AVG   COUNT\n");
            for(int i = 0; i < stats.count; i++){
                printf("%s   %d   %d   %d   %d   %d\n", sensors[i].key, sensors[i].last, sensors[i].val_max_reg, sensors[i].val_min_reg, sensors[i].val_avg_reg, sensors[i].count);
            }
        }

        else if (strcmp(option, "exit") == 0){
            printf("USER CONSOLE EXIT REQUEST\n");
            close(fd);
            break;
        }

        else if (strcmp(option, "reset") == 0){
            printf("OK\n");
            sprintf(info, "USER CONSOLE %d RESET REQUEST", id_console);
            write(fd, info, sizeof(info));
            close(fd);
        }

        else if (strcmp(option, "sensors") == 0){
            printf("USER CONSOLE SENSORS REQUEST\n");
            
            write(fd, option, sizeof(option));
            close(fd);
            printf("USER CONSOLE SENSORS RESPONSE\n");
        }

        else if (strcmp(option, "add_alert") == 0){
            writelog("USER CONSOLE ADD ALERT REQUEST\n");
            // adiciona uma nova regra de alerta ao sistema
            // verifica o número de argumentos
            if (argc != 6) {
                errorlog("INVALID NUMBER OF ARGUMENTS\n");
                //limpa o buffer
                while ((getchar()) != '\n');
                continue;
            }
            else {
                // envia a mensagem para o dispatcher
                // o dispatcher envia a mensagem para o sensor reader
                // o sensor reader envia a mensagem para o console reader
                // o console reader envia a mensagem para o user console
                // o user console adiciona a regra de alerta
                scanf("%s",id);
                if (strlen(id) < 3 || strlen(id) > 32){
                    errorlog("INVALID ID\n");
                    //limpa o buffer
                    while ((getchar()) != '\n');
                    continue;
                }
                scanf("%s",key);
                scanf("%d",&min);
                scanf("%d",&max);
                if(min > max){
                    errorlog("INVALID MIN AND MAX\n");
                    //limpa o buffer
                    while ((getchar()) != '\n');
                    continue;
                }
                strpipe = malloc(sizeof(char) * 200);
                sprintf(strpipe, "%s %s %s %d %d",option, id, key, min, max);
                write(fd, strpipe, sizeof(strpipe));
                close(fd);
                writelog("USER CONSOLE ADD ALERT RESPONSE SUCCESSFULLY\n");
            }
        }

        else if (strcmp(option, "remove_alert") == 0){
            writelog("USER CONSOLE REMOVE ALERT REQUEST\n");
            //remove uma regra de alerta do sistema
            //verifica o número de argumentos
            if (argc != 3) {
                errorlog("INVALID NUMBER OF ARGUMENTS\n");
                //limpa o buffer
                while ((getchar()) != '\n');
                continue;
            }
            else {
                //envia a mensagem para o dispatcher
                //o dispatcher envia a mensagem para o sensor reader
                //o sensor reader envia a mensagem para o console reader
                //o console reader envia a mensagem para o user console
                //o user console remove a regra de alerta
                scanf("%s",id);
                strpipe = malloc(sizeof(char) * 200);
                sprintf(strpipe, "%s %s",option, id);
                write(fd, strpipe, sizeof(strpipe));
                close(fd);
                writelog("USER CONSOLE REMOVE ALERT RESPONSE SUCCESSFULLY\n");
            }
        }

        else if (strcmp(option, "list_alerts") == 0){
            writelog("USER CONSOLE LIST ALERTS REQUEST\n");
            //lista todas as regras que existem no sistema
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console apresenta a lista de regras de alerta
            write(fd, option, sizeof(option));
            close(fd);
            writelog("USER CONSOLE LIST ALERTS RESPONSE\n");
            }
        
        else{
            errorlog("INVALID OPTION\n");
        }
    }
    free(option);
    free(id);
    free(key);
    //termina o programa
    exit(0);
}
