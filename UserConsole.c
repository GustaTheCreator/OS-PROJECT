//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

// User Console 
// Processo que disponibiliza um menu interativo ao utilizador e que permite enviar comandos de 
// gestão  e  consulta  de  dados  para  o  sistema,  apresentando  o  resultado  dos  mesmos.  Para  além 
// disso, é capaz de receber e apresentar no ecrã qualquer alerta que receba em tempo real. 
 
// Sintaxe do comando a executar na linha de comando: 
// $ user_console {identificador da consola} 
 
// O parâmetro identificador da consola tem de ser um valor inteiro superior a 0. 
 
// Este  processo  deve  disponibilizar  um  menu  onde  o  utilizador  pode  escrever  os  seguintes 
// comandos: 
// ● exit - Sai do User Console 
// ● stats - Apresenta estatísticas referentes aos dados enviados pelos sensores, incluindo 
// os valores máximo e mínimo obtidos até esse momento. 
// ● reset - Limpa todas as estatísticas calculadas até ao momento pelo sistema (relativa a 
// todos os sensores, criados por qualquer User Console) 
// ● sensors - Lista todos os Sensors que enviaram dados ao sistema 
// ● add_alert [id] [chave] [min] [max] - Adiciona uma nova regra de alerta ao 
// sistema 
// ● remove_alert [id] - Remove uma regra de alerta do sistema 
// ● list_alerts - Lista todas as regras de alerta que existem no sistema 
 
// O id de um alerta é um código alfanumérico com um tamanho mínimo de 3 caracteres e máximo 
// de 32 caracteres. Os campos min e max são números inteiros e correspondem ao intervalo de 
// valores aceitável para a chave. Todos os valores menores que o mínimo ou maiores que o máximo 
// geram alertas. Existe um limite máximo do número de alertas que podem estar ativos no sistema 
// (este  limite  é  definido  no  ficheiro  de  configuração).  Sempre  que  houver  uma  tentativa  de 
// adicionar  um  novo  alerta  quando  o  limite  já  foi  atingido,  o  comando  deve  falhar  com  erro.  O 
// comando de adicionar um alerta deve também falhar se o id do novo alerta for igual ao id de um 
// alerta que já existe. 
 
// Exemplo de uma sequência de uso dos comandos: 
// > stats 
// Key   Last   Min   Max   Avg   Count 
// ROOM1_TEMP 15 10 30 14 123 
// ROOM1_CO2 120 100 300 150 10 
// > sensors 
// ID  
// ROOM1S1 
// ROOM1S2 
// > add_alert AL1 ROOM1_TEMP 10 25 
// OK 
// > reset 
// OK 
// > stats 
// Key   Last   Min   Max   Avg   Count 
// > sensors 
// ID  
// > list_alerts 
// ID Key MIN MAX 
// AL1 ROOM1_TEMP 10 25 
// > remove_alert AL1 
// OK 
// > list_alerts 
// ID Key MIN MAX
//
 
// Todos estes comandos (exceto o exit) devem ser enviados para o System Manager através do 
// CONSOLE_PIPE. 
 
// A resposta aos comandos (exceto o exit) devem ser devolvidos à respetiva User Console pelo 
// Worker que processou o pedido e através da fila de mensagens. As notificações dos alertas que 
// ocorreram também devem ser transmitidas pela fila de mensagens, para todos os processos User 
// Console  ativos,  e  a  mensagem  que  dá  conta  do  alerta  deve  ser  impressa  no  terminal 
// imediatamente após ser recebida (mesmo que o utilizador esteja a executar um comando). 
 
// Ao  receber  o  sinal  SIGINT  ou  o  comando  exit,  o  processo  deve  limpar  todos  os  recursos  e 
// terminar. O processo deve terminar (limpando os recursos) se ao tentar escrever para o named 
// pipe a escrita falhar porque este já não existe.

#include "includes.h"
int valido = 0;

int main(int argc, char *argv[]){
    //verifica o número de argumentos
    if (argc != 2) {
        printf("INVALID NUMBER OF ARGUMENTS\n");
        printf("USAGE: ./UserConsole [id]\n");
        exit(1);
    }
    //verifica se o id e um valor inteiro superior a 0
    if (atoi(argv[1]) <= 0){
        printf("INVALID ID\n");
        exit(1);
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
    sensor_value *stats;
    char **sensors;
    alert_list alerts_print;
    char *info = malloc(sizeof(char) * 50);

    //verifica se o pipe existe
    if (access("CONSOLE_PIPE", F_OK) == -1){
        printf("CONSOLE_PIPE DOES NOT EXIST\n");
        exit(1);
    }
    
    //abre o pipe para escrita
    int fd = open("CONSOLE_PIPE", O_WRONLY);
    if((fd == -1)){
        printf("ERROR OPENING CONSOLE_PIPE\n");
        exit(1);
    }

    //verifica se a message queue existe
    if (msgid == -1){
        printf("MESSAGE QUEUE DOES NOT EXIST\n");
        exit(1);
    }

    ///enquanto o pipe não for fechado
    while(fd != -1){

        printf("> ");
        scanf("%s", option);

        if (strcmp(option, "stats") == 0){
            printf("USER CONSOLE STATS REQUEST\n");
            
            //formata a mensagem
            sprintf(info, "USER_CONSOLE#%d#STATS", id_console);
            write(fd, info, sizeof(info));

            //recebe a mensagem da message queue referente à user console
            msgrcv(msgid, &stats, sizeof(sensor_value), id_console, 0);
            int count = 0;
            //conta o número de keys
            while (stats[count].chave!= NULL){
                count++;
            }

            //apresenta as estatisticas
            printf("USER CONSOLE STATS RESPONSE\n");
            printf("KEY        LAST   MIN   MAX   AVG   COUNT\n");
            if (count == 0){
                printf("NO DATA\n");
            }
            else{ //       TODO
                //last é o último valor recebido
                //min é o valor mínimo recebido
                
                //max é o valor máximo recebido
                //avg é a média dos valores recebidos
                //count é o número de valores recebidos

                for (int i = 0; i < count; i++){
                    int last = stats[i].values[stats[i].n_values - 1];
                    int minimo = stats[i].values[0];
                    int maximo = stats[i].values[0];
                    int soma = 0;
                    for (int j = 0; j < stats[i].n_values; j++){
                        if (stats[i].values[j] < minimo){
                            minimo = stats[i].values[j];
                        }
                        if (stats[i].values[j] > maximo){
                            maximo = stats[i].values[j];
                        }
                        soma += stats[i].values[j];
                    }
                    int avg = soma / stats[i].n_values;
                    printf("%s      %d   %d   %d   %d   %d\n", stats[i].chave, last, minimo, maximo, avg, stats[i].n_values); 
                }
            }
            
        }

        else if (strcmp(option, "exit") == 0){
            printf("USER CONSOLE EXIT REQUEST\n");
            close(fd);
            break;
        }

        else if (strcmp(option, "reset") == 0){
            printf("OK\n");
            sprintf(info, "USER_CONSOLE#%d#RESET", id_console);
            write(fd, info, sizeof(info));
        }

        else if (strcmp(option, "sensors") == 0){
            printf("USER CONSOLE SENSORS REQUEST\n");
            sprintf(info, "USER_CONSOLE#%d#SENSORS", id_console);
            write(fd, info, sizeof(info));
            //recebe a mensagem da message queue referente à user console
            //espera enquanto nao recebe a mensagem
            sensors = malloc(sizeof(char*)*c.max_sensors);
            for (int i = 0; i < c.max_sensors; i++){
                sensors[i] = malloc(sizeof(char)*33);
            }
            msgrcv(msgid, &sensors, sizeof(char*)*c.max_sensors, id_console, 0);
            printf("USER CONSOLE SENSORS RESPONSE\n");
            for (int i = 0; i < c.max_sensors; i++){
                if (sensors[i] != NULL){
                    printf("%s\n", sensors[i]);
                }
            }

        }

        else if (strcmp(option, "add_alert") == 0){
            printf("USER CONSOLE ADD ALERT REQUEST\n");
            // adiciona uma nova regra de alerta ao sistema
            // verifica o número de argumentos
            if (argc != 6) {
                printf("INVALID NUMBER OF ARGUMENTS\n");
                printf("USAGE: add_alert [id] [chave] [minimo] [maximo]\n");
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
                    printf("INVALID ID\n");
                    //limpa o buffer
                    while ((getchar()) != '\n');
                    continue;
                }
                scanf("%s",key);
                scanf("%d",&min);
                scanf("%d",&max);
                if(min > max){
                    printf("INVALID MIN AND MAX\n");
                    //limpa o buffer
                    while ((getchar()) != '\n');
                    continue;
                }
                sprintf(info, "USER_CONSOLE#%d#ADD_ALERT#%s#%s#%d#%d", id_console, id, key, min, max);
                write(fd, info, sizeof(info));
                char *resposta = malloc(sizeof(char) * 50);
                msgrcv(msgid, &resposta, sizeof(char) * 50, id_console, 0);
                printf("USER CONSOLE ADD ALERT RESPONSE\n");
                if (strcmp(resposta, "OK") == 0){
                    printf("OK\n");
                }
                else if (strcmp(resposta, "ERROR_ALERTS_EXCEED") == 0){
                    printf("ERROR: NUMBER OF ALERTS EXCEED\n");
                }
                else if (strcmp(resposta, "ERROR_ALREADY_EXISTS") == 0){
                    printf("ERROR: ALERT ALREADY EXISTS\n");
                }
            }
        }

        else if (strcmp(option, "remove_alert") == 0){
            printf("USER CONSOLE REMOVE ALERT REQUEST\n");
            //remove uma regra de alerta do sistema
            //verifica o número de argumentos
            if (argc != 3) {
                printf("INVALID NUMBER OF ARGUMENTS\n");
                //limpa o buffer
                while ((getchar()) != '\n');
                continue;
            }
            else {
                scanf("%s",id);
                sprintf(info, "USER_CONSOLE#%d#REMOVE_ALERT#%s", id_console, id);
                write(fd, info, sizeof(info));
                //recebe a mensagem da message queue referente à user console
                char *resposta = malloc(sizeof(char) * 50);
                msgrcv(msgid, &resposta, sizeof(char) * 50, id_console, 0);
                printf("USER CONSOLE REMOVE ALERT RESPONSE\n");
                if (strcmp(resposta, "ERROR_NOT_EXISTS") == 0){
                    printf("ERROR: ALERT DOES NOT EXIST\n");
                }
                else if (strcmp(resposta, "OK") == 0){
                    printf("OK\n");
                }
            }
        }

        else if (strcmp(option, "list_alerts") == 0){
            printf("USER CONSOLE LIST ALERTS REQUEST\n");
            sprintf(info, "USER_CONSOLE#%d#LIST_ALERTS", id_console);
            write(fd, info, sizeof(info));
            //recebe a mensagem da message queue referente à user console
            alerts_print.count = 0;
            alerts_print.alerts = malloc(sizeof(alert_struct) * c.max_alerts);
            //espera enquanto nao recebe a mensagem
            msgrcv(msgid, &alerts_print, sizeof(alert_list)+c.max_alerts*sizeof(alert_struct), id_console, 0);
            printf("USER CONSOLE LIST ALERTS RESPONSE\n");
            printf("ID       KEY        MIN   MAX\n");
            if (alerts_print.count > 0){
                for(int i = 0; i < alerts_print.count; i++){
                    printf("%s   %s   %d   %d\n", alerts_print.alerts[i].id, alerts_print.alerts[i].chave, alerts_print.alerts[i].min, alerts_print.alerts[i].max);
                }
            }
            else{
                printf("\nNO ALERTS\n");
            }
        }
    }
    if(fd != -1){
        close(fd);
    }
    free(option);
    free(id);
    free(key);
    //termina o programa
    exit(0);
}
