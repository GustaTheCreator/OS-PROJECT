//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

// User Console
// Processo que disponibiliza um menu interativo ao utilizador e que permite enviar comandos de
// gestão e consulta de dados para o sistema, apresentando o resultado dos mesmos. Para além
// disso, é capaz de receber e apresentar no ecrã qualquer alerta que receba em tempo real.
//
// $ user_console {identificador da consola}   (inteiro superior a 0)
//
// Os comandos (exceto o exit) são enviados para o System Manager através do CONSOLE_PIPE.
// As respostas e os alertas chegam pela fila de mensagens.

#include "includes.h"

static volatile sig_atomic_t stop = 0;
static int queue_id; //fila de mensagens
static int id_console;

static void sigint_handler(int signum) {
    (void) signum;
    stop = 1;
}

//thread que recebe as mensagens desta consola e as imprime imediatamente
static void *message_receiver(void *arg) {
    (void) arg;
    msgtext msg;
    while (msgrcv(queue_id, &msg, sizeof(msg.mtext), id_console, 0) != -1) {
        msg.mtext[MSG_SIZE - 1] = '\0';
        printf("%s\n", msg.mtext);
    }
    printf("MESSAGE QUEUE CLOSED\n");
    return NULL;
}

//descarta mensagens que tenham ficado na fila para este id
static void drain_messages(void) {
    msgtext msg;
    while (msgrcv(queue_id, &msg, sizeof(msg.mtext), id_console, IPC_NOWAIT) != -1);
}

static void print_menu(void) {
    printf("WELCOME TO THE USER CONSOLE %d\n", id_console);
    printf("                                     exit - sai do user console\n");
    printf("                                    stats - apresenta estatisticas referentes aos dados enviados pelos sensores\n");
    printf("                                    reset - limpa todas as estatisticas\n");
    printf("                                  sensors - lista todos os sensores\n");
    printf(" add_alert [id] [chave] [minimo] [maximo] - adiciona um alerta\n");
    printf("                        remove_alert [id] - remove um alerta\n");
    printf("                              list_alerts - lista os alertas\n\n");
}

//converte a linha escrita no registo a enviar; false se o comando for inválido
static bool build_request(char **args, int n, char *info) {
    const char *simple[][2] = {
        {"stats", "STATS"}, {"reset", "RESET"}, {"sensors", "SENSORS"}, {"list_alerts", "LIST_ALERTS"}
    };
    for (int i = 0; i < 4; i++) {
        if (strcmp(args[0], simple[i][0]) == 0 && n == 1) {
            snprintf(info, RECORD_SIZE, "USER_CONSOLE#%d#%s", id_console, simple[i][1]);
            return true;
        }
    }
    if (strcmp(args[0], "add_alert") == 0 && n == 5) {
        int min, max;
        if (valid_name(args[1], false) && valid_name(args[2], true) &&
            parse_int(args[3], &min) && parse_int(args[4], &max) && min <= max) {
            snprintf(info, RECORD_SIZE, "USER_CONSOLE#%d#ADD_ALERT#%s#%s#%d#%d",
                     id_console, args[1], args[2], min, max);
            return true;
        }
    }
    if (strcmp(args[0], "remove_alert") == 0 && n == 2 && valid_name(args[1], false)) {
        snprintf(info, RECORD_SIZE, "USER_CONSOLE#%d#REMOVE_ALERT#%s", id_console, args[1]);
        return true;
    }
    return false;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("INVALID NUMBER OF ARGUMENTS\n");
        printf("USAGE: ./user_console [id]\n");
        exit(1);
    }
    if (!parse_int(argv[1], &id_console) || id_console <= 0) {
        printf("INVALID ID\n");
        exit(1);
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    ignore_unspecified_signals();
    signal(SIGTSTP, SIG_IGN);

    int fd = open("CONSOLE_PIPE", O_WRONLY | O_NONBLOCK); //falha se o sistema não estiver a correr
    if (fd == -1) {
        printf("ERROR OPENING CONSOLE_PIPE\n");
        exit(1);
    }
    fcntl(fd, F_SETFL, O_WRONLY);

    queue_id = msgget(ftok(MSG_KEY_PATH, MSG_KEY_ID), 0);
    if (queue_id == -1) {
        printf("ERROR OPENING MESSAGE QUEUE\n");
        close(fd);
        exit(1);
    }
    drain_messages();

    //SIGINT sem SA_RESTART para interromper o fgets, e só na thread principal
    struct sigaction sa = {0};
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = sigint_handler;
    sigaction(SIGINT, &sa, NULL);

    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    pthread_t receiver;
    if (pthread_create(&receiver, NULL, message_receiver, NULL) != 0) {
        printf("ERROR CREATING THREAD\n");
        close(fd);
        exit(1);
    }
    pthread_sigmask(SIG_UNBLOCK, &set, NULL);

    print_menu();
    int status = 0;
    char line[256];
    while (!stop && fgets(line, sizeof(line), stdin) != NULL) {
        char *args[6];
        int n = 0;
        for (char *t = strtok(line, " \t\r\n"); t != NULL && n < 6; t = strtok(NULL, " \t\r\n")) {
            args[n++] = t;
        }
        if (n == 0) {
            continue;
        }
        if (strcmp(args[0], "exit") == 0 && n == 1) {
            break;
        }
        char info[RECORD_SIZE] = {0};
        if (!build_request(args, n, info)) {
            printf("INVALID COMMAND\n");
            continue;
        }
#ifdef DEBUG
        printf("DEBUG: SENDING %s\n", info);
#endif
        if (write(fd, info, sizeof(info)) != (ssize_t) sizeof(info)) {
            printf("ERROR WRITING TO CONSOLE_PIPE\n");
            status = 1;
            break;
        }
    }

    pthread_cancel(receiver);
    pthread_join(receiver, NULL);
    drain_messages();
    close(fd);
    printf("USER CONSOLE %d CLOSING\n", id_console);
    return status;
}
