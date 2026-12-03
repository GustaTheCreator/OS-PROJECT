//OS project by Luís Henriques e Gustavo Alves
//DEI/FCTUC 2022/2023

#include "includes.h"

//acima deste número de mensagens na fila, um alerta novo substitui o mais antigo da
//mesma consola, para que consolas já fechadas não encham a fila
#define ALERT_BACKLOG 50

void writelog(const char *fmt, ...) {
    char msg[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    char time_str[9];
    time_t now = time(NULL);
    struct tm info;
    strftime(time_str, sizeof(time_str), "%H:%M:%S", localtime_r(&now, &info));

    //uma thread cancelada a meio da escrita deixaria o mutex bloqueado
    int state;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &state);
    if (shm != NULL) {
        pthread_mutex_lock(&shm->mutex_log);
    }
    printf("%s %s\n", time_str, msg);
    fflush(stdout);
    if (log_file != NULL) {
        fprintf(log_file, "%s %s\n", time_str, msg);
        fflush(log_file);
    }
    if (shm != NULL) {
        pthread_mutex_unlock(&shm->mutex_log);
    }
    pthread_setcancelstate(state, NULL);
}

void errorlog(const char *msg) {
    writelog("ERROR: %s", msg);
}

//------------------------------------------------------------------- WORKER

static volatile sig_atomic_t reply_expired;

static void handle_reply_timeout(int signum) {
    (void) signum;
    reply_expired = 1;
}

//resposta a uma consola através da message queue; se a fila ficar cheia durante
//REPLY_TIMEOUT segundos, a consola deixou de ler: as suas mensagens são removidas
static bool reply(int console_id, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static bool reply(int console_id, const char *fmt, ...) {
    msgtext resposta;
    resposta.mtype = console_id;
    va_list args;
    va_start(args, fmt);
    vsnprintf(resposta.mtext, sizeof(resposta.mtext), fmt, args);
    va_end(args);

    reply_expired = 0;
    alarm(REPLY_TIMEOUT);
    int result;
    do {
        result = msgsnd(msgid, &resposta, sizeof(resposta.mtext), 0);
    } while (result == -1 && errno == EINTR && !reply_expired);
    alarm(0);
    if (result == -1) {
        writelog("ERROR: USER CONSOLE %d IS NOT RECEIVING, REPLY DISCARDED", console_id);
        msgtext old;
        while (msgrcv(msgid, &old, sizeof(old.mtext), console_id, IPC_NOWAIT) != -1);
        return false;
    }
    return true;
}

//copia uma zona da memória partilhada para responder sem segurar o mutex
static void *snapshot(const void *src, const int *count, size_t item, int *n) {
    pthread_mutex_lock(&shm->shm_mutex);
    *n = *count;
    void *copy = malloc(*n * item + 1);
    if (copy != NULL) {
        memcpy(copy, src, *n * item);
    } else {
        *n = 0;
    }
    pthread_mutex_unlock(&shm->shm_mutex);
    return copy;
}

static void cmd_stats(int console_id) {
    int n;
    sensor_value *keys = snapshot(shm->keys, &shm->n_keys, sizeof(sensor_value), &n);
    bool ok = reply(console_id, "Key Last Min Max Avg Count");
    for (int i = 0; ok && i < n; i++) {
        ok = reply(console_id, "%s %d %d %d %.2f %d", keys[i].chave, keys[i].last,
                   keys[i].min, keys[i].max, keys[i].avg, keys[i].n_values);
    }
    free(keys);
}

static void cmd_sensors(int console_id) {
    int n;
    char (*ids)[NAME_SIZE] = snapshot(shm->sensor_ids, &shm->n_sensors, NAME_SIZE, &n);
    bool ok = reply(console_id, "ID");
    for (int i = 0; ok && i < n; i++) {
        ok = reply(console_id, "%s", ids[i]);
    }
    free(ids);
}

static void cmd_list_alerts(int console_id) {
    int n;
    alert_struct *alerts = snapshot(shm->alerts, &shm->n_alerts, sizeof(alert_struct), &n);
    bool ok = reply(console_id, "ID Key MIN MAX");
    for (int i = 0; ok && i < n; i++) {
        ok = reply(console_id, "%s %s %d %d", alerts[i].alert_id, alerts[i].chave,
                   alerts[i].min, alerts[i].max);
    }
    free(alerts);
}

static void cmd_reset(int console_id) {
    pthread_mutex_lock(&shm->shm_mutex);
    shm->n_keys = 0;
    shm->n_sensors = 0;
    pthread_cond_broadcast(&shm->shm_cond_checked); //as chaves por verificar desapareceram
    pthread_mutex_unlock(&shm->shm_mutex);
    reply(console_id, "OK");
}

//devolve o índice do alerta ou -1 (chamar com shm_mutex bloqueado)
static int find_alert(const char *id) {
    for (int i = 0; i < shm->n_alerts; i++) {
        if (strcmp(shm->alerts[i].alert_id, id) == 0) {
            return i;
        }
    }
    return -1;
}

static void cmd_add_alert(const alert_struct *alert) {
    const char *error = NULL;
    pthread_mutex_lock(&shm->shm_mutex);
    if (find_alert(alert->alert_id) != -1) {
        error = "ALERT ALREADY EXISTS";
    } else if (shm->n_alerts >= c.max_alerts) {
        error = "MAX ALERTS REACHED";
    } else {
        shm->alerts[shm->n_alerts++] = *alert;
    }
    pthread_mutex_unlock(&shm->shm_mutex);
    if (error != NULL) {
        writelog("ADD ALERT %s FAILED: %s", alert->alert_id, error);
        reply(alert->console_id, "ERROR: %s", error);
    } else {
        reply(alert->console_id, "OK");
    }
}

static void cmd_remove_alert(int console_id, const char *id) {
    pthread_mutex_lock(&shm->shm_mutex);
    int i = find_alert(id);
    if (i != -1) {
        shm->n_alerts--;
        memmove(&shm->alerts[i], &shm->alerts[i + 1],
                (shm->n_alerts - i) * sizeof(alert_struct));
    }
    pthread_mutex_unlock(&shm->shm_mutex);
    if (i == -1) {
        writelog("REMOVE ALERT %s FAILED: DOES NOT EXIST", id);
        reply(console_id, "ERROR: ALERT DOES NOT EXIST");
    } else {
        reply(console_id, "OK");
    }
}

//formato: "USER_CONSOLE#ID#COMANDO[#args]"
static bool process_command(const char *msg) {
    int console_id;
    char command[16];
    alert_struct alert;
    if (sscanf(msg, "USER_CONSOLE#%d#%15[^#]", &console_id, command) != 2 || console_id <= 0) {
        return false;
    }
    if (strcmp(command, "STATS") == 0) {
        cmd_stats(console_id);
    } else if (strcmp(command, "SENSORS") == 0) {
        cmd_sensors(console_id);
    } else if (strcmp(command, "LIST_ALERTS") == 0) {
        cmd_list_alerts(console_id);
    } else if (strcmp(command, "RESET") == 0) {
        cmd_reset(console_id);
    } else if (strcmp(command, "ADD_ALERT") == 0 &&
               sscanf(msg, "USER_CONSOLE#%*d#ADD_ALERT#%32[^#]#%32[^#]#%d#%d",
                      alert.alert_id, alert.chave, &alert.min, &alert.max) == 4) {
        alert.console_id = console_id;
        cmd_add_alert(&alert);
    } else if (strcmp(command, "REMOVE_ALERT") == 0 &&
               sscanf(msg, "USER_CONSOLE#%*d#REMOVE_ALERT#%32[^#]", alert.alert_id) == 1) {
        cmd_remove_alert(console_id, alert.alert_id);
    } else {
        return false;
    }
    return true;
}

//devolve o índice da chave ou n_keys (chamar com shm_mutex bloqueado)
static int find_key(const char *chave) {
    int i = 0;
    while (i < shm->n_keys && strcmp(shm->keys[i].chave, chave) != 0) {
        i++;
    }
    return i;
}

//atualiza as estatísticas de uma chave (chamar com shm_mutex bloqueado)
static void update_key(const char *chave, int value) {
    //só substitui um valor depois de o Alerts Watcher o verificar: nenhum alerta se perde
    int i = find_key(chave);
    while (i < shm->n_keys && shm->keys[i].pending) {
        pthread_cond_wait(&shm->shm_cond_checked, &shm->shm_mutex);
        i = find_key(chave);
    }
    if (i == shm->n_keys) {
        if (shm->n_keys >= c.max_keys) {
            writelog("MAX NUMBER OF KEYS REACHED, %s DISCARDED", chave);
            return;
        }
        memset(&shm->keys[i], 0, sizeof(sensor_value));
        strcpy(shm->keys[i].chave, chave);
        shm->keys[i].min = shm->keys[i].max = value;
        shm->n_keys++;
    }
    sensor_value *k = &shm->keys[i];
    k->last = value;
    if (value < k->min) {
        k->min = value;
    }
    if (value > k->max) {
        k->max = value;
    }
    k->n_values++;
    k->avg += (value - k->avg) / k->n_values;
    k->pending = 1;
    pthread_cond_signal(&shm->shm_cond_alert);
}

static void add_sensor(const char *id) {
    for (int i = 0; i < shm->n_sensors; i++) {
        if (strcmp(shm->sensor_ids[i], id) == 0) {
            return;
        }
    }
    if (shm->n_sensors >= c.max_sensors) {
        writelog("MAX NUMBER OF SENSORS REACHED, %s NOT LISTED", id);
        return;
    }
    strcpy(shm->sensor_ids[shm->n_sensors++], id);
}

//formato: "SENSOR_ID#CHAVE#VALOR"
static bool process_sensor(const char *msg) {
    char id[NAME_SIZE], chave[NAME_SIZE];
    int value;
    if (sscanf(msg, "%32[^#]#%32[^#]#%d", id, chave, &value) != 3) {
        return false;
    }
    pthread_mutex_lock(&shm->shm_mutex);
    update_key(chave, value);
    add_sensor(id);
    pthread_mutex_unlock(&shm->shm_mutex);
    return true;
}

void worker_func(worker_struct *worker) {
    char msg[RECORD_SIZE], task[RECORD_SIZE];
    //sem SA_RESTART, para o alarme interromper um msgsnd bloqueado
    struct sigaction sa = {0};
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = handle_reply_timeout;
    sigaction(SIGALRM, &sa, NULL);
    writelog("WORKER %d READY", worker->id);
    //o EOF do pipe indica o fim do sistema
    while (read_record(worker->readfd, msg)) {
        bool ok = strncmp(msg, "USER_CONSOLE#", 13) == 0 ? process_command(msg)
                                                         : process_sensor(msg);
        describe_record(msg, task, sizeof(task));
        if (ok) {
            writelog("WORKER%d: %s PROCESSING COMPLETED", worker->id, task);
        } else {
            writelog("WORKER%d: WRONG COMMAND => %s", worker->id, msg);
        }
        pthread_mutex_lock(&shm->shm_mutex_worker);
        worker->status = 0;
        pthread_mutex_unlock(&shm->shm_mutex_worker);
        writelog("WORKER %d FREE", worker->id);
        sem_post(&shm->free_workers);
    }
    writelog("WORKER %d CLOSING", worker->id);
}

//------------------------------------------------------------ ALERTS WATCHER

//chamar com shm_mutex bloqueado
static void check_alerts(const sensor_value *k) {
    for (int i = 0; i < shm->n_alerts; i++) {
        const alert_struct *a = &shm->alerts[i];
        if (strcmp(a->chave, k->chave) != 0 ||
            (k->last >= a->min && k->last <= a->max)) {
            continue;
        }
        msgtext alerta;
        alerta.mtype = a->console_id; //só a consola que criou o alerta o recebe
        snprintf(alerta.mtext, sizeof(alerta.mtext), "ALERT %s (%s %d TO %d) TRIGGERED",
                 a->alert_id, a->chave, a->min, a->max);
        writelog("%s", alerta.mtext);
        //ponytail: com a fila cheia descarta-se a mensagem mais antiga desta consola, o que
        //limita consolas já fechadas; numa consola viva muito atrasada pode ser uma resposta.
        struct msqid_ds info;
        if (msgctl(msgid, IPC_STAT, &info) == 0 && info.msg_qnum >= ALERT_BACKLOG) {
            msgtext old;
            msgrcv(msgid, &old, sizeof(old.mtext), a->console_id, IPC_NOWAIT);
        }
        if (msgsnd(msgid, &alerta, sizeof(alerta.mtext), IPC_NOWAIT) == -1) {
            writelog("ALERT %s NOT DELIVERED: MESSAGE QUEUE BUSY", a->alert_id);
        }
    }
}

void alertswatcher(void) {
    pthread_mutex_lock(&shm->shm_mutex);
    while (true) {
        bool found = false;
        for (int i = 0; i < shm->n_keys; i++) {
            if (shm->keys[i].pending) {
                check_alerts(&shm->keys[i]);
                shm->keys[i].pending = 0;
                found = true;
            }
        }
        if (found) {
            pthread_cond_broadcast(&shm->shm_cond_checked);
        } else {
            if (shm->closing) {
                break;
            }
            pthread_cond_wait(&shm->shm_cond_alert, &shm->shm_mutex);
        }
    }
    pthread_mutex_unlock(&shm->shm_mutex);
    writelog("ALERTS WATCHER CLOSING");
}

//------------------------------------------------------------------ THREADS

static void unlock_mutex(void *mutex) {
    pthread_mutex_unlock(mutex);
}

static void push(ring *r, const char *record) {
    memcpy(r->item[(r->head + r->count) % q.size], record, RECORD_SIZE);
    r->count++;
}

static void pop(ring *r, char *record) {
    memcpy(record, r->item[r->head], RECORD_SIZE);
    r->head = (r->head + 1) % q.size;
    r->count--;
}

static bool queue_full(void) {
    return q.console.count + q.sensor.count >= q.size;
}

//um erro fatal numa thread termina o sistema pelo caminho normal
static void *thread_failed(const char *msg) {
    errorlog(msg);
    kill(getpid(), SIGINT);
    return NULL;
}

//bloqueia enquanto a fila estiver cheia
void *ConsoleReader(void *arg) {
    (void) arg;
    char record[RECORD_SIZE];
    while (read_record(fdConsole, record)) {
        DEBUG_PRINT("CONSOLE READER RECEIVED %s", record);
        pthread_mutex_lock(&q.mutex);
        pthread_cleanup_push(unlock_mutex, &q.mutex);
        while (queue_full()) {
            pthread_cond_wait(&q.not_full, &q.mutex);
        }
        push(&q.console, record);
        pthread_cond_signal(&q.not_empty);
        pthread_cleanup_pop(1);
    }
    return thread_failed("READING FROM CONSOLE PIPE");
}

//descarta o pedido se a fila estiver cheia
void *SensorReader(void *arg) {
    (void) arg;
    char record[RECORD_SIZE];
    while (read_record(fdSensor, record)) {
        DEBUG_PRINT("SENSOR READER RECEIVED %s", record);
        pthread_mutex_lock(&q.mutex);
        bool full = queue_full();
        if (!full) {
            push(&q.sensor, record);
            pthread_cond_signal(&q.not_empty);
        }
        pthread_mutex_unlock(&q.mutex);
        if (full) {
            writelog("QUEUE IS FULL, DISCARDED => %s", record);
        }
    }
    return thread_failed("READING FROM SENSOR PIPE");
}

static void send_to_worker(const char *record) {
    worker_struct *worker = NULL;
    pthread_mutex_lock(&shm->shm_mutex_worker);
    for (int i = 0; i < c.n_workers && worker == NULL; i++) {
        if (shm->workers[i].status == 0) {
            worker = &shm->workers[i];
            worker->status = 1;
        }
    }
    pthread_mutex_unlock(&shm->shm_mutex_worker);
    if (worker == NULL) { //impossível: o semáforo garante um worker livre
        errorlog("NO FREE WORKER");
        return;
    }
    char task[RECORD_SIZE];
    describe_record(record, task, sizeof(task));
    writelog("DISPATCHER: %s SENT FOR PROCESSING ON WORKER %d", task, worker->id);
    writelog("WORKER %d BUSY", worker->id);
    if (write(worker->writefd, record, RECORD_SIZE) != RECORD_SIZE) {
        errorlog("WRITING TO WORKER PIPE");
    }
}

void *Dispatcher(void *arg) {
    (void) arg;
    char record[RECORD_SIZE];
    while (true) {
        pthread_mutex_lock(&q.mutex);
        pthread_cleanup_push(unlock_mutex, &q.mutex);
        while (q.console.count + q.sensor.count == 0) {
            pthread_cond_wait(&q.not_empty, &q.mutex);
        }
        pthread_cleanup_pop(1);

        //só retira da fila quando há um worker livre: a prioridade é decidida nesse momento
        while (sem_wait(&shm->free_workers) == -1 && errno == EINTR);

        //retirar e entregar não pode ser interrompido a meio
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, NULL);
        pthread_mutex_lock(&q.mutex);
        pop(q.console.count > 0 ? &q.console : &q.sensor, record);
        pthread_cond_signal(&q.not_full);
        pthread_mutex_unlock(&q.mutex);
        send_to_worker(record);
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    }
    return NULL;
}
