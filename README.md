# Detyra 13 – Komunikimi klient–server përmes Shared Memory (System V)

Projekt grupor për lëndën **Sisteme Operative** – Fakulteti i Inxhinierisë Elektrike dhe Kompjuterike (FIEK), Universiteti i Prishtinës.

**Profesori:** Artan Mazrekaj · **Asistentja:** Mihrije Kadriu

Programi realizon komunikimin ndërmjet dy (ose më shumë) proceseve të pavarura në modelin klient–server, përmes memories së përbashkët System V në Linux. Përdoren operacionet `shmctl()`:
`IPC_STAT`, `IPC_SET`, `IPC_RMID`, `SHM_LOCK` (shm_lock) dhe `SHM_UNLOCK` (shm_unlock).
Sinkronizimi bëhet me tre semaforë System V.

## Struktura e projektit

| Skedari | Përmbajtja | Autori |
|---|---|---|
| `common.h` | Struktura e segmentit, çelësat IPC, semaforët (P/V), `print_shm_info()` me `IPC_STAT` | Alketa Thaçi |
| `server.c` | Krijimi i segmentit, `IPC_SET`, `SHM_LOCK`/`SHM_UNLOCK`, `IPC_RMID`, pastrimi | Arijola Krasniqi |
| `server.c` | Cikli i shërbimit dhe përpunimi i kërkesave, `main()` | Blert Sylejmani |
| `client.c`, `Makefile` | Klienti, protokolli kërkesë–përgjigje, afati i pritjes, ndërtimi | Bledar Morina |
| `demo.sh` | Skript për demonstrim hap pas hapi | – |

## Kërkesat

- Linux (Ubuntu, Debian, Fedora...) ose **WSL2** në Windows
- GCC dhe Make:

```bash
sudo apt update
sudo apt install build-essential
```

> Në Windows dhe macOS kodi nuk kompajlohet, sepse u mungojnë `SHM_LOCK`, `SHM_UNLOCK` dhe `semtimedop()`.

## Kompajlimi dhe ekzekutimi

```bash
make                     # kompajlon server dhe client

# Terminali 1
./server                 # ose: sudo ./server  (nëse SHM_LOCK dështon)

# Terminali 2
./client                 # modaliteti interaktiv
./client "SUM 1 2 3"     # një kërkesë e vetme
```

### Komandat e klientit

| Komanda | Përshkrimi |
|---|---|
| `UPPER <tekst>` | Kthen tekstin me shkronja të mëdha |
| `REVERSE <tekst>` | Kthen tekstin mbrapsht |
| `COUNT <tekst>` | Numëron karakteret dhe fjalët |
| `SUM <numra>` | Mbledh numrat |
| `TIME` | Koha në server |
| `STAT` | Gjendja e segmentit (`IPC_STAT`) |
| `SHUTDOWN` | Ndal serverin (pastron resurset) |
| `exit` | Mbyll vetëm klientin |

## Demonstrimi

```bash
# Terminali 1
./server

# Terminali 2
chmod +x demo.sh         # vetëm herën e parë
./demo.sh                # Enter pas çdo hapi
```

## Probleme të zakonshme

- **`SHM_LOCK` dështon me EPERM/ENOMEM:** kontrolloni limitin me `ulimit -l`, ose nisni `sudo ./server`.
- **Segment i mbetur pas një rrëzimi:** `ipcs -m` për ta gjetur, `ipcrm -m <shmid>` për ta fshirë. Serveri i fshin automatikisht segmentet e vjetra kur niset.
- **"Serveri nuk eshte aktiv":** nisni së pari `./server` në një terminal tjetër.
- **`./demo.sh: Permission denied`:** ekzekutoni `chmod +x demo.sh`.

## Referencat

- M. Kerrisk, *The Linux Programming Interface*, No Starch Press, 2010, kap. 45–48.
- A. Silberschatz, P. B. Galvin, G. Gagne, *Operating System Concepts*, 10th ed., Wiley, 2018.
- Man pages: [shmctl(2)](https://man7.org/linux/man-pages/man2/shmctl.2.html), [shmget(2)](https://man7.org/linux/man-pages/man2/shmget.2.html), [shmop(2)](https://man7.org/linux/man-pages/man2/shmop.2.html), [semop(2)](https://man7.org/linux/man-pages/man2/semop.2.html)
