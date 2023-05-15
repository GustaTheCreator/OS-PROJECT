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

    //verifica se o pipe existe
    if (access("CONSOLE_PIPE", F_OK) == -1){
        printf("CONSOLE_PIPE DOES NOT EXIST\n");
        exit(0);
    }
    
    //abre o pipe para escrita
    int fd = open("CONSOLE_PIPE", O_WRONLY);
    if((fd == -1)){
        printf("ERROR OPENING CONSOLE_PIPE\n");
        exit(0);
    }

    msgkey = ftok("/tmp", 'a');

    // Create the message queue
    msgid = msgget(msgkey, IPC_CREAT | 0666);
    if (msgid == -1) {
        printf("ERROR CREATING MESSAGE QUEUE\n");
        exit(1);
    }

    msg_console.mtype = atoi(argv[1]);

    //cria a thread que vai receber as mensagens
    thread_flag = 0;
    pthread_create(&thread_message, NULL, (void *) message_reciever, NULL);


    id_console = atoi(argv[1]);

    printf("WELCOME TO THE USER CONSOLE %d\n", id_console);
    printf("                                     exit - sai do user console\n");
    printf("                                    stats - apresenta estatisticas referentes aos dados enviados pelos sensores\n");
    printf("                                    reset - limpa todas as estatisticas\n");
    printf("                                  sensors - lista todos os sensores\n");
    printf(" add_alert [id] [chave] [minimo] [maximo] - adiciona um alerta\n");
    printf("                        remove_alert [id] - remove uma alerta\n");
    printf("                              list_alerts - lista os alertas\n\n");
    char *option = malloc(sizeof(char) * 20);
    char *command = malloc(sizeof(char) * 40);
    //o id de um alerto é um código alfanuméiro com um tamanho mínimo de 3 caracteres e máximo de 32 caracteres
    //os campos min e max são números inteiros e correspondem ao intervalo de valores aceitável para a chave
    char *id = malloc(sizeof(char) * 33);
    char *key = malloc(sizeof(char) * 33);
    int min = 0, max = 1;
    char info[100];
    ///enquanto o pipe não for fechado
    while(1){
        printf("> ");
        argumentos = 0;
        fgets(command, 40, stdin);
        command[strcspn(command, "\n")] = '\0';
        option = strtok(command, " ");
        

        if (strcmp(option, "stats") == 0){
            while (option != NULL)
            {
                option = strtok(NULL, " ");
                argumentos++;
            }
            if (argumentos != 1){
                printf("INVALID NUMBER OF ARGUMENTS FOR STATS\n");
                continue;
            }
            printf("USER CONSOLE STATS REQUEST\n");
            //formata a mensagem
            sprintf(info, "USER_CONSOLE#%d#STATS", id_console);
            write(fd, info, sizeof(info));
            printf("KEY  LAST   MIN   MAX   AVG   COUNT\n");
        }

        else if (strcmp(option, "exit") == 0){
            while (option != NULL)
            {
                option = strtok(NULL, " ");
                argumentos++;
            }
            if (argumentos != 1){
                printf("INVALID NUMBER OF ARGUMENTS FOR EXIT\n");
                continue;
            }
            printf("USER CONSOLE EXIT REQUEST\n");
            thread_flag = 1;
            break;
        }

        else if (strcmp(option, "reset") == 0){
            while (option != NULL)
            {
                option = strtok(NULL, " ");
                argumentos++;
            }
            if (argumentos != 1){
                printf("INVALID NUMBER OF ARGUMENTS FOR RESET\n");
                continue;
            }
            sprintf(info, "USER_CONSOLE#%d#RESET", id_console);
            write(fd, info, sizeof(info));
        }

        else if (strcmp(option, "sensors") == 0){
            while (option != NULL)
            {
                option = strtok(NULL, " ");
                argumentos++;
            }
            if (argumentos != 1){
                printf("INVALID NUMBER OF ARGUMENTS FOR SENSORS\n");
                continue;
            }
            printf("USER CONSOLE SENSORS REQUEST\n");
            printf("ID\n");
            sprintf(info, "USER_CONSOLE#%d#SENSORS", id_console);
            write(fd, info, sizeof(info));
        }

        else if (strcmp(option, "add_alert") == 0){
            // adiciona uma nova regra de alerta ao sistema
            // verifica o número de argumentos
            //add_alert [id] [chave] [minimo] [maximo]
            while (option != NULL){
                option = strtok(NULL, " ");
                if (option != NULL){
                    if (argumentos == 0){
                        strcpy(id, option);
                    }
                    else if (argumentos == 1){
                        strcpy(key, option);
                    }
                    else if (argumentos == 2){
                        min = atoi(option);
                    }
                    else if (argumentos == 3){
                        max = atoi(option);
                    }
                }
                argumentos++;
            }
            if (argumentos != 5){
                printf("INVALID NUMBER OF ARGUMENTS FOR ADD ALERT\n");
                printf("USAGE: add_alert [id] [chave] [minimo] [maximo]\n");
                continue;
            }
            printf("USER CONSOLE ADD ALERT REQUEST\n");
            sprintf(info, "USER_CONSOLE#%d#ADD_ALERT#%s#%s#%d#%d", id_console, id, key, min, max);
            write(fd, info, sizeof(info));
        
        }

        else if (strcmp(option, "remove_alert") == 0){
            printf("USER CONSOLE REMOVE ALERT REQUEST\n");
            //remove uma regra de alerta do sistema
            //verifica o número de argumentos
            //remove_alert [id]
            while (option != NULL){
                option = strtok(NULL, " ");
                if (option != NULL){
                    if (argumentos == 0){
                        strcpy(id, option);
                    }
                }
                 argumentos++;
            }
            if (argumentos != 2){
                printf("INVALID NUMBER OF ARGUMENTS FOR REMOVE ALERT\n");
                printf("USAGE: remove_alert [id]\n");
                continue;
            }
            sprintf(info, "USER_CONSOLE#%d#REMOVE_ALERT#%s", id_console, id);
            write(fd, info, sizeof(info));
            //recebe a mensagem da message queue referente à user console
        }

        else if (strcmp(option, "list_alerts") == 0){
            while (option != NULL)
            {
                option = strtok(NULL, " ");
                argumentos++;
            }
            if (argumentos != 1){
                printf("INVALID NUMBER OF ARGUMENTS FOR LIST_ALERTS\n");
                continue;
            }
            printf("USER CONSOLE LIST ALERTS REQUEST\n");
            sprintf(info, "USER_CONSOLE#%d#LIST_ALERTS", id_console);
            write(fd, info, sizeof(info));
            //recebe a mensagem da message queue referente à user console
            printf("USER CONSOLE LIST ALERTS RESPONSE\n");
            printf("ID       KEY        MIN   MAX\n");
        }
    }
    //espera pela thread
    thread_flag = 1;
    pthread_join(thread_message, NULL);
    pthread_cancel(thread_message);
    free(option);
    free(id);
    free(key);
    //termina o programa
    exit(0);
}

//função que recebe as mensagens da message queue, para fazer uma thread
void message_reciever(){
    //verifica se a message queue existe
    //recebe a mensagem da message queue referente à user console
    //dá print à mensagem recebida
    while(thread_flag == 0){
        if (msgrcv(msgid, &msg_console, sizeof(msgtext)-sizeof(long), 0, 0) == -1){
            printf("ERROR RECEIVING MESSAGE\n");
            exit(1);
        }
        printf("%s\n\n", msg_console.mtext);
        printf(">");
    }
    pthread_exit(NULL);
    exit(0);
}
