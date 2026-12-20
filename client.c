/*
 * client.c - Procesi KLIENT
 * Detyra 13: Komunikimi klient-server përmes System V Shared Memory
 *
 * Klienti:
 *   1. gjen segmentin ekzistues me të njëjtin çelës (ftok + shmget)
 *   2. lidhet me të (shmat) dhe lexon informatat (IPC_STAT)
 *   3. shkruan kërkesën në memorien e përbashkët dhe pret përgjigjen
 *   4. shkëputet (shmdt) - fshirjen e bën serveri
 *
 * Përdorimi:
 *   ./client                 -> modaliteti interaktiv
 *   ./client "UPPER tekst"   -> dërgon një kërkesë dhe mbaron
 *
 * Kontributi: Bledar Morina (Studenti 4)
 *             klienti, protokolli i kërkesë-përgjigjes, Makefile
 */
#include "common.h"

#define RESPONSE_TIMEOUT 5     /* sekonda pritje për përgjigjen e serverit */

static int shmid, semid;
static struct shared_data *shm;

/* Dërgon një kërkesë dhe e shfaq përgjigjen.
 * Kthen 0 në sukses, -1 nëse serveri nuk përgjigjet.               */
static int send_request(const char *text)
{
    /* 1) P(MUTEX): fitojmë kanalin vetëm për vete.
     *    SEM_UNDO: nëse klienti ndalet papritur, kerneli e liron mutex-in. */
    if (sem_p(semid, SEM_MUTEX, SEM_UNDO, 0) == -1) { perror("semop(MUTEX)"); return -1; }

    /* Nëse një klient i mëparshëm ka skaduar (timeout), mund të ketë mbetur
     * një V(RESPONSE) i vonuar; e pastrojmë që të mos lexojmë përgjigje të huaj. */
    while (sem_p(semid, SEM_RESPONSE, IPC_NOWAIT, 0) == 0)
        ;

    /* 2) Shkrimi direkt në memorien e përbashkët (pa kopjim në kernel) */
    shm->client_pid = getpid();
    strncpy(shm->request, text, MSG_SIZE - 1);
    shm->request[MSG_SIZE - 1] = '\0';

    /* 3) V(REQUEST): njoftojmë serverin që kërkesa është gati */
    sem_v(semid, SEM_REQUEST, 0);

    /* 4) P(RESPONSE) me timeout: presim përgjigjen e serverit */
    int rc = sem_p(semid, SEM_RESPONSE, 0, RESPONSE_TIMEOUT);
    if (rc == 0)
        printf("[KLIENT %d] Pergjigjja: %s\n", (int)getpid(), shm->response);
    else
        printf("[KLIENT] Serveri nuk u pergjigj brenda %d sekondave\n", RESPONSE_TIMEOUT);

    /* 5) V(MUTEX): lirojmë kanalin për klientët e tjerë */
    sem_v(semid, SEM_MUTEX, SEM_UNDO);
    return rc;
}

int main(int argc, char *argv[])
{
    /* Gjenerimi i të njëjtëve çelësa si te serveri */
    key_t shm_key = ftok(KEY_PATH, SHM_PROJ_ID);
    key_t sem_key = ftok(KEY_PATH, SEM_PROJ_ID);

    /* shmget pa IPC_CREAT: vetëm merr segmentin ekzistues */
    shmid = shmget(shm_key, 0, 0);
    semid = semget(sem_key, 0, 0);
    if (shmid == -1 || semid == -1) {
        fprintf(stderr, "[KLIENT] Serveri nuk eshte aktiv (segmenti nuk ekziston). Startoni ./server\n");
        return 1;
    }

    /* shmat: lidhja e segmentit në hapësirën e adresave të klientit */
    shm = (struct shared_data *)shmat(shmid, NULL, 0);
    if (shm == (void *)-1) { perror("shmat"); return 1; }

    if (!shm->server_running) {
        fprintf(stderr, "[KLIENT] Serveri nuk eshte gati.\n");
        shmdt(shm);
        return 1;
    }

    if (argc > 1) {
        /* Modaliteti me argument: një kërkesë e vetme */
        send_request(argv[1]);
    } else {
        /* Modaliteti interaktiv */
        print_shm_info(shmid, "klienti pas shmat");   /* IPC_STAT nga klienti */
        printf("Komandat: UPPER <t>, REVERSE <t>, COUNT <t>, SUM <n...>, TIME, STAT, SHUTDOWN, exit\n");
        char line[MSG_SIZE];
        while (printf("> "), fflush(stdout), fgets(line, sizeof line, stdin)) {
            line[strcspn(line, "\n")] = '\0';            /* hiq '\n' */
            if (line[0] == '\0') continue;
            if (strcmp(line, "exit") == 0) break;        /* del vetëm klienti */
            if (send_request(line) == -1) break;
            if (strncasecmp(line, "SHUTDOWN", 8) == 0) break;
        }
    }

    /* shmdt: shkëputja; shm_nattch zvogëlohet me 1 */
    if (shmdt(shm) == -1) perror("shmdt");
    printf("[KLIENT] U shkeput nga memoria e perbashket.\n");
    return 0;
}
