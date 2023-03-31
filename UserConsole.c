//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

int main(int argc, char *argv[]){
    //verifica o número de argumentos
    if (argc != 2) {
        printf("Número de argumentos inválido\n");
        exit(1);
    }

    //menu com as opções do utilizador
    //exit - sai do user console
    //stats - apresenta estatisticas referentes aos dados enviados pelos sensores
    //reset - limpa todas as estatisticas calculadas até ao momento pelo sistema (relativa a todos os sensores, criados por qualquer user console)
    //sensors - lista todos os sensors que eniaram dados ao sistema
    //add_alert [id] [chave] [minimo] [maximo] - adiciona uma nova regra de alerta ao sistema
    //remove_alert [id] - remove uma regra de alerta do sistema
    //list_alerts - lista todas as regras que existem no sistema
    printf("exit - sai do user console\n");
    printf("stats - apresenta estatisticas referentes aos dados enviados pelos sensores\n");
    printf("reset - limpa todas as estatisticas calculadas até ao momento pelo sistema (relativa a todos os sensores, criados por qualquer user console)\n");
    printf("sensors - lista todos os sensors que eniaram dados ao sistema\n");
    printf("add_alert [id] [chave] [minimo] [maximo] - adiciona uma nova regra de alerta ao sistema\n");
    printf("remove_alert [id] - remove uma regra de alerta do sistema\n");
    printf("list_alerts - lista todas as regras que existem no sistema\n\n");
    char *option = malloc(sizeof(char) * 20);

    //o id de um alerto é um código alfanuméiro com um tamanho mínimo de 3 caracteres e máximo de 32 caracteres
    //os campos min e max são números inteiros e correspondem ao intervalo de valores aceitável para a chave
    char *id = malloc(sizeof(char) * 32);
    char *key = malloc(sizeof(char) * 32);
    int min, max;
    while(strcmp(option, "exit") != 0){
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
            //o user console apresenta a lista de sensores7
            printf("Lista de sensores\n");
        }
        else if (strcmp(option, "add_alert") == 0){
            //adiciona uma nova regra de alerta ao sistema
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console adiciona a regra de alerta
            scanf("%s",id);
            scanf("%s",key);
            scanf("%d",&min);
            scanf("%d",&max);
            
            printf("Regra de alerta adicionada com sucesso\n");
        }
        else if (strcmp(option, "remove_alert") == 0){
            //remove uma regra de alerta do sistema
            //envia a mensagem para o dispatcher
            //o dispatcher envia a mensagem para o sensor reader
            //o sensor reader envia a mensagem para o console reader
            //o console reader envia a mensagem para o user console
            //o user console remove a regra de alerta
            scanf("%s",id);
            printf("Regra de alerta removida com sucesso\n");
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
    return 0;
}