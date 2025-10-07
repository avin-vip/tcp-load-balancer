/*
 * backend_server.c
 * Simple HTTP backend server for load balancer testing
 */

#include "common.h"

static int server_port;
static int server_id;

void signal_handler(int signum) {
    log_message("INFO", "Backend server %d shutting down (signal %d)", server_id, signum);
    running = 0;
}

int parse_http_request(const char* buffer, char* method, char* path) {
    if (sscanf(buffer, "%s %s", method, path) != 2) {
        return -1;
    }
    return 0;
}

int generate_http_response(char* response_buffer, int buffer_size, 
                           int server_id, int port, const char* method, const char* path) {
    char timestamp[64];
    char body[512];
    
    get_timestamp(timestamp, sizeof(timestamp));
    
    snprintf(body, sizeof(body),
             "Backend Server Information\n"
             "==========================\n"
             "Server ID: %d\n"
             "Port: %d\n"
             "Timestamp: %s\n"
             "Request Method: %s\n"
             "Request Path: %s\n",
             server_id, port, timestamp, method, path);
    
    int body_len = strlen(body);
    int response_len = snprintf(response_buffer, buffer_size,
                                HTTP_200_TEMPLATE,
                                body_len, server_id, body);
    
    return response_len;
}

void handle_client_request(int client_sock) {
    char request_buffer[BUFFER_SIZE];
    char response_buffer[BUFFER_SIZE];
    char method[16], path[256];
    int bytes_read;
    
    memset(request_buffer, 0, sizeof(request_buffer));
    
    bytes_read = recv(client_sock, request_buffer, sizeof(request_buffer) - 1, 0);
    if (bytes_read <= 0) {
        if (bytes_read < 0) {
            perror("recv failed");
        }
        return;
    }
    
    request_buffer[bytes_read] = '\0';
    
    if (parse_http_request(request_buffer, method, path) < 0) {
        log_message("WARN", "Failed to parse request from client");
        return;
    }
    
    log_message("INFO", "Backend %d: Received %s %s", server_id, method, path);
    
    int response_len = generate_http_response(response_buffer, sizeof(response_buffer),
                                              server_id, server_port, method, path);
    
    int total_sent = 0;
    while (total_sent < response_len) {
        int sent = send(client_sock, response_buffer + total_sent, 
                       response_len - total_sent, 0);
        if (sent <= 0) {
            perror("send failed");
            return;
        }
        total_sent += sent;
    }
    
    log_message("INFO", "Backend %d: Response sent (%d bytes)", server_id, total_sent);
}

int main(int argc, char* argv[]) {
    int server_sock, client_sock;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        fprintf(stderr, "Example: %s 8001\n", argv[0]);
        return EXIT_FAILURE;
    }
    
    server_port = atoi(argv[1]);
    if (server_port < 1024 || server_port > 65535) {
        fprintf(stderr, "Error: Port must be between 1024 and 65535\n");
        return EXIT_FAILURE;
    }
    
    server_id = server_port - 8000;
    
    setup_signal_handlers(signal_handler);
    
    server_sock = create_server_socket(server_port);
    if (server_sock < 0) {
        fprintf(stderr, "Failed to create server socket on port %d\n", server_port);
        return EXIT_FAILURE;
    }
    
    log_message("INFO", "Backend server %d started on port %d", server_id, server_port);
    
    while (running) {
        client_sock = accept(server_sock, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_sock < 0) {
            if (errno == EINTR && !running) {
                break;
            }
            perror("accept failed");
            continue;
        }
        
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        log_message("INFO", "Backend %d: Connection from %s:%d", 
                   server_id, client_ip, ntohs(client_addr.sin_port));
        
        handle_client_request(client_sock);
        close(client_sock);
    }
    
    close(server_sock);
    log_message("INFO", "Backend server %d stopped", server_id);
    
    return EXIT_SUCCESS;
}
