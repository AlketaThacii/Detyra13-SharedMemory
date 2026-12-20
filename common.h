/*
 * common.h - Definicionet e përbashkëta për serverin dhe klientin
 * Detyra 13: Komunikimi klient-server përmes System V Shared Memory
 * Lënda: Sisteme Operative - FIEK, Universiteti i Prishtinës
 *
 * Kontributi: Alketa Thaçi (Studenti 1)
 *             struktura e segmentit, çelësat IPC, semaforët, IPC_STAT
 */
#ifndef COMMON_H
#define COMMON_H

#define _GNU_SOURCE            /* për SHM_LOCKED, SHM_LOCK/SHM_UNLOCK dhe semtimedop */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

/* ---------- Çelësat IPC ----------
 * ftok() gjeneron të njëjtin çelës në të dy proceset, nëse përdoret
 * e njëjta shteg (path) dhe i njëjti identifikues projekti.            */
#define KEY_PATH      "/tmp"
#define SHM_PROJ_ID   'S'      /* për segmentin e memories së përbashkët */
#define SEM_PROJ_ID   'M'      /* për grupin e semaforëve               */

#define MSG_SIZE      256      /* madhësia maksimale e kërkesës/përgjigjes */

/* ---------- Struktura që vendoset në memorien e përbashkët ----------
 * Të dy proceset e "shohin" këtë strukturë në hapësirën e tyre të
 * adresave pas thirrjes shmat(); shkrimi nga njëri proces është
 * menjëherë i dukshëm për tjetrin (pa kopjim përmes kernelit).        */
struct shared_data {
    int   server_running;          /* 1 = serveri është aktiv            */
    int   request_no;              /* numri rendor i kërkesës            */
    pid_t client_pid;              /* PID i klientit që dërgon kërkesën  */
    char  request[MSG_SIZE];       /* teksti i kërkesës (klient -> server) */
    char  response[MSG_SIZE];      /* teksti i përgjigjes (server -> klient) */
};

/* ---------- Semaforët për sinkronizim ----------
 * Memoria e përbashkët nuk ofron sinkronizim vetë, prandaj përdorim
 * tre semaforë System V:
 *   SEM_MUTEX    - vetëm një klient në një kohë përdor kanalin (fillon 1)
 *   SEM_REQUEST  - klienti sinjalizon që kërkesa është gati (fillon 0)
 *   SEM_RESPONSE - serveri sinjalizon që përgjigjja është gati (fillon 0) */
enum { SEM_MUTEX = 0, SEM_REQUEST = 1, SEM_RESPONSE = 2, SEM_COUNT = 3 };

/* Në Linux, union semun duhet të deklarohet nga programi */
union semun {
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

/* Operacioni P (wait): zvogëlon semaforin me 1, bllokon nëse është 0.
 * Kthen 0 në sukses, -1 në gabim (p.sh. EINTR ose EAGAIN pas timeout). */
static inline int sem_p(int semid, int idx, int flags, int timeout_sec)
{
    struct sembuf op = { (unsigned short)idx, -1, (short)flags };
    if (timeout_sec > 0) {
        struct timespec ts = { timeout_sec, 0 };
        return semtimedop(semid, &op, 1, &ts);
    }
    return semop(semid, &op, 1);
}

/* Operacioni V (signal): rrit semaforin me 1 dhe zgjon procesin që pret */
static inline int sem_v(int semid, int idx, int flags)
{
    struct sembuf op = { (unsigned short)idx, +1, (short)flags };
    return semop(semid, &op, 1);
}

/* Formaton kohën nga IPC_STAT; 0 do të thotë "asnjëherë" */
static inline const char *fmt_time(time_t t, char *buf, size_t n)
{
    if (t == 0) { snprintf(buf, n, "asnjehere"); return buf; }
    strftime(buf, n, "%H:%M:%S", localtime(&t));
    return buf;
}

/* Shfaq informatat e segmentit të marra me shmctl(IPC_STAT).
 * Përdoret si nga serveri, ashtu edhe nga klienti.                    */
static inline void print_shm_info(int shmid, const char *title)
{
    struct shmid_ds ds;
    char t1[32], t2[32], t3[32];

    if (shmctl(shmid, IPC_STAT, &ds) == -1) {   /* IPC_STAT: lexo strukturën */
        perror("shmctl(IPC_STAT)");
        return;
    }
    printf("\n----- IPC_STAT: %s -----\n", title);
    printf("  shmid            : %d\n", shmid);
    printf("  madhesia (bytes) : %zu\n", (size_t)ds.shm_segsz);
    printf("  lejet (mode)     : %03o\n", ds.shm_perm.mode & 0777);
    printf("  pronari uid/gid  : %d/%d\n", (int)ds.shm_perm.uid, (int)ds.shm_perm.gid);
    printf("  krijuesi (cpid)  : %d\n", (int)ds.shm_cpid);
    printf("  PID i fundit     : %d\n", (int)ds.shm_lpid);
    printf("  nr. i lidhjeve   : %lu\n", (unsigned long)ds.shm_nattch);
    printf("  i kycur ne RAM   : %s\n", (ds.shm_perm.mode & SHM_LOCKED) ? "PO" : "JO");
    printf("  attach/detach/ndryshim: %s / %s / %s\n",
           fmt_time(ds.shm_atime, t1, sizeof t1),
           fmt_time(ds.shm_dtime, t2, sizeof t2),
           fmt_time(ds.shm_ctime, t3, sizeof t3));
    printf("-----------------------------------------\n");
}

#endif /* COMMON_H */
