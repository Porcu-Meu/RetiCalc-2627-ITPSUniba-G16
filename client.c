#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock.h>

#define BUFFERSIZE 512

void ErrorHandler(char *errorMessage) {
    printf("%s", errorMessage);
}

void ClearWinSock() {
    WSACleanup();
}

int main(void) {
    // Inizializzazione Winsock (obbligatoria su Windows)
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        ErrorHandler("Errore at WSAStartup()\n");
        return -1;
    }

    // 1. Legge IP e porta del server
    char serverIP[64];
    int serverPort = 5000;
    strcpy(serverIP, "127.0.0.1");

    // Creazione della socket TCP
    int Csocket = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (Csocket < 0) {
        ErrorHandler("Creazione socket fallita.\n");
        ClearWinSock();
        return -1;
    }

    // Costruzione indirizzo del server
    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family = AF_INET;
    sad.sin_addr.s_addr = inet_addr(serverIP);
    sad.sin_port = htons(serverPort);

    // 2. Chiede la connessione al server
    if (connect(Csocket, (struct sockaddr *)&sad, sizeof(sad)) < 0) {
        ErrorHandler("Connessione fallita.\n");
        closesocket(Csocket);
        ClearWinSock();
        return -1;
    }

    // 3. Riceve e stampa la stringa di connessione avvenuta
    char buf[BUFFERSIZE];
    int bytesRcvd = recv(Csocket, buf, BUFFERSIZE - 1, 0);
    if (bytesRcvd <= 0) {
        ErrorHandler("Errore nella ricezione.\n");
        closesocket(Csocket);
        ClearWinSock();
        return -1;
    }
    buf[bytesRcvd] = '\0';
    printf("%s\n", buf);

    // Ciclo principale
    int n1, n2, n3;
    char inputString[BUFFERSIZE];

    while (1) {
        // 4. Legge 3 numeri interi e li invia al server
        printf("\nInserisci tre numeri interi (n1 n2 n3): ");
        scanf("%d %d %d", &n1, &n2, &n3);

        sprintf(inputString, "%d %d %d", n1, n2, n3);
        int stringLen = strlen(inputString);

        if (send(Csocket, inputString, stringLen, 0) != stringLen) {
            ErrorHandler("Errore nell'invio dei dati.\n");
            break;
        }

        // 5. Legge la risposta dal server
        bytesRcvd = recv(Csocket, buf, BUFFERSIZE - 1, 0);
        if (bytesRcvd <= 0) {
            ErrorHandler("Connessione chiusa dal server.\n");
            break;
        }
        buf[bytesRcvd] = '\0';

        // 6. Visualizza la risposta all'utente
        printf("Risposta: %s\n", buf);

        // 7. Se la stringa e' "QUIT", esce dal ciclo e chiude tutto
        if (strcmp(buf, "QUIT") == 0) {
            break;
        }
        // 8. Altrimenti il ciclo ricomincia dal punto 4
    }

    // Chiusura della connessione
    closesocket(Csocket);
    ClearWinSock();
    system("pause");
    return 0;
}