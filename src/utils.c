/*
 * utils.c
 * Common utility functions used across the load balancer system
 */

#include "common.h"
#include <stdarg.h>

volatile sig_atomic_t running = 1;

void get_timestamp(char* buffer, int size) {
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", tm_info);
}

void setup_signal_handlers(void (*handler)(int)) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
}

int set_socket_timeout(int sockfd, int seconds) {
    struct timeval timeout;
    timeout.tv_sec = seconds;
    timeout.tv_usec = 0;
    
    if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        return -1;
    }
    
    if (setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) < 0) {
        return -1;
    }
    
    return 0;
}

int create_server_socket(int port) {
    int sockfd;
    int opt = 1;
    struct sockaddr_in server_addr;
    
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket creation failed");
        return -1;
    }
    
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt SO_REUSEADDR failed");
        close(sockfd);
        return -1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        close(sockfd);
        return -1;
    }
    
    if (listen(sockfd, BACKLOG) < 0) {
        perror("listen failed");
        close(sockfd);
        return -1;
    }
    
    return sockfd;
}

void print_statistics(struct statistics* stats) {
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    time_t uptime = time(NULL) - stats->start_time;
    
    printf("\n=== Load Balancer Statistics [%s] ===\n", timestamp);
    printf("Uptime: %ld seconds\n", uptime);
    printf("Total Requests: %d\n", stats->total_requests);
    printf("Failed Requests: %d\n", stats->failed_requests);
    printf("Success Rate: %.2f%%\n", 
           stats->total_requests > 0 ? 
           100.0 * (stats->total_requests - stats->failed_requests) / stats->total_requests : 0.0);
    
    printf("\nRequests per Backend:\n");
    for (int i = 0; i < NUM_BACKENDS; i++) {
        printf("  Backend %d (port %d): %d requests\n", 
               i + 1, BACKEND_PORTS[i], stats->requests_per_backend[i]);
    }
    printf("=====================================\n\n");
}

void log_message(const char* level, const char* format, ...) {
    char timestamp[64];
    get_timestamp(timestamp, sizeof(timestamp));
    
    printf("[%s] [%s] ", timestamp, level);
    
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    
    printf("\n");
    fflush(stdout);
}
