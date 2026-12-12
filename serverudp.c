
#if defined WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netdb.h>
#define closesocket close
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define BUFFMAX 512
#define DEFAULT_PORT 27015

void clearwinsock() {
#if defined WIN32
	WSACleanup();
#endif
}

void errorhandler(const char *errorMessage) {
	printf("%s\n", errorMessage);
}


void vocali_maiuscole(char *s) {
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

void get_client_hostname(struct sockaddr_in *cad, char *out, size_t outsize) {
	struct hostent *host = gethostbyaddr((char *) &cad->sin_addr, 4, AF_INET);
	if (host != NULL && host->h_name != NULL) {
		strncpy(out, host->h_name, outsize - 1);
	} else {
		/* se il DNS non risolve, si usa l'indirizzo IP */
		strncpy(out, inet_ntoa(cad->sin_addr), outsize - 1);
	}
	out[outsize - 1] = '\0';
}

int main(int argc, char *argv[]) {
	int port = DEFAULT_PORT;
	if (argc > 1) {
		port = atoi(argv[1]);
		if (port <= 0 || port > 65535) {
			errorhandler("Numero di porta non valido.");
			return EXIT_FAILURE;
		}
	}

#if defined WIN32
	WSADATA wsaData;
	int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
	if (iResult != 0) {
		errorhandler("Errore in WSAStartup()");
		return EXIT_FAILURE;
	}
#endif

#if defined WIN32
	SOCKET sock;
#else
	int sock;
#endif
	sock = socket(PF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock < 0) {
		errorhandler("Creazione della socket fallita.");
		clearwinsock();
		return EXIT_FAILURE;
	}

	struct sockaddr_in echoServAddr;
	memset(&echoServAddr, 0, sizeof(echoServAddr));
	echoServAddr.sin_family = AF_INET;
	echoServAddr.sin_port = htons((unsigned short) port);
	echoServAddr.sin_addr.s_addr = htonl(INADDR_ANY);

	if (bind(sock, (struct sockaddr *) &echoServAddr, sizeof(echoServAddr)) < 0) {
		errorhandler("bind() fallita.");
		closesocket(sock);
		clearwinsock();
		return EXIT_FAILURE;
	}

	printf("Server UDP in ascolto sulla porta %d...\n", port);

	struct sockaddr_in echoClntAddr;       /* mittente del datagramma corrente */
	struct sockaddr_in currentClient;      /* client attualmente servito */
	int haveClient = 0;
	socklen_t clntAddrLen;
	char buffer[BUFFMAX];
	char clientHost[256];
	int recvLen;

	while (1) {
		clntAddrLen = sizeof(echoClntAddr);
		memset(buffer, 0, BUFFMAX);
		recvLen = recvfrom(sock, buffer, BUFFMAX - 1, 0,
				(struct sockaddr *) &echoClntAddr, &clntAddrLen);
		if (recvLen < 0) {
			errorhandler("recvfrom() fallita.");
			continue;
		}
		buffer[recvLen] = '\0';

		int sameClient = haveClient
				&& echoClntAddr.sin_addr.s_addr == currentClient.sin_addr.s_addr
				&& echoClntAddr.sin_port == currentClient.sin_port;

		if (!sameClient) {
			/* PUNTI 2-3: messaggio iniziale di un nuovo client */
			currentClient = echoClntAddr;
			haveClient = 1;

			get_client_hostname(&echoClntAddr, clientHost, sizeof(clientHost));
			printf("MSG ricevuto dal client con nomehost: %s (\"%s\")\n",
					clientHost, buffer);

			const char *ok = "OK";
			if (sendto(sock, ok, (int) strlen(ok), 0,
					(struct sockaddr *) &echoClntAddr,
					sizeof(echoClntAddr)) != (int) strlen(ok)) {
				errorhandler("sendto() ha inviato un numero di byte diverso dal previsto.");
			}
		} else if (recvLen == 0) {
			haveClient = 0;
			printf("Client %s ha terminato. In attesa di nuovi client...\n",
					inet_ntoa(echoClntAddr.sin_addr));
		} else {
			printf("Stringa ricevuta: \"%s\"\n", buffer);
			vocali_maiuscole(buffer);
			if (sendto(sock, buffer, (int) strlen(buffer), 0,
					(struct sockaddr *) &echoClntAddr,
					sizeof(echoClntAddr)) != (int) strlen(buffer)) {
				errorhandler("sendto() ha inviato un numero di byte diverso dal previsto.");
			}
		}
	}

	closesocket(sock);
	clearwinsock();
	return EXIT_SUCCESS;
}