//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

static volatile sig_atomic_t stop = 0;
static volatile sig_atomic_t report = 0;
static int messages_sent = 0;

//signal handler para SIGINT : termina o sensor
static void sigint_handler_sensor(int signum) {
    (void) signum;
    stop = 1;
}

//signal handler para SIGTSTP : apresenta o numero de mensagens enviadas
static void sigstp_handler_sensor(int signum) {
    (void) signum;
    report = 1;
}

static void print_report(void) {
    if (report) {
        report = 0;
        printf("\nMESSAGES SENT: %d\n", messages_sent);
    }
}

static void invalid(const char *msg) {
    printf("%s\n", msg);
    exit(1);
}

//$ sensor {identificador do sensor} {intervalo entre envios em segundos(>=0)} {chave} {valor inteiro mínimo a ser enviado} {valor inteiro máximo a ser enviado}

int main(int argc, char *argv[]) {
    if (argc != 6) {
        printf("INVALID NUMBER OF ARGUMENTS\n");
        invalid("USAGE: ./sensor {id} {intervalo de envios} {key} {valor min} {valor max}");
    }
    setvbuf(stdout, NULL, _IOLBF, 0);

    const char *id = argv[1];
    const char *chave = argv[3];
    int segundos, minimo, maximo;
    if (!valid_name(id, false) || strcmp(id, "USER_CONSOLE") == 0) {
        invalid("INVALID SENSOR");
    }
    if (!parse_int(argv[2], &segundos) || segundos < 0) {
        invalid("INVALID INTERVAL");
    }
    if (!valid_name(chave, true)) {
        invalid("INVALID KEY");
    }
    if (!parse_int(argv[4], &minimo) || !parse_int(argv[5], &maximo) || minimo >= maximo) {
        invalid("INVALID MIN AND MAX VALUES");
    }

    struct sigaction sa = {0};
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = sigint_handler_sensor;
    sigaction(SIGINT, &sa, NULL);
    sa.sa_handler = sigstp_handler_sensor;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTSTP, &sa, NULL);
    ignore_unspecified_signals(); //inclui SIGPIPE: a falha de escrita vem no retorno

    int fd = open("SENSOR_PIPE", O_WRONLY | O_NONBLOCK); //falha se o sistema não estiver a correr
    if (fd == -1) {
        invalid("CANNOT OPEN SENSOR_PIPE FOR WRITING");
    }
    fcntl(fd, F_SETFL, O_WRONLY);

    printf("SENSOR STARTING\n");
    srand((unsigned) (time(NULL) ^ getpid()));
    int status = 0;

    while (!stop) {
        int valor = (int) (minimo + rand() % ((long long) maximo - minimo + 1));
        char info[RECORD_SIZE] = {0};
        snprintf(info, sizeof(info), "%s#%s#%d", id, chave, valor);

        if (write(fd, info, sizeof(info)) != (ssize_t) sizeof(info)) {
            if (!stop) {
                printf("ERROR WRITING TO SENSOR_PIPE\n");
                status = 1;
            }
            break;
        }
        printf("Value: %d\n", valor);
#ifdef DEBUG
        printf("DEBUG: SENT %s\n", info);
#endif
        messages_sent++;

        unsigned left = (unsigned) segundos;
        do {
            if (left > 0 && !stop) {
                left = sleep(left);
            }
            print_report();
        } while (left > 0 && !stop);
    }

    printf("\nSENSOR STOPPING\n");
    close(fd);
    return status;
}
