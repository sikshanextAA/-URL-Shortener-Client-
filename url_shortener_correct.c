#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// Include the correct socket headers for your OS
#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netdb.h>
    #include <unistd.h>
#endif

#define HOST "tinyurl.com"
#define PORT 80

// --- CORRECTED URL ENCODER ---
// This function correctly handles special characters.
char* url_encode(const char* str) {
    char *encoded_str = (char *)malloc(strlen(str) * 3 + 1);
    if (!encoded_str) return NULL;

    char *p_out = encoded_str;
    while (*str) {
        if (isalnum((unsigned char)*str) || *str == '-' || *str == '_' || *str == '.' || *str == '~') {
            *p_out++ = *str;
        } else {
            sprintf(p_out, "%%%02X", (unsigned char)*str);
            p_out += 3;
        }
        str++;
    }
    *p_out = '\0';
    return encoded_str;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s \"<long_url>\"\n", argv[0]);
        fprintf(stderr, "IMPORTANT: Always wrap your URL in double quotes!\n");
        return 1;
    }

    // 1. URL Encode the input
    char* encoded_url = url_encode(argv[1]);
    if (!encoded_url) {
        fprintf(stderr, "Failed to encode URL.\n");
        return 1;
    }

    // 2. Setup socket connection
    #ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) { return 1; }
    #endif
    
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    struct hostent *server = gethostbyname(HOST);
    if (server == NULL) { fprintf(stderr, "ERROR, no such host\n"); return 1; }
    
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    memcpy(&server_addr.sin_addr.s_addr, server->h_addr, server->h_length);
    
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("ERROR connecting"); return 1;
    }
    
    // 3. Send the HTTP request with the correctly encoded URL
    char request[4096];
    snprintf(request, sizeof(request), "GET /api-create.php?url=%s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n", encoded_url, HOST);
    free(encoded_url);
    
    send(sockfd, request, strlen(request), 0);
    
    // 4. Receive and parse the response
    char response[1024] = {0};
    recv(sockfd, response, sizeof(response) - 1, 0);
    
    #ifdef _WIN32
        closesocket(sockfd); WSACleanup();
    #else
        close(sockfd);
    #endif

    char *body = strstr(response, "\r\n\r\n");
    if (body) {
        body += 4;
        body[strcspn(body, "\r\n")] = 0;

        printf("Success! Short URL: %s\n", body);
        
        // 5. Open the link in the default browser
        char command[512];
        #ifdef _WIN32
            snprintf(command, sizeof(command), "start %s", body);
        #elif __APPLE__
            snprintf(command, sizeof(command), "open %s", body);
        #else // Linux
            snprintf(command, sizeof(command), "xdg-open %s", body);
        #endif
        system(command);
    } else {
        fprintf(stderr, "Failed. Check your URL or connection. The server said:\n%s\n", response);
    }

    return 0;
}