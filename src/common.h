/*
 * common.h
 * Shared constants, structures, and utility function declarations
 * for the TCP Load Balancer system
 */

#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>

/* Configuration Constants */
#define BUFFER_SIZE 8192
#define NUM_BACKENDS 3
#define HEALTH_CHECK_INTERVAL 5
#define BACKEND_TIMEOUT 2
#define LB_PORT 8000
#define BACKLOG 10
#define MAX_REQUEST_SIZE 16384

/* Backend server ports */
static const int BACKEND_PORTS[NUM_BACKENDS] = {8001, 8002, 8003};

/* Health status values */
#define HEALTHY 1
#define UNHEALTHY 0

/* HTTP response templates */
#define HTTP_200_TEMPLATE \
    "HTTP/1.1 200 OK\r\n" \
    "Content-Type: text/plain\r\n" \
    "Content-Length: %d\r\n" \
    "Server: Backend-Server/%d\r\n" \
    "Connection: close\r\n" \
    "\r\n%s"

#define HTTP_503_RESPONSE \
    "HTTP/1.1 503 Service Unavailable\r\n" \
    "Content-Type: text/plain\r\n" \
    "Content-Length: 47\r\n" \
    "Server: LoadBalancer/1.0\r\n" \
    "Connection: close\r\n" \
    "\r\n" \
    "Service Unavailable: No healthy backends found"

/* Statistics structure */
struct statistics {
    int total_requests;
    int requests_per_backend[NUM_BACKENDS];
    int failed_requests;
    time_t start_time;
};

/* Global flag for graceful shutdown */
extern volatile sig_atomic_t running;

/* Utility function declarations */
void get_timestamp(char* buffer, int size);
void setup_signal_handlers(void (*handler)(int));
int set_socket_timeout(int sockfd, int seconds);
int create_server_socket(int port);
void print_statistics(struct statistics* stats);
void log_message(const char* level, const char* format, ...);

#endif /* COMMON_H */
