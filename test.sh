#!/bin/sh

DAEMON=./file_system_monitoring_daemon
TESTDIR=/tmp/daemon_test
INTERVAL=10

echo "=== Przygotowanie katalogu testowego ==="
mkdir -p "$TESTDIR"
echo "plik startowy" > "$TESTDIR/plik1.txt"
echo "drugi plik" > "$TESTDIR/plik2.txt"

echo "=== Uruchamianie demona (interval: ${INTERVAL}s) ==="
$DAEMON -i $INTERVAL -R "$TESTDIR"
sleep 2

PID=$(pgrep -f file_system_monitoring_daemon)
if [ -z "$PID" ]; then
    echo "BLAD: Demon nie uruchomil sie"
    exit 1
fi
echo "Demon uruchomiony, PID: $PID"

echo ""
echo "=== TEST 1: Dodanie nowego pliku ==="
echo "nowa tresc" > "$TESTDIR/nowy.txt"
kill -USR1 "$PID"
echo "Sprawdz log: journalctl -t file_system_monitoring | grep Dodano"
sleep 5

echo ""
echo "=== TEST 2: Modyfikacja pliku ==="
echo "zmieniona tresc" >> "$TESTDIR/plik1.txt"
kill -USR1 "$PID"
echo "Sprawdz log: journalctl -t file_system_monitoring | grep Zmodyfikowano"
sleep 5

echo ""
echo "=== TEST 3: Usuniecie pliku ==="
rm "$TESTDIR/plik2.txt"
kill -USR1 "$PID"
echo "Sprawdz log: journalctl -t file_system_monitoring | grep Usunieto"
sleep 5

echo ""
echo "=== TEST 4: Dump stanu przez SIGUSR2 ==="
kill -USR2 "$PID"
echo "Sprawdz log: journalctl -t file_system_monitoring | grep 'Stan obserwowanych'"
sleep 5

echo ""
echo "=== TEST 5: Rekurencja ==="
mkdir -p "$TESTDIR/podkatalog"
echo "plik w podkatalogu" > "$TESTDIR/podkatalog/gleboki.txt"
kill -USR1 "$PID"
echo "Sprawdz log: journalctl -t file_system_monitoring | grep podkatalog"
sleep 5

echo ""
echo "=== Zatrzymanie demona ==="
kill "$PID"
sleep 2

if kill -0 "$PID" 2>/dev/null; then
    echo "BLAD: Demon nadal dziala"
else
    echo "Demon zatrzymany pomyslnie"
fi

echo ""
echo "=== Sprzatanie ==="
rm -rf "$TESTDIR"
echo "Katalog testowy usuniety"

echo ""
echo "=== Pelne logi z testu ==="
journalctl -t file_system_monitoring --since "2 minutes ago"
