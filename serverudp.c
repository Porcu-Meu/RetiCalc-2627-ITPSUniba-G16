/*
 * serverudp.c - server UDP multi-client
 * Ogni nuovo client (indirizzo IP + porta) viene gestito da un thread dedicato.
 * Il thread principale riceve i datagrammi e li smista nella coda del thread
 * del client corretto.
 */
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>

    typedef SOCKET socket_t;
    typedef int socket_len_t;
    #define CLOSE_SOCKET closesocket
    #define INVALID_SOCK INVALID_SOCKET

    typedef CRITICAL_SECTION mutex_t;
    typedef CONDITION_VARIABLE cond_t;
    typedef LPTHREAD_START_ROUTINE thread_fn_t;
    #define THREAD_FUNC(n) static DWORD WINAPI n(LPVOID arg)

    #define mutex_init(m)   InitializeCriticalSection(m)
    #define mutex_lock(m)   EnterCriticalSection(m)
    #define mutex_unlock(m) LeaveCriticalSection(m)
    #define cond_init(c)    InitializeConditionVariable(c)
    #define cond_signal(c)  WakeConditionVariable(c)

    /* ritorna 0 se svegliato, !=0 se timeout */
    static int cond_wait_ms(cond_t *c, mutex_t *m, int ms) {
        return SleepConditionVariableCS(c, m, (DWORD) ms) ? 0 : 1;
    }
    static int thread_start(thread_fn_t f, void *arg) {
        HANDLE h = CreateThread(NULL, 0, f, arg, 0, NULL);
        if (h == NULL) return -1;
        CloseHandle(h);
        return 0;
    }
#else
    #include <unistd.h>
    #include <time.h>
    #include <pthread.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <netdb.h>

    typedef int socket_t;
    typedef socklen_t socket_len_t;
    #define CLOSE_SOCKET close
    #define INVALID_SOCK (-1)

    typedef pthread_mutex_t mutex_t;
    typedef pthread_cond_t cond_t;
    typedef void *(*thread_fn_t)(void *);
    #define THREAD_FUNC(n) static void *n(void *arg)

    #define mutex_init(m)   pthread_mutex_init(m, NULL)
    #define mutex_lock(m)   pthread_mutex_lock(m)
    #define mutex_unlock(m) pthread_mutex_unlock(m)
    #define cond_init(c)    pthread_cond_init(c, NULL)
    #define cond_signal(c)  pthread_cond_signal(c)

    static int cond_wait_ms(cond_t *c, mutex_t *m, int ms) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec  += ms / 1000;
        ts.tv_nsec += (long) (ms % 1000) * 1000000L;
        if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
        return pthread_cond_timedwait(c, m, &ts) == 0 ? 0 : 1;
    }
    static int thread_start(thread_fn_t f, void *arg) {
        pthread_t t;
        if (pthread_create(&t, NULL, f, arg) != 0) return -1;
        pthread_detach(t);
        return 0;
    }
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define BUFFMAX         512
#define DEFAULT_PORT    27015
#define MAX_SESSIONS    64
#define QUEUE_SIZE      16
#define IDLE_TIMEOUT_MS 60000   /* un client muto per 60 s viene dimenticato */

typedef struct {
    int active;
    struct sockaddr_in addr;
    mutex_t lock;
    cond_t cond;
    char msg[QUEUE_SIZE][BUFFMAX];
    int len[QUEUE_SIZE];
    int head, count;
} session_t;

static session_t sessions[MAX_SESSIONS];
static mutex_t table_lock;
static socket_t g_sock = INVALID_SOCK;

static void errorhandler(const char *msg) {
    printf("%s\n", msg);
    fflush(stdout);
}

static void clearwinsock(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

static void vocali_maiuscole(char *s) {
    for (; *s != '\0'; s++) {
        switch (*s) {
        case 'a': case 'e': case 'i': case 'o': case 'u':
            *s = (char) toupper((unsigned char) *s);
            break;
        default:
            break;
        }
    }
}

/* getnameinfo e' thread-safe (gethostbyaddr no) */
static void get_client_hostname(const struct sockaddr_in *cad, char *out, size_t outsize) {
    if (getnameinfo((const struct sockaddr *) cad, sizeof(*cad),
                    out, (socket_len_t) outsize, NULL, 0, NI_NAMEREQD) != 0) {
        /* se il DNS non risolve, si usa l'indirizzo IP */
        if (getnameinfo((const struct sockaddr *) cad, sizeof(*cad),
                        out, (socket_len_t) outsize, NULL, 0, NI_NUMERICHOST) != 0) {
            strncpy(out, "sconosciuto", outsize - 1);
            out[outsize - 1] = '\0';
        }
    }
}

static void invia(const struct sockaddr_in *to, const char *data, int len) {
    int n = (int) sendto(g_sock, data, len, 0,
                         (const struct sockaddr *) to, sizeof(*to));
    if (n != len) {
        errorhandler("sendto() ha inviato un numero di byte diverso dal previsto.");
    }
}

/* chiude la sessione (libera lo slot) */
static void chiudi_sessione(session_t *s) {
    mutex_lock(&table_lock);
    mutex_lock(&s->lock);
    s->active = 0;
    s->count = 0;
    mutex_unlock(&s->lock);
    mutex_unlock(&table_lock);
}

/* ---- thread dedicato a un singolo client ---- */
THREAD_FUNC(session_thread) {
    session_t *s = (session_t *) arg;
    char buf[BUFFMAX];
    char clientHost[256];
    int first = 1;

    for (;;) {
        int len;

        mutex_lock(&s->lock);
        while (s->count == 0) {
            if (cond_wait_ms(&s->cond, &s->lock, IDLE_TIMEOUT_MS) != 0) break;
        }

        if (s->count == 0) {
            /* timeout: richiudo solo se nel frattempo non e' arrivato nulla */
            mutex_unlock(&s->lock);
            mutex_lock(&table_lock);
            mutex_lock(&s->lock);
            if (s->count == 0) {
                s->active = 0;
                mutex_unlock(&s->lock);
                mutex_unlock(&table_lock);
                printf("Client %s inattivo: sessione chiusa.\n", inet_ntoa(s->addr.sin_addr));
                fflush(stdout);
                return 0;
            }
            mutex_unlock(&table_lock);
        }

        len = s->len[s->head];
        memcpy(buf, s->msg[s->head], (size_t) len + 1);
        s->head = (s->head + 1) % QUEUE_SIZE;
        s->count--;
        mutex_unlock(&s->lock);

        if (first) {
            /* PUNTI 2-3: messaggio iniziale di un nuovo client */
            first = 0;
            get_client_hostname(&s->addr, clientHost, sizeof(clientHost));
            printf("MSG ricevuto dal client con nomehost: %s (\"%s\")\n", clientHost, buf);
            fflush(stdout);
            invia(&s->addr, "OK", 2);
        } else if (len == 0) {
            printf("Client %s ha terminato. In attesa di nuovi client...\n",
                   inet_ntoa(s->addr.sin_addr));
            fflush(stdout);
            chiudi_sessione(s);
            return 0;
        } else {
            /* PUNTO 6 */
            printf("[%s:%u] Stringa ricevuta: \"%s\"\n", inet_ntoa(s->addr.sin_addr),
                   (unsigned) ntohs(s->addr.sin_port), buf);
            fflush(stdout);
            vocali_maiuscole(buf);
            invia(&s->addr, buf, len);
        }
    }
}

static session_t *trova_sessione(const struct sockaddr_in *a) {
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (sessions[i].active
            && sessions[i].addr.sin_addr.s_addr == a->sin_addr.s_addr
            && sessions[i].addr.sin_port == a->sin_port) {
            return &sessions[i];
        }
    }
    return NULL;
}

static session_t *sessione_libera(void) {
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (!sessions[i].active) return &sessions[i];
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;
    struct sockaddr_in servAddr, clntAddr;
    socket_len_t clntLen;
    char buffer[BUFFMAX];
    int n;

    if (argc > 1) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) {
            errorhandler("Numero di porta non valido.");
            return EXIT_FAILURE;
        }
    }

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        errorhandler("Errore in WSAStartup()");
        return EXIT_FAILURE;
    }
#endif

    g_sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_sock == INVALID_SOCK) {
        errorhandler("Creazione della socket fallita.");
        clearwinsock();
        return EXIT_FAILURE;
    }

    memset(&servAddr, 0, sizeof(servAddr));
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons((unsigned short) port);
    servAddr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(g_sock, (struct sockaddr *) &servAddr, sizeof(servAddr)) < 0) {
        errorhandler("bind() fallita.");
        CLOSE_SOCKET(g_sock);
        clearwinsock();
        return EXIT_FAILURE;
    }

    mutex_init(&table_lock);
    for (int i = 0; i < MAX_SESSIONS; i++) {
        mutex_init(&sessions[i].lock);
        cond_init(&sessions[i].cond);
        sessions[i].active = 0;
    }

    printf("Server UDP (multi-thread) in ascolto sulla porta %d...\n", port);
    fflush(stdout);

    while (1) {
        session_t *s;
        int isNew = 0;

        clntLen = sizeof(clntAddr);
        n = (int) recvfrom(g_sock, buffer, BUFFMAX - 1, 0,
                           (struct sockaddr *) &clntAddr, &clntLen);
        if (n < 0) {
            errorhandler("recvfrom() fallita.");
            continue;
        }
        buffer[n] = '\0';

        mutex_lock(&table_lock);
        s = trova_sessione(&clntAddr);
        if (s == NULL) {
            s = sessione_libera();
            if (s == NULL) {
                mutex_unlock(&table_lock);
                errorhandler("Troppi client: datagramma scartato.");
                continue;
            }
            s->active = 1;
            s->addr = clntAddr;
            s->head = 0;
            s->count = 0;
            isNew = 1;
        }

        mutex_lock(&s->lock);
        if (s->count < QUEUE_SIZE) {
            int idx = (s->head + s->count) % QUEUE_SIZE;
            memcpy(s->msg[idx], buffer, (size_t) n + 1);
            s->len[idx] = n;
            s->count++;
            cond_signal(&s->cond);
        }
        mutex_unlock(&s->lock);

        if (isNew && thread_start(session_thread, s) != 0) {
            s->active = 0;
            errorhandler("Impossibile creare il thread.");
        }
        mutex_unlock(&table_lock);
    }

    CLOSE_SOCKET(g_sock);
    clearwinsock();
    return EXIT_SUCCESS;
}