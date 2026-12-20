/*
 * server.c - Procesi SERVER
 * Detyra 13: Komunikimi klient-server përmes System V Shared Memory
 *
 * Serveri:
 *   1. krijon segmentin e memories së përbashkët (shmget)
 *   2. lexon dhe ndryshon atributet e tij (IPC_STAT, IPC_SET)
 *   3. e kyç segmentin në RAM (SHM_LOCK)
 *   4. pret kërkesat e klientëve dhe kthen përgjigje
 *   5. në fund e shkyç (SHM_UNLOCK) dhe e fshin segmentin (IPC_RMID)
 *
 * Kontributi: Arijola Krasniqi (Studenti 2)
 *               krijimi, IPC_SET, SHM_LOCK/SHM_UNLOCK, IPC_RMID, pastrimi
 *             Blert Sylejmani (Studenti 3)
 *               cikli i shërbimit dhe përpunimi i kërkesave
 */
#include "common.h"
#include <ctype.h>
#include <signal.h>

static volatile sig_atomic_t stop_flag = 0;   /* vendoset nga Ctrl+C */
static int shmid = -1, semid = -1;
static struct shared_data *shm = NULL;
static int locked = 0;                        /* a është kyçur segmenti */

/* ========= Studenti 2 (Arijola Krasniqi): menaxhimi i segmentit ========= */

/* Trajtuesi i sinjaleve SIGINT/SIGTERM: vetëm vendos flamurin,
 * pastrimi bëhet jashtë trajtuesit (në mënyrë të sigurt).            */
static void on_signal(int sig) { (void)sig; stop_flag = 1; }

/* Krijon segmentin dhe grupin e semaforëve */
static void create_ipc(void)
{
    key_t shm_key = ftok(KEY_PATH, SHM_PROJ_ID);
    key_t sem_key = ftok(KEY_PATH, SEM_PROJ_ID);
    if (shm_key == -1 || sem_key == -1) { perror("ftok"); exit(1); }

    /* Nëse ka mbetur një segment i vjetër (p.sh. pas një rrëzimi), e fshijmë */
    int old = shmget(shm_key, 0, 0);
    if (old != -1) shmctl(old, IPC_RMID, NULL);

    /* IPC_CREAT | IPC_EXCL: krijo segment të ri; 0666 = lexim/shkrim për të gjithë */
    shmid = shmget(shm_key, sizeof(struct shared_data), IPC_CREAT | IPC_EXCL | 0666);
    if (shmid == -1) { perror("shmget"); exit(1); }
    printf("[SERVER] Segmenti u krijua: key=0x%x, shmid=%d, madhesia=%zu bytes\n",
           (unsigned)shm_key, shmid, sizeof(struct shared_data));

    /* Grupi me 3 semaforë: MUTEX=1, REQUEST=0, RESPONSE=0 */
    semid = semget(sem_key, SEM_COUNT, IPC_CREAT | 0666);
    if (semid == -1) { perror("semget"); exit(1); }
    unsigned short init[SEM_COUNT] = { 1, 0, 0 };
    union semun arg; arg.array = init;
    if (semctl(semid, 0, SETALL, arg) == -1) { perror("semctl(SETALL)"); exit(1); }
}

/* IPC_SET: ndryshon lejet e segmentit nga 0666 në 0660
 * (vetëm pronari dhe grupi mund të lexojnë/shkruajnë).
 * IPC_SET lejon ndryshimin e shm_perm.uid, shm_perm.gid dhe shm_perm.mode. */
static void change_permissions(void)
{
    struct shmid_ds ds;
    if (shmctl(shmid, IPC_STAT, &ds) == -1) { perror("shmctl(IPC_STAT)"); return; }

    printf("[SERVER] IPC_SET: lejet ndryshohen nga %03o ne 660\n", ds.shm_perm.mode & 0777);
    ds.shm_perm.mode = (ds.shm_perm.mode & ~0777) | 0660;

    if (shmctl(shmid, IPC_SET, &ds) == -1) { perror("shmctl(IPC_SET)"); return; }
    print_shm_info(shmid, "pas IPC_SET");
}

/* SHM_LOCK: e kyç segmentin në memorien fizike (RAM) që të mos
 * zhvendoset në swap. Kërkon CAP_IPC_LOCK ose limit të mjaftueshëm
 * RLIMIT_MEMLOCK (ulimit -l).                                          */
static void lock_segment(void)
{
    if (shmctl(shmid, SHM_LOCK, NULL) == -1) {
        perror("[SERVER] shmctl(SHM_LOCK)");
        if (errno == EPERM || errno == ENOMEM)
            printf("[SERVER] Kycja kerkon privilegje (sudo) ose 'ulimit -l' me te madh. Vazhdojme pa kycje.\n");
        return;
    }
    locked = 1;
    printf("[SERVER] SHM_LOCK: segmenti u kyc ne RAM (nuk do te behet swap)\n");
}

/* Pastrimi: SHM_UNLOCK -> IPC_STAT -> shmdt -> IPC_RMID */
static void cleanup(void)
{
    if (shm) shm->server_running = 0;

    if (locked) {                                   /* SHM_UNLOCK */
        if (shmctl(shmid, SHM_UNLOCK, NULL) == -1) perror("shmctl(SHM_UNLOCK)");
        else printf("[SERVER] SHM_UNLOCK: segmenti u shkyc nga RAM\n");
        locked = 0;
    }
    if (shmid != -1) print_shm_info(shmid, "para fshirjes");

    if (shm && shmdt(shm) == -1) perror("shmdt");    /* shkëputja nga segmenti */
    shm = NULL;

    /* IPC_RMID: segmenti shënohet për fshirje; kerneli e liron kur
     * numri i proceseve të lidhura (shm_nattch) bëhet 0.            */
    if (shmid != -1 && shmctl(shmid, IPC_RMID, NULL) == 0)
        printf("[SERVER] IPC_RMID: segmenti %d u fshi\n", shmid);
    if (semid != -1 && semctl(semid, 0, IPC_RMID) == 0)
        printf("[SERVER] Semaforet u fshine\n");
}

/* ========= Studenti 3 (Blert Sylejmani): përpunimi i kërkesave ========= */

/* Përpunon një kërkesë tekstuale dhe shkruan përgjigjen në 'out'.
 * Kthen 1 nëse kërkesa është SHUTDOWN, përndryshe 0.               */
static int handle_request(const char *req, char *out, size_t n)
{
    char cmd[32] = {0};
    const char *arg = "";
    sscanf(req, "%31s", cmd);
    const char *sp = strchr(req, ' ');
    if (sp) arg = sp + 1;
    for (char *c = cmd; *c; c++) *c = (char)toupper((unsigned char)*c);

    if (strcmp(cmd, "UPPER") == 0) {                     /* shkronja të mëdha */
        size_t i;
        for (i = 0; arg[i] && i < n - 1; i++) out[i] = (char)toupper((unsigned char)arg[i]);
        out[i] = '\0';
    } else if (strcmp(cmd, "REVERSE") == 0) {            /* kthe tekstin mbrapsht */
        size_t len = strlen(arg);
        if (len > n - 1) len = n - 1;
        for (size_t i = 0; i < len; i++) out[i] = arg[len - 1 - i];
        out[len] = '\0';
    } else if (strcmp(cmd, "COUNT") == 0) {              /* numëro karaktere dhe fjalë */
        int words = 0, in = 0;
        for (const char *p = arg; *p; p++) {
            if (isspace((unsigned char)*p)) in = 0;
            else if (!in) { in = 1; words++; }
        }
        snprintf(out, n, "karaktere=%zu, fjale=%d", strlen(arg), words);
    } else if (strcmp(cmd, "SUM") == 0) {                /* shuma e numrave */
        double sum = 0, x; int cnt = 0, used;
        const char *p = arg;
        while (sscanf(p, "%lf%n", &x, &used) == 1) { sum += x; cnt++; p += used; }
        snprintf(out, n, "shuma e %d numrave = %g", cnt, sum);
    } else if (strcmp(cmd, "TIME") == 0) {               /* koha e serverit */
        time_t now = time(NULL);
        strftime(out, n, "koha ne server: %d.%m.%Y %H:%M:%S", localtime(&now));
    } else if (strcmp(cmd, "STAT") == 0) {               /* IPC_STAT i kthyer klientit */
        struct shmid_ds ds;
        if (shmctl(shmid, IPC_STAT, &ds) == -1) snprintf(out, n, "IPC_STAT deshtoi");
        else snprintf(out, n, "shmid=%d, size=%zu, mode=%03o, nattch=%lu, locked=%s",
                      shmid, (size_t)ds.shm_segsz, ds.shm_perm.mode & 0777,
                      (unsigned long)ds.shm_nattch,
                      (ds.shm_perm.mode & SHM_LOCKED) ? "PO" : "JO");
    } else if (strcmp(cmd, "SHUTDOWN") == 0) {           /* ndal serverin */
        snprintf(out, n, "serveri po ndalet...");
        return 1;
    } else {
        snprintf(out, n, "Komandat: UPPER, REVERSE, COUNT, SUM, TIME, STAT, SHUTDOWN, exit");
    }
    return 0;
}

int main(void)
{
    /* Regjistrimi i trajtuesve: Ctrl+C ndalon serverin pastër.
     * Pa SA_RESTART, semop() ndërpritet me EINTR kur vjen sinjali. */
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    create_ipc();
    print_shm_info(shmid, "pas krijimit");
    change_permissions();
    lock_segment();
    print_shm_info(shmid, "pas SHM_LOCK");

    /* shmat: lidh segmentin në hapësirën e adresave të serverit */
    shm = (struct shared_data *)shmat(shmid, NULL, 0);
    if (shm == (void *)-1) { perror("shmat"); shm = NULL; cleanup(); return 1; }
    memset(shm, 0, sizeof *shm);
    shm->server_running = 1;
    printf("[SERVER] PID=%d, duke pritur kerkesa... (Ctrl+C per ndalim)\n", (int)getpid());

    /* Cikli kryesor: P(REQUEST) -> përpunim -> V(RESPONSE) */
    while (!stop_flag) {
        if (sem_p(semid, SEM_REQUEST, 0, 0) == -1) {
            if (errno == EINTR) continue;            /* sinjal: kontrollo stop_flag */
            perror("semop(REQUEST)"); break;
        }
        shm->request_no++;
        printf("[SERVER] #%d nga klienti PID=%d: \"%s\"\n",
               shm->request_no, (int)shm->client_pid, shm->request);

        int quit = handle_request(shm->request, shm->response, MSG_SIZE);
        printf("[SERVER]    -> \"%s\"\n", shm->response);

        sem_v(semid, SEM_RESPONSE, 0);               /* zgjo klientin */
        if (quit) break;
    }

    printf("\n[SERVER] Ndalimi dhe pastrimi i resurseve IPC...\n");
    cleanup();
    return 0;
}
