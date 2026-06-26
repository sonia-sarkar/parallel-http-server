#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "common.h"
#include "request.h"
#include "response.h"
#include "handler.h"
#include "audit.h"

#define QUEUE_CAPACITY 1024

typedef struct {
    int fds[QUEUE_CAPACITY];
    int head;
    int tail;
    int count;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} work_queue_t;

static work_queue_t queue;

static void queue_init(work_queue_t *q) {
    q->head = 0;
    q->tail = 0;
    q->count = 0;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
}

static void queue_push(work_queue_t *q, int fd) {
    pthread_mutex_lock(&q->lock);
    while (q->count == QUEUE_CAPACITY) {
        pthread_cond_wait(&q->not_full, &q->lock);
    }
    q->fds[q->tail] = fd;
    q->tail = (q->tail + 1) % QUEUE_CAPACITY;
    q->count++;
    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->lock);
}

static int queue_pop(work_queue_t *q) {
    pthread_mutex_lock(&q->lock);
    while (q->count == 0) {
        pthread_cond_wait(&q->not_empty, &q->lock);
    }
    int fd = q->fds[q->head];
    q->head = (q->head + 1) % QUEUE_CAPACITY;
    q->count--;
    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->lock);
    return fd;
}

static void handle_connection(int connfd) {
    request_t req;
    response_t resp;
    int error_code = 400;

    request_init(&req);

    if (parse_http_request(connfd, &req, &error_code) != 0) {
        response_init(&resp, error_code);
        const char *body = get_default_body(error_code);
        response_set_body(&resp, (char *)body, strlen(body), 0);
        send_response(connfd, &resp);

        if (req.method[0] != '\0' && req.uri[0] != '\0') {
            audit_log(req.method, req.uri, error_code, req.request_id);
        }

        response_destroy(&resp);
        request_destroy(&req);
        return;
    }

    handle_request(&req, &resp);
    send_response(connfd, &resp);
    audit_log(req.method, req.uri, resp.status_code, req.request_id);

    response_destroy(&resp);
    request_destroy(&req);
}

static void *worker(void *arg) {
    (void)arg;
    while (1) {
        int connfd = queue_pop(&queue);
        handle_connection(connfd);
        close(connfd);
    }
    return NULL;
}

static int parse_port(const char *port_str) {
    if (port_str == NULL || port_str[0] == '\0') {
        return -1;
    }

    char *endptr;
    errno = 0;
    long port = strtol(port_str, &endptr, 10);

    if (errno != 0 || *endptr != '\0') {
        return -1;
    }

    if (port < 1 || port > 65535) {
        return -1;
    }

    return (int)port;
}

static int create_listening_socket(int port) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        return -1;
    }

    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        close(sockfd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(sockfd);
        return -1;
    }

    if (listen(sockfd, 128) < 0) {
        close(sockfd);
        return -1;
    }

    return sockfd;
}

int main(int argc, char *argv[]) {
    int parallelism = 1;
    int port = -1;

    int opt;
    while ((opt = getopt(argc, argv, "p:")) != -1) {
        switch (opt) {
            case 'p':
                parallelism = atoi(optarg);
                if (parallelism < 1) {
                    parallelism = 1;
                }
                break;
            default:
                fprintf(stderr, "Invalid Port\n");
                return 1;
        }
    }

    if (optind >= argc) {
        fprintf(stderr, "Invalid Port\n");
        return 1;
    }

    port = parse_port(argv[optind]);
    if (port < 0) {
        fprintf(stderr, "Invalid Port\n");
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);

    int listen_fd = create_listening_socket(port);
    if (listen_fd < 0) {
        fprintf(stderr, "Invalid Port\n");
        return 1;
    }

    queue_init(&queue);

    pthread_t *workers = malloc((size_t)parallelism * sizeof(pthread_t));
    if (workers == NULL) {
        close(listen_fd);
        return 1;
    }
    for (int i = 0; i < parallelism; i++) {
        pthread_create(&workers[i], NULL, worker, NULL);
    }

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int connfd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_len);
        if (connfd < 0) {
            continue;
        }
        queue_push(&queue, connfd);
    }

    free(workers);
    close(listen_fd);
    return 0;
}
