//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

int main(int argc, char *argv[]){
    //verifica o número de argumentos
    if (argc != 2) {
        printf("Número de argumentos inválido\n");
        exit(1);
    }
    printf("\n                                     exit - sai do user console\n");
    printf("                                    stats - apresenta estatisticas referentes aos dados enviados pelos sensores\n");
    printf("                                    reset - limpa todas as estatisticas\n");
    printf("                                  sensors - lista todos os sensores\n");
    printf(" add_alert [id] [chave] [minimo] [maximo] - adiciona um alerta\n");
    printf("                        remove_alert [id] - remove uma alerta\n");
    printf("                              list_alerts - lista os alertas\n\n");
    char *option = malloc(sizeof(char) * 20);

    //o id de um alerto é um código alfanuméiro com um tamanho mínimo de 3 caracteres e máximo de 32 caracteres
    //os campos min e max são números inteiros e correspondem ao intervalo de valores aceitável para a chave
    char *id = malloc(sizeof(char) * 32);
    char *key = malloc(sizeof(char) * 32);
    int min, max;
    while(1){
        printf("> ");
        scanf("%s", option);
        if (strcmp(option, "stats") == 0){
            //apresenta estatisticas referentes aos dados enviados pelos sensores
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console apresenta as estatisticas
            printf("Estatisticas\n");
        }
        else if (strcmp(option, "exit") == 0){
            break;
        }
        else if (strcmp(option, "reset") == 0){
            //limpa todas as estatisticas calculadas até ao momento pelo sistema (relativa a todos os sensores, criados por qualquer user console)
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console limpa as estatisticas
            printf("Estatisticas limpas com sucesso\n");
        }
        else if (strcmp(option, "sensors") == 0){
            //lista todos os sensors que eniaram dados ao sistema
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console apresenta a lista de sensores
            printf("Lista de sensores\n");
        }
        else if (strcmp(option, "add_alert") == 0){
            // adiciona uma nova regra de alerta ao sistema
            // verifica o número de argumentos
            if (argc != 6) {
                printf("Número de argumentos inválido\n");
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
                    printf("O id deve ter entre 3 e 32 caracteres\n");
                    //limpa o buffer
                    while ((getchar()) != '\n');
                    continue;
                }
                scanf("%s",key);
                scanf("%d",&min);
                scanf("%d",&max);
                if(min > max){
                    printf("O valor minimo deve ser menor que o valor maximo\n");
                    //limpa o buffer
                    while ((getchar()) != '\n');
                    continue;
                }
                printf("Regra de alerta adicionada com sucesso\n");
            }
        }
        else if (strcmp(option, "remove_alert") == 0){
            //remove uma regra de alerta do sistema
            //verifica o número de argumentos
            if (argc != 3) {
                printf("Número de argumentos inválido\n");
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
                printf("Regra de alerta removida com sucesso\n");
            }
        }
        else if (strcmp(option, "list_alerts") == 0){
            //lista todas as regras que existem no sistema
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console apresenta a lista de regras de alerta
            printf("Lista de regras de alerta\n");
        }
        else{
            printf("Opção inválida\n");
        }
    }
    free(option);
    free(id);
    free(key);
    //termina o programa
    exit(0);
}