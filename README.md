# File System Monitoring Daemon

## Autorzy

| Imię i nazwisko  |
|------------------|
| Lukasz Fiedoruk  |
| Lukasz Reglinski |
| Grzegorz Kurys   |

---

## Opis projektu

Demon systemu Linux monitorujący wskazany katalog pod kątem zmian w plikach. Program działa jako klasyczny daemon UNIX — odrywa się od terminala, działa w tle i loguje zdarzenia do systemowego dziennika (`journald` / `syslog`).

---

## Wymagania

- System operacyjny: Linux (Ubuntu 24 lub kompatybilny)
- Kompilator: `gcc`
- Biblioteka: `libssl-dev` (OpenSSL 3.x)

Instalacja zależności:
```bash
sudo apt-get install gcc make libssl-dev
```

---

## Kompilacja

```bash
make
```

Usunięcie pliku wykonywalnego:
```bash
make clean
```

---

## Uruchamianie

```
./file_system_monitoring [-i interval] [-R] <sciezka_do_katalogu>
```

### Argumenty

| Argument | Opis | Domyślna wartość |
|----------|------|-----------------|
| `<sciezka_do_katalogu>` | Ścieżka do monitorowanego katalogu (wymagana) | — |
| `-i <sekundy>` | Interwał skanowania w sekundach | 300 (5 minut) |
| `-R` | Rekurencyjne monitorowanie podkatalogów | wyłączone |

### Przykłady

```bash
# Monitorowanie katalogu /home/user/docs co 5 minut (domyślnie)
./file_system_monitoring /home/user/docs

# Monitorowanie co 60 sekund
./file_system_monitoring -i 60 /home/user/docs

# Monitorowanie rekurencyjne co 30 sekund
./file_system_monitoring -i 30 -R /home/user/docs
```

---

## Zatrzymanie demona

```bash
# sprawdzenie PID daemona
pgrep -a -f file_system_monitoring

# zatrzymanie przy uzyciu PID
kill <PID>
```

---

## Sygnały

| Sygnał    | Działanie                                               |
|-----------|---------------------------------------------------------|
| `SIGUSR1` | Natychmiastowe wyzwolenie skanowania katalogu           |
| `SIGUSR2` | Wypisanie aktualnego stanu obserwowanych plików do logu |
| `SIGTERM` | Graceful shutdown — usuwa plik PID i kończy działanie   |

### Wysyłanie sygnałów

```bash
# Wymuś natychmiastowe skanowanie
kill -SIGUSR1 <PID>

# Wypisz stan obserwowanych plików do logu
kill -SIGUSR2 <PID>
```

---

## Logi

Demon loguje zdarzenia do systemowego dziennika pod tagiem `file_system_monitoring`.

### Podgląd logów

```bash
# Wszystkie logi demona
journalctl -t file_system_monitoring

# Śledzenie na żywo
journalctl -t file_system_monitoring -f

# Logi od momentu uruchomienia
journalctl -t file_system_monitoring -f --since "now"
```

### Rodzaje logowanych zdarzeń

| Zdarzenie               | Przykładowy wpis w logu                                                       |
|-------------------------|-------------------------------------------------------------------------------|
| Uruchomienie            | `Demon uruchomiony, katalog: /tmp/test, interval: 60 sekund, rekurencja: tak` |
| Nowy plik               | `Dodano: /tmp/test/plik.txt`                                                  |
| Usunięty plik           | `Usunieto: /tmp/test/plik.txt`                                                |
| Zmodyfikowany plik      | `Zmodyfikowano: /tmp/test/plik.txt`                                           |
| Skanowanie przez timer  | `Timer - rozpoczynam skanowanie`                                              |
| Skanowanie przez sygnał | `SIGUSR1 - rozpoczynam skanowanie`                                            |
| Dump stanu              | `SIGUSR2 - rozpoczynam wypisywanie`                                           |
| Start dump stanu        | `=== Stan obserwowanych plikow (/tmp/test) ===`                               |
| Koniec dump stanu       | `=== Koniec stanu (/tmp/test) ===`                                            |

---

## Testowanie manualne

### 1. Przygotowanie katalogu testowego

```bash
mkdir /tmp/testdir
echo "hello" > /tmp/testdir/plik1.txt
echo "world" > /tmp/testdir/plik2.txt
```

### 2. Uruchomienie demona

```bash
./file_system_monitoring -i 30 /tmp/testdir
```

### 3. Sprawdzenie czy demon działa

```bash
pgrep -a -f file_system_monitoring
```

### 4. Śledzenie logów w osobnym terminalu

```bash
journalctl -t file_system_monitoring -f
```

### 5. Testowanie wykrywania zmian

```bash
# Dodanie pliku
echo "nowy" > /tmp/testdir/nowy.txt

# Modyfikacja pliku
echo "zmiana" >> /tmp/testdir/plik1.txt

# Usunięcie pliku
rm /tmp/testdir/plik2.txt
```

### 6. Testowanie sygnałów

```bash
# Wymuś natychmiastowe skanowanie
kill -SIGUSR1 <PID>

# Wypisz stan plików do logu
kill -SIGUSR2 <PID>
```

### 7. Zatrzymanie demona

```bash
kill <PID>
```
## Skrypt testowy

Do projektu dołączony jest skrypt `test.sh` automatyzujący testowanie wszystkich funkcjonalności demona.

### Uruchomienie

```bash
chmod +x test.sh
./test.sh
```

### Co testuje skrypt

Skrypt automatycznie wykonuje następujące kroki:

1. Tworzy katalog testowy z przykładowymi plikami
2. Uruchamia demona z interwałem 10 sekund
3. **TEST 1** — dodanie nowego pliku i weryfikacja wykrycia
4. **TEST 2** — modyfikacja istniejącego pliku i weryfikacja wykrycia zmiany sumy SHA-256
5. **TEST 3** — usunięcie pliku i weryfikacja wykrycia
6. **TEST 4** — wysłanie `SIGUSR2` i weryfikacja wypisania stanu do logu
7. **TEST 5** — dodanie pliku w podkatalogu i weryfikacja rekurencyjnego wykrycia
8. Zatrzymuje demona i weryfikuje że proces zakończył działanie
9. Sprząta katalog testowy
10. Wypisuje pełne logi z przebiegu testu

### Weryfikacja wyników

Wyniki każdego testu można zweryfikować w logach systemowych:

```bash
journalctl -t file_system_monitoring --since "10 minutes ago"
```
---
## Zaimplementowane funkcjonalności

- Daemonizacja procesu zgodna ze standardem UNIX (podwójny `fork`, `setsid`, `umask`, zamknięcie deskryptorów)
- Monitorowanie wskazanego katalogu
- Rekurencyjne monitorowanie podkatalogów (flaga `-R`)
- Konfigurowalny interwał skanowania (opcja `-i`)
- Wykrywanie dodania nowego pliku
- Wykrywanie usunięcia pliku
- Wykrywanie modyfikacji pliku na podstawie sumy kontrolnej SHA-256 (OpenSSL EVP API)
- Logowanie wszystkich zdarzeń do syslogu
- Obsługa sygnału `SIGUSR1` — natychmiastowe wyzwolenie skanowania
- Obsługa sygnału `SIGUSR2` — wypisanie stanu obserwowanych plików do logu
- Obsługa sygnału `SIGTERM` — graceful shutdown z usunięciem pliku PID
- Walidacja argumentów wejściowych przed uruchomieniem demona
- Zamiana ścieżki względnej na absolutną (`realpath`) przed daemonizacją

---

## Szczegóły techniczne

- Operacje na procesach: Linux API (`fork`, `setsid`, `getpid`, `kill`)
- Odczyt plików: niskopoziomowe API (`open`, `read`, `close`)
- Skanowanie katalogów: POSIX API (`opendir`, `readdir`, `closedir`)
- Sumy kontrolne: OpenSSL 3.x EVP API (`EVP_DigestInit`, `EVP_DigestUpdate`, `EVP_DigestFinal`)
- Obsługa sygnałów: `signal()` z flagami `volatile sig_atomic_t`
