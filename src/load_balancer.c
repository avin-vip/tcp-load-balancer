/*
 * load_balancer.c
 * TCP Load Balancer with round-robin distribution and health monitoring
 */

#include "common.h"

static int health_status[NUM_BACKENDS] = {HEALTHY, HEALTHY, HEALTHY};
static pthread_mutex_t health_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct statistics stats = {0};
static pthread_mutex_t stats_mutex = PTHREAD_MUTEX_INITIALIZER;

void signal_handler(int signum) {
    log_message("INFO", "Load balancer shutting down (signal %d)", signum);
    running = 0;
}

int check_backend_health(int port) {
    int sockfd;
    struct sockaddr_in server_addr;
    int result;
    
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        return UNHEALTHY;
    }
    
    if (set_socket_timeout(sockfd, BACKEND_TIMEOUT) < 0) {
        close(sockfd);
        return UNHEALTHY;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    server_addr.sin_port = htons(port);
    
    result = connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    close(sockfd);
    
    return (result == 0) ? HEALTHY : UNHEALTHY;
}

void* health_check_loop(void* arg) {
    (void)arg;
    
    log_message("INFO", "Health monitoring started");
    
    while (running) {
        for (int i = 0; i < NUM_BACKENDS; i++) {
            int new_status = check_backend_health(BACKEND_PORTS[i]);
            
            pthread_mutex_lock(&health_mutex);
            int old_status = health_status[i];
            health_status[i] = new_status;
            pthread_mutex_unlock(&health_mutex);
            
            if (old_status != new_status) {
                log_message("WARN", "Backend %d (port %d): %s -> %s",
                           i + 1, BACKEND_PORTS[i],
                           old_status == HEALTHY ? "HEALTHY" : "UNHEALTHY",
                           new_status == HEALTHY ? "HEALTHY" : "UNHEALTHY");
            }
        }
        
        sleep(HEALTH_CHECK_INTERVAL);
    }
    
    log_message("INFO", "Health monitoring stopped");
    return NULL;
}

int get_next_healthy_backend(int* current_index) {
    int attempts = 0;
    int selected = -1;
    
    pthread_mutex_lock(&health_mutex);
    
    while (attempts < NUM_BACKENDS) {
        if (health_status[*current_index] == HEALTHY) {
            selected = *current_index;
            *current_index = (*current_index + 1) % NUM_BACKENDS;
            break;
        }
        *current_index = (*current_index + 1) % NUM_BACKENDS;
        attempts++;
    }
    
    pthread_mutex_unlock(&health_mutex);
    
    return selected;
}

int connect_to_backend(int port) {
    int sockfd;
    struct sockaddr_in server_addr;
    
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("backend socket creation failed");
        return -1;
    }
    
    if (set_socket_timeout(sockfd, 5) < 0) {
        perror("failed to set timeout");
        close(sockfd);
        return -1;
    }
    
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    server_addr.sin_port = htons(port);
    
    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("backend connect failed");
        close(sockfd);
        return -1;
    }
    
    return sockfd;
}

int forward_data(int src_sock, int dst_sock) {
    char buffer[BUFFER_SIZE];
    int total_bytes = 0;
    int bytes_read;
    
    while ((bytes_read = recv(src_sock, buffer, sizeof(buffer), 0)) > 0) {
        int bytes_sent = 0;
        
        while (bytes_sent < bytes_read) {
            int sent = send(dst_sock, buffer + bytes_sent, 
                           bytes_read - bytes_sent, 0);
            if (sent <= 0) {
                return -1;
            }
            bytes_sent += sent;
        }
        
        total_bytes += bytes_read;
        
        if (bytes_read < (int)sizeof(buffer)) {
            break;
        }
    }
    
    if (bytes_read < 0) {
        return -1;
    }
    
    return total_bytes;
}

void handle_client(int client_sock, int* current_index, const char* client_ip) {
    int backend_index, backend_sock;
    int backend_port;
    
    backend_index = get_next_healthy_backend(current_index);
    
    if (backend_index < 0) {
        log_message("ERROR", "No healthy backends available for client %s", client_ip);
        send(client_sock, HTTP_503_RESPONSE, strlen(HTTP_503_RESPONSE), 0);
        
        pthread_mutex_lock(&stats_mutex);
        stats.failed_requests++;
        pthread_mutex_unlock(&stats_mutex);
        
        return;
    }
    
    backend_port = BACKEND_PORTS[backend_index];
    
    backend_sock = connect_to_backend(backend_port);
    if (backend_sock < 0) {
        log_message("ERROR", "Failed to connect to backend %d (port %d)", 
                   backend_index + 1, backend_port);
        
        send(client_sock, HTTP_503_RESPONSE, strlen(HTTP_503_RESPONSE), 0);
        
        pthread_mutex_lock(&stats_mutex);
        stats.failed_requests++;
        pthread_mutex_unlock(&stats_mutex);
        
        return;
    }
    
    log_message("INFO", "Client %s -> Backend %d (port %d)", 
               client_ip, backend_index + 1, backend_port);
    
    int req_bytes = forward_data(client_sock, backend_sock);
    if (req_bytes < 0) {
        log_message("ERROR", "Failed to forward request to backend");
        close(backend_sock);
        
        pthread_mutex_lock(&stats_mutex);
        stats.failed_requests++;
        pthread_mutex_unlock(&stats_mutex);
        
        return;
    }
    
    int resp_bytes = forward_data(backend_sock, client_sock);
    close(backend_sock);
    
    if (resp_bytes < 0) {
        log_message("ERROR", "Failed to forward response from backend");
        
        pthread_mutex_lock(&stats_mutex);
        stats.failed_requests++;
        pthread_mutex_unlock(&stats_mutex);
        
        return;
    }
    
    pthread_mutex_lock(&stats_mutex);
    stats.total_requests++;
    stats.requests_per_backend[backend_index]++;
    
    if (stats.total_requests % 10 == 0) {
        print_statistics(&stats);
    }
    pthread_mutex_unlock(&stats_mutex);
    
    log_message("INFO", "Request completed: %d bytes -> %d bytes", req_bytes, resp_bytes);
}

int main(void) {
    int lb_sock, client_sock;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    pthread_t health_thread;
    int current_index = 0;
    
    setup_signal_handlers(signal_handler);
    stats.start_time = time(NULL);
    
    if (pthread_create(&health_thread, NULL, health_check_loop, NULL) != 0) {
        perror("Failed to create health check thread");
        return EXIT_FAILURE;
    }
    
    lb_sock = create_server_socket(LB_PORT);
    if (lb_sock < 0) {
        fprintf(stderr, "Failed to create load balancer socket\n");
        running = 0;
        pthread_join(health_thread, NULL);
        return EXIT_FAILURE;
    }
    
    log_message("INFO", "Load balancer started on port %d", LB_PORT);
    log_message("INFO", "Backend servers: %d, %d, %d", 
               BACKEND_PORTS[0], BACKEND_PORTS[1], BACKEND_PORTS[2]);
    
    while (running) {
        client_sock = accept(lb_sock, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_sock < 0) {
            if (errno == EINTR && !running) {
                break;
            }
            perror("accept failed");
            continue;
        }
        
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        
        handle_client(client_sock, &current_index, client_ip);
        close(client_sock);
    }
    
    close(lb_sock);
    pthread_join(health_thread, NULL);
    print_statistics(&stats);
    log_message("INFO", "Load balancer stopped");
    
    return EXIT_SUCCESS;
}
