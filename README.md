# Home IoT simulator

Coursework for Operating Systems (Sistemas Operativos), DEI/FCTUC 2022/2023, by Luís Henriques and Gustavo Alves. The project was finished after the course, in 2026.

Sensors send readings to a central system, which keeps statistics per key and warns user consoles when a value leaves the range they asked for. It is written in C with processes, threads, named and unnamed pipes, System V shared memory and message queues.

The assignment (in Portuguese) is in [SO-Projecto-2022_2023_v3.pdf](SO-Projecto-2022_2023_v3.pdf).

## Build and run

Linux or WSL only. You need `gcc` and `make`.

```bash
make
./home_iot config.txt                  # System Manager
./sensor SENS1 3 HOUSETEMP 10 100      # id, interval in seconds, key, min, max
./user_console 1                       # console id, an integer above 0
```

Start `home_iot` first, and run the three programs from the same directory: the named pipes are created there. Every log line goes to the screen and is appended to `log.txt`.

Stop the system with `Ctrl+C` on `home_iot`. `Ctrl+Z` on a sensor prints how many messages it has sent.

### Console commands

| Command | Effect |
| --- | --- |
| `stats` | Last, minimum, maximum, average and count for each key |
| `sensors` | Sensors that have sent data |
| `reset` | Clears statistics and the sensor list |
| `add_alert [id] [key] [min] [max]` | Warns this console when the key leaves `[min, max]` |
| `remove_alert [id]` | Removes an alert |
| `list_alerts` | Lists all alerts |
| `exit` | Closes the console |

Sensor and alert ids are 3 to 32 alphanumeric characters. Keys may also contain `_`.

### Configuration file

One integer per line, in this order:

| Line | Name | Meaning | Minimum |
| --- | --- | --- | --- |
| 1 | `QUEUE_SZ` | Slots in the internal queue | 1 |
| 2 | `N_WORKERS` | Worker processes | 1 |
| 3 | `MAX_KEYS` | Keys that can be stored | 1 |
| 4 | `MAX_SENSORS` | Sensors that can be listed | 1 |
| 5 | `MAX_ALERTS` | Alerts that can be registered | 0 |

### Debug messages

`includes.h` defines `DEBUG`. Remove that line and rebuild (`make clean && make`) to silence them.

## Tests

```bash
make test
```

[smoke.sh](smoke.sh) runs the real programs end to end. Besides `gcc` and `make` it needs `bash` and `procps`. It removes `log.txt` and assumes no other instance of the system is running.

## Architecture

```mermaid
flowchart LR
    S["sensor (many)"] -->|SENSOR_PIPE| SR
    C["user_console (many)"] -->|CONSOLE_PIPE| CR
    subgraph SM["System Manager (home_iot)"]
        SR["Sensor Reader thread"] --> Q[("INTERNAL_QUEUE")]
        CR["Console Reader thread"] --> Q
        Q --> D["Dispatcher thread"]
    end
    D -->|one unnamed pipe each| W["Worker processes"]
    W <--> SHM[("Shared memory: keys, sensors, alerts, worker state")]
    AW["Alerts Watcher process"] <--> SHM
    W -->|replies| MQ[("Message queue")]
    AW -->|alerts| MQ
    MQ -->|"mtype = console id"| C
```

| File | Contents |
| --- | --- |
| `home_iot.c` | System Manager: configuration, resources, processes, threads, shutdown |
| `Funcoes.c` | Log, Worker, Alerts Watcher, Sensor Reader, Console Reader, Dispatcher |
| `Sensor.c` | Sensor process |
| `UserConsole.c` | User Console process |
| `includes.h` | Shared types, record format, input validation |

### Synchronization

| Mechanism | Where | Protects or signals |
| --- | --- | --- |
| `mutex_log` (process-shared mutex) | shared memory | One whole line at a time on screen and in `log.txt` |
| `shm_mutex` (process-shared mutex) | shared memory | Keys, sensor list and alerts |
| `shm_cond_alert` (condition variable) | shared memory | Wakes the Alerts Watcher when a value is waiting to be checked |
| `shm_cond_checked` (condition variable) | shared memory | Lets a Worker overwrite a value only after the Watcher has checked it |
| `shm_mutex_worker` (process-shared mutex) | shared memory | Free or busy state of each Worker |
| `free_workers` (process-shared semaphore) | shared memory | The Dispatcher sleeps until a Worker is free |
| `q.mutex`, `q.not_empty`, `q.not_full` | System Manager | The internal queue |
| Fixed 160-byte records | named pipes | Writes up to `PIPE_BUF` are atomic, so messages from different writers never mix |

The internal queue is two ring buffers, one for console commands and one for sensor data, that share the `QUEUE_SZ` limit. Console commands are always taken first. When the queue is full, sensor data is dropped and logged, while the Console Reader waits for a free slot.

### Signals

| Process | `SIGINT` | `SIGTSTP` | `HUP`, `QUIT`, `TERM`, `USR1`, `USR2`, `ALRM`, `PIPE` |
| --- | --- | --- | --- |
| `home_iot` | Controlled shutdown | Logged | Ignored (Workers use `ALRM` as a reply timeout) |
| `sensor` | Closes and exits | Prints the number of messages sent | Ignored |
| `user_console` | Closes and exits | Ignored | Ignored |

### Shutdown

On `SIGINT` the System Manager logs it, stops its three threads, lets the Workers finish their current task, logs the tasks left in the queue, stops the Alerts Watcher and removes the shared memory, message queue and named pipes.

## Assignment coverage (v3)

Check names refer to [smoke.sh](smoke.sh). A dash means the requirement has no automated check.

| Requirement | Code | Check |
| --- | --- | --- |
| Sensor: parameters, `ID#key#value` on the pipe | `Sensor.c` | stats row, sensors listed |
| Sensor: `SIGTSTP` shows the message count | `Sensor.c` | sensor SIGTSTP report |
| Console: menu and commands, replies through the message queue | `UserConsole.c`, `process_command` | alert added, stats row, sensors listed, alerts listed, console 2 gets own reply |
| Console: ends when it cannot write to the pipe | `UserConsole.c` | console ends when pipe is gone |
| Alert limit and duplicate id are errors | `cmd_add_alert` | max alerts enforced, duplicate alert rejected |
| Unknown alert cannot be removed | `cmd_remove_alert` | unknown alert rejected |
| `reset` clears statistics | `cmd_reset` | reset clears stats |
| Alerts reach only the console that set them | `check_alerts` | alert delivered, console 2 isolated |
| Every out-of-range reading is checked | `update_key`, `alertswatcher` | one alert per reading |
| Configuration file is read and validated | `read_config` | - |
| Full queue: sensor data dropped and logged | `SensorReader` | full queue drops data |
| Full queue: Console Reader blocks | `ConsoleReader` | - |
| Console commands have priority | `Dispatcher` | - |
| No busy waits | condition variables, semaphore, blocking reads | no busy wait while idle |
| Key and sensor limits are enforced and logged | `update_key`, `add_sensor` | key limit enforced, sensor limit enforced |
| Log on screen and in `log.txt`, in the assignment's format | `writelog`, `describe_record` | log format matches spec |
| Unspecified signals do not interrupt processes | `ignore_unspecified_signals` | unspecified signals ignored |
| Controlled shutdown | `shutdown_system` | manager exits cleanly, shutdown under load, log shutdown sequence, unrun tasks logged |
| All resources removed | `clean` | no processes left, pipes removed, shm and queue removed |
| Makefile, no compiler warnings | `makefile` | checked by hand with gcc 9, 11 and 14 |
| Debug messages behind `#define DEBUG` | `includes.h` | - |
| Architecture and synchronization diagram | this file | - |

Not covered:

- The assignment asks for student numbers at the top of each source file. Only the names are there.
- The written report the assignment asks for is not included.
- It was tested with the `gcc` Docker images, not on the course VM or `student2.dei.uc.pt`.

## Known limits

- When the message queue has a backlog, a new alert replaces the oldest unread message of the same console. If the queue is still full, the alert is logged as not delivered.
- A reply to a console that has stopped reading is discarded after 2 seconds, together with that console's unread messages.
- The named pipes expect records of exactly 160 bytes. Another program writing something else to them would misalign the messages that follow.
