/*
 * dnsserver.c - mini server DNS (UDP) che risponde a query di tipo A
 * usando i record del file dns_records.txt ("nome  indirizzoIPv4").
 *
 * Uso: dnsserver [porta] [file_record]     (default: 5300, dns_records.txt)
 * La porta standard 53 richiede privilegi di amministratore, per questo
 * il default e' 5300.
 */
#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef SOCKET socket_t;
    typedef int socket_len_t;
    #define CLOSE_SOCKET closesocket
    #define INVALID_SOCK INVALID_SOCKET
#else
    #include <unistd.h>
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <netinet/in.h>
    typedef int socket_t;
    typedef socklen_t socket_len_t;
    #define CLOSE_SOCKET close
    #define INVALID_SOCK (-1)
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define DNS_DEFAULT_PORT 5300
#define MAX_RECORDS 256

typedef struct {
    char name[256];
    struct in_addr ip;
} record_t;

static record_t records[MAX_RECORDS];
static int nrecords = 0;

static void lowercase(char *s) {
    for (; *s; s++) *s = (char) tolower((unsigned char) *s);
}

static int load_records(const char *path) {
    char line[512];
    FILE *f = fopen(path, "r");
    if (f == NULL) return -1;

    while (fgets(line, sizeof(line), f) != NULL && nrecords < MAX_RECORDS) {
        char name[256], ipstr[64];
        struct in_addr ip;
        if (line[0] == '#' || sscanf(line, "%255s %63s", name, ipstr) != 2) continue;
        if (inet_pton(AF_INET, ipstr, &ip) != 1) continue;

        lowercase(name);
        size_t l = strlen(name);
        if (l > 0 && name[l - 1] == '.') name[l - 1] = '\0';   /* toglie il punto finale */

        strcpy(records[nrecords].name, name);
        records[nrecords].ip = ip;
        nrecords++;
    }
    fclose(f);
    return nrecords;
}

static const record_t *cerca(const char *name) {
    for (int i = 0; i < nrecords; i++) {
        if (strcmp(records[i].name, name) == 0) return &records[i];
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    int port = DNS_DEFAULT_PORT;
    const char *file = "dns_records.txt";
    unsigned char req[512], resp[600];

    if (argc > 1) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) { printf("Porta non valida.\n"); return EXIT_FAILURE; }
    }
    if (argc > 2) file = argv[2];

    if (load_records(file) < 0) {
        printf("Impossibile aprire %s\n", file);
        return EXIT_FAILURE;
    }

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) { printf("Errore WSAStartup\n"); return EXIT_FAILURE; }
#endif

    socket_t sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCK) { printf("socket() fallita\n"); return EXIT_FAILURE; }

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((unsigned short) port);
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sock, (struct sockaddr *) &sa, sizeof(sa)) < 0) {
        printf("bind() fallita\n");
        CLOSE_SOCKET(sock);
        return EXIT_FAILURE;
    }

    printf("Server DNS in ascolto sulla porta %d (%d record caricati)\n", port, nrecords);
    fflush(stdout);

    for (;;) {
        struct sockaddr_in cl;
        socket_len_t cllen = sizeof(cl);
        int n = (int) recvfrom(sock, (char *) req, sizeof(req), 0, (struct sockaddr *) &cl, &cllen);
        if (n < 12) continue;

        unsigned reqflags = (unsigned) (req[2] << 8 | req[3]);
        if (reqflags & 0x8000) continue;                        /* e' una risposta: ignoro */
        if ((req[4] << 8 | req[5]) != 1) continue;              /* gestisco 1 sola domanda */

        /* ---- lettura del nome richiesto ---- */
        char qname[256];
        int pos = 12, nl = 0, bad = 0;
        for (;;) {
            if (pos >= n) { bad = 1; break; }
            int l = req[pos++];
            if (l == 0) break;
            if (l > 63 || pos + l > n || nl + l + 2 > (int) sizeof(qname)) { bad = 1; break; }
            if (nl) qname[nl++] = '.';
            memcpy(qname + nl, req + pos, (size_t) l);
            nl += l;
            pos += l;
        }
        if (bad || pos + 4 > n) continue;
        qname[nl] = '\0';
        lowercase(qname);

        int qtype = req[pos] << 8 | req[pos + 1];
        int qend = pos + 4;

        /* ---- costruzione risposta ---- */
        const record_t *r = cerca(qname);
        int rcode = 0, answers = 0;
        if (((reqflags >> 11) & 0xF) != 0) rcode = 4;           /* opcode non supportato */
        else if (r == NULL) rcode = 3;                          /* NXDOMAIN */
        else if (qtype == 1 || qtype == 255) answers = 1;       /* A o ANY */

        memcpy(resp, req, (size_t) qend);
        unsigned flags = 0x8400u | (reqflags & 0x7900u) | (unsigned) rcode;  /* QR + AA + opcode/RD */
        resp[2] = (unsigned char) (flags >> 8);
        resp[3] = (unsigned char) (flags & 0xFF);
        resp[4] = 0; resp[5] = 1;                               /* QDCOUNT */
        resp[6] = 0; resp[7] = (unsigned char) answers;         /* ANCOUNT */
        resp[8] = resp[9] = resp[10] = resp[11] = 0;            /* NS, AR */

        int len = qend;
        if (answers) {
            resp[len++] = 0xC0; resp[len++] = 0x0C;             /* puntatore al nome nella domanda */
            resp[len++] = 0; resp[len++] = 1;                   /* TYPE A */
            resp[len++] = 0; resp[len++] = 1;                   /* CLASS IN */
            resp[len++] = 0; resp[len++] = 0; resp[len++] = 0; resp[len++] = 60;  /* TTL */
            resp[len++] = 0; resp[len++] = 4;                   /* RDLENGTH */
            memcpy(resp + len, &r->ip, 4);
            len += 4;
        }

        sendto(sock, (const char *) resp, len, 0, (struct sockaddr *) &cl, cllen);

        printf("Query A %s da %s -> %s\n", qname, inet_ntoa(cl.sin_addr),
               answers ? inet_ntoa(r->ip) : (rcode == 3 ? "NXDOMAIN" : "nessuna risposta"));
        fflush(stdout);
    }

    CLOSE_SOCKET(sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return EXIT_SUCCESS;
}