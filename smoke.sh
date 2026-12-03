#!/usr/bin/env bash
# End-to-end smoke test (Linux). Run with: make test
cd "$(dirname "$0")"
fail=0
check() { if eval "$2" >/dev/null 2>&1; then echo "ok   $1"; else echo "FAIL $1"; fail=1; fi; }
out=$(mktemp -d)
rm -f log.txt
printf '10\n4\n10\n10\n3\n' > "$out/config"

./home_iot "$out/config" > "$out/manager" 2>&1 & manager=$!
sleep 1
mkfifo "$out/in1" "$out/in2"
./user_console 1 < "$out/in1" > "$out/c1" 2>&1 & c1=$!
./user_console 2 < "$out/in2" > "$out/c2" 2>&1 & c2=$!
exec 3> "$out/in1" 4> "$out/in2"
say() { echo "$1" >&3; sleep 0.5; }

say "add_alert AL1 TEMP 0 1"
say "add_alert AL1 TEMP 0 1"
./sensor SENS1 1 TEMP 50 60 > "$out/s1" 2>&1 & s1=$!
./sensor SENS2 1 HUMID 10 20 > "$out/s2" 2>&1 & s2=$!
sleep 2
kill -TSTP $s1; sleep 0.5
say "stats"
say "sensors"
say "list_alerts"
say "add_alert AL2 TEMP 0 100"
say "add_alert AL3 TEMP 0 100"
say "add_alert AL4 TEMP 0 100"
kill -INT $s2; wait $s2; sleep 1
check "manager survives a sensor exit" "kill -0 $manager"
kill -INT $s1; wait $s1; sleep 1
check "manager survives all sensors exiting" "kill -0 $manager"
say "remove_alert AL1"
say "remove_alert NOPE"
say "reset"
: > "$out/c1.mark"; before=$(wc -l < "$out/c1")
say "stats"
tail -n +$((before + 1)) "$out/c1" > "$out/after_reset"
echo "list_alerts" >&4; sleep 0.5

cpu=$(ps -o time= --ppid $manager -p $manager | tr -d ' ' | sort -u)
sleep 3
check "no busy wait while idle" "[ \"\$(ps -o time= --ppid $manager -p $manager | tr -d ' ' | sort -u)\" = \"$cpu\" ]"

check "alert added"              "grep -qx OK $out/c1"
check "duplicate alert rejected" "grep -q 'ALREADY EXISTS' $out/c1"
check "alert delivered"          "grep -q 'ALERT AL1 (TEMP 0 TO 1) TRIGGERED' $out/c1"
check "stats row"                "grep -Eq '^TEMP [0-9]+ [0-9]+ [0-9]+ [0-9.]+ [0-9]+$' $out/c1"
check "sensors listed"           "grep -qx SENS1 $out/c1 && grep -qx SENS2 $out/c1"
check "alerts listed"            "grep -qx 'AL1 TEMP 0 1' $out/c1"
check "max alerts enforced"      "grep -q 'MAX ALERTS REACHED' $out/c1"
check "unknown alert rejected"   "grep -q 'DOES NOT EXIST' $out/c1"
check "reset clears stats"       "grep -q '^Key Last' $out/after_reset && ! grep -q '^TEMP ' $out/after_reset"
check "console 2 gets own reply" "grep -qx 'AL2 TEMP 0 100' $out/c2"
check "console 2 isolated"       "! grep -Eq 'TRIGGERED|^SENS|^OK' $out/c2"
check "sensor SIGTSTP report"    "grep -q 'MESSAGES SENT' $out/s1"

kill -TSTP $manager; sleep 0.3
kill -INT $manager
( sleep 10; kill -9 $manager 2>/dev/null ) & watchdog=$!
wait $manager; rc=$?
kill $watchdog 2>/dev/null
check "manager exits cleanly"    "[ $rc -eq 0 ]"
echo "stats" >&3; sleep 0.5
check "console ends when pipe is gone" "! kill -0 $c1"
exec 3>&- 4>&-; sleep 0.5
check "no processes left"        "! pgrep -x home_iot"
check "pipes removed"            "[ ! -e SENSOR_PIPE ] && [ ! -e CONSOLE_PIPE ]"
check "shm and queue removed"    "[ -z \"\$(ipcs -m -q | grep '^0x')\" ]"
check "log shutdown sequence"    "grep -q 'WAITING FOR LAST TASKS' log.txt && grep -q 'SIMULATOR CLOSING' log.txt"
# shutdown under load: tiny queue, one worker, sensors at full speed
rm -f log.txt
printf '1
1
2
2
1
' > "$out/config"
./home_iot "$out/config" > /dev/null 2>&1 & manager=$!
sleep 0.5
flood=()
for k in A B C; do ./sensor SEN$k 0 KEY$k 1 9 > /dev/null 2>&1 & flood+=($!); done
sleep 2
# freeze the only worker so tasks are still queued at shutdown
worker=$(pgrep -P $manager | head -n 1)
kill -STOP $worker; sleep 0.5
kill -INT $manager; sleep 0.5
kill -CONT $worker
( sleep 10; kill -9 $manager 2>/dev/null ) & watchdog=$!
wait $manager; rc=$?
kill $watchdog 2>/dev/null
sleep 0.5
check "shutdown under load"      "[ $rc -eq 0 ]"
check "full queue drops data"    "grep -q 'QUEUE IS FULL' log.txt"
check "key limit enforced"       "grep -q 'MAX NUMBER OF KEYS' log.txt"
check "sensor limit enforced"    "grep -q 'MAX NUMBER OF SENSORS' log.txt"
check "unrun tasks logged"       "grep -q 'TASK NOT EXECUTED' log.txt"
check "flood sensors stop"       "! pgrep -x sensor"
kill -9 ${flood[@]} 2>/dev/null
# alerts of a console that already exited must not silence the live ones
rm -f log.txt
printf '10
2
10
10
5
' > "$out/config"
./home_iot "$out/config" > /dev/null 2>&1 & manager=$!
sleep 0.5
echo "add_alert DEAD TEMP 0 1" | (cat; sleep 0.5) | ./user_console 3 > /dev/null 2>&1
./sensor SENS1 0 TEMP 50 60 > /dev/null 2>&1 & s1=$!
sleep 2
kill -INT $s1; wait $s1; sleep 1
mkfifo "$out/in4"
./user_console 4 < "$out/in4" > "$out/c4" 2>&1 & c4=$!
exec 5> "$out/in4"
echo "add_alert LIVE TEMP 0 1" >&5; sleep 0.5
./sensor SENS1 1 TEMP 50 60 > /dev/null 2>&1 & s1=$!
sleep 2
kill -INT $s1; wait $s1
check "dead console does not block alerts" "grep -q 'ALERT LIVE (TEMP 0 TO 1) TRIGGERED' $out/c4"
exec 5>&-; wait $c4
kill -INT $manager; wait $manager
# unspecified signals are ignored by every process
rm -f log.txt
printf '300\n2\n300\n300\n5\n' > "$out/config"   # queue large enough to lose no reading below
./home_iot "$out/config" > /dev/null 2>&1 & manager=$!
sleep 0.5
mkfifo "$out/in5"
./user_console 5 < "$out/in5" > "$out/c5" 2>&1 & c5=$!
exec 6> "$out/in5"
./sensor SENS1 1 TEMP 50 60 > /dev/null 2>&1 & s1=$!
sleep 0.5
targets="$manager $(pgrep -P $manager | tr '\n' ' ') $c5 $s1"
for sig in HUP QUIT TERM USR1 USR2 ALRM; do kill -$sig $targets; done
kill -TSTP $c5
sleep 0.5
check "unspecified signals ignored" "for p in $targets; do grep -Eq '^State:[[:space:]]+[RS]' /proc/\$p/status || exit 1; done"
echo "add_alert AL1 TEMP 0 1" >&6; sleep 2
check "log format matches spec"  "grep -q 'DISPATCHER: TEMP DATA (FROM SENS1 SENSOR) SENT FOR PROCESSING ON WORKER' log.txt && grep -q 'ADD ALERT AL1 (TEMP 0 TO 1) PROCESSING COMPLETED' log.txt"
kill -INT $s1; wait $s1

# a reply to a console that never reads must not stall the system
for n in $(seq 1 130); do ./sensor S$((1000 + n)) 600 K$((1000 + n)) 1 9 > /dev/null 2>&1 & done
# the STATS reply must be longer than the message queue (about 100 lines)
for i in $(seq 1 60); do
    [ "$(grep -c 'K1[0-9]* DATA .* PROCESSING COMPLETED' log.txt)" -ge 130 ] && break; sleep 0.5
done
pkill -INT -x sensor; sleep 1
printf 'USER_CONSOLE#99#STATS' | dd of=CONSOLE_PIPE bs=160 conv=sync 2>/dev/null
sleep 4
echo "list_alerts" >&6; sleep 1
check "dead console is dropped"  "grep -q 'CONSOLE 99 IS NOT RECEIVING' log.txt && grep -qx 'AL1 TEMP 0 1' $out/c5"
kill -INT $manager
( sleep 10; kill -9 $manager 2>/dev/null ) & watchdog=$!
wait $manager; rc=$?
kill $watchdog 2>/dev/null
check "shutdown after dead console" "[ $rc -eq 0 ]"
exec 6>&-; wait $c5

# every out-of-range reading raises its alert, even at full speed
rm -f log.txt
printf '50\n4\n10\n10\n5\n' > "$out/config"
./home_iot "$out/config" > /dev/null 2>&1 & manager=$!
sleep 0.5
printf 'USER_CONSOLE#7#ADD_ALERT#ALL#TEMP#0#1' | dd of=CONSOLE_PIPE bs=160 conv=sync 2>/dev/null
sleep 0.5
./sensor SENS1 0 TEMP 50 60 > /dev/null 2>&1 & s1=$!
sleep 1
kill -INT $s1; wait $s1; sleep 1
kill -INT $manager; wait $manager
processed=$(grep -c 'TEMP DATA (FROM SENS1 SENSOR) PROCESSING COMPLETED' log.txt)
triggered=$(grep -c ' ALERT ALL (TEMP 0 TO 1) TRIGGERED' log.txt)
check "one alert per reading"    "[ $processed -gt 0 ] && [ $processed -eq $triggered ]"

check "no sanitizer reports"     "! grep -rqE 'runtime error|AddressSanitizer' $out log.txt"
kill -9 $c1 $c2 2>/dev/null
[ $fail -eq 0 ] || { echo "--- logs in $out"; tail -n 30 "$out/c1" "$out/c2" log.txt; }
exit $fail
